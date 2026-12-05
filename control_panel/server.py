"""Robot control panel: a local web page that drives the car and takes photos.

Only reachable from this Mac (http://127.0.0.1:8765). Talks over USB to:
  - the car's Arduino (CH340 cable, 9600 baud, car_control.ino)
  - the AI module face (Espressif USB, 115200 baud, robot_face.ino)
"""
import json
import secrets
import socket
import sys
import threading
import time
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

import serial
from serial.tools import list_ports

HERE = Path(__file__).parent
PHOTOS = HERE / "photos"
PHOTOS.mkdir(exist_ok=True)
CAR_VID, FACE_VID = 0x1A86, 0x303A
BLE = "--ble" in sys.argv  # opt-in: reach the car by Bluetooth through CarLink.app (ble_bridge/), not the USB cable
BLE_URL = "socket://127.0.0.1:8766"
CAR_VIDS = (0x2341, 0x2A03, CAR_VID)  # genuine Arduino Uno first (this car has one), then a CH340 clone


def find_port(vid, skip=()):
    vids = CAR_VIDS if vid == CAR_VID else (vid,)
    ports = [p for p in list_ports.comports() if p.vid in vids and p.device not in skip]
    ports.sort(key=lambda p: vids.index(p.vid))
    return ports[0].device if ports else None


class Car:
    """Arduino car. A background thread keeps the link open and reads its reports."""

    def __init__(self):
        self.port = None
        self.lock = threading.Lock()
        self.telemetry = {"distance_cm": None, "battery_v": None, "braking": False}
        self.last_report = 0.0
        self.balance = None  # straight-line trim the car reports ("B n")
        self.opened_at = 0.0
        self.silent = set()  # ports that opened but never sent car reports (another board)
        threading.Thread(target=self._reader, daemon=True).start()

    def _open(self):
        if BLE:
            try:
                self.port = serial.serial_for_url(BLE_URL, timeout=0.5)
                self.opened_at = time.time()
                return True
            except (OSError, serial.SerialException):
                return False
        dev = find_port(CAR_VID, skip=self.silent)
        if not dev and self.silent:  # nothing else to try: give the skipped ports another go
            self.silent.clear()
            dev = find_port(CAR_VID)
        if not dev:
            return False
        try:
            p = serial.Serial(dev, 9600, timeout=0.5)
            time.sleep(2)  # the Uno restarts when the port opens
            p.reset_input_buffer()
            self.port = p
            self.opened_at = time.time()
            return True
        except (OSError, serial.SerialException):
            return False

    def _reader(self):
        while True:
            if not self.port:
                if not self._open():
                    time.sleep(1)
                    continue
            try:
                line = self.port.readline().decode(errors="replace").strip()
            except (OSError, serial.SerialException, TypeError, AttributeError):
                self.port = None
                continue
            # cable pulled and plugged back, or the wrong board: no reports for 3 s -> reopen
            if time.time() - max(self.last_report, self.opened_at) > 3:
                if self.last_report < self.opened_at:
                    self.silent.add(self.port.port)
                try:
                    self.port.close()
                except (OSError, serial.SerialException):
                    pass
                self.port = None
                if len(self.silent) > 4:
                    self.silent.clear()
                continue
            parts = line.split()
            if len(parts) == 2 and parts[0] == "B":
                try:
                    self.balance = int(parts[1])
                except ValueError:
                    pass
                continue
            if len(parts) == 4 and parts[0] == "T":
                try:
                    mm, mv, brk = int(parts[1]), int(parts[2]), parts[3] == "1"
                except ValueError:
                    continue
                self.telemetry = {"distance_cm": mm // 10, "battery_v": round(mv / 1000, 1), "braking": brk}
                self.last_report = time.time()

    def connected(self):
        return self.port is not None and time.time() - self.last_report < 2

    def send(self, text):
        with self.lock:
            p = self.port
            if not p:
                return False
            if BLE:
                text = "$" + text  # a leading '$' clears noise the car's radio leaves in its command buffer
            try:
                p.write(text.encode())
                return True
            except (OSError, serial.SerialException):
                self.port = None
                return False


class Face:
    """AI module face: eyes and the camera."""

    def __init__(self):
        self.port = None
        self.lock = threading.Lock()

    def _ensure(self):
        if self.port:
            try:
                self.port.in_waiting  # raises if the cable was pulled
                return True
            except (OSError, serial.SerialException):
                self.port = None
        dev = find_port(FACE_VID)
        if not dev:
            return False
        try:
            self.port = serial.Serial(dev, 115200, timeout=1)
            return True
        except (OSError, serial.SerialException):
            return False

    def connected(self):
        with self.lock:
            return self._ensure()

    def send(self, text):
        with self.lock:
            if not self._ensure():
                return False
            try:
                self.port.write(text.encode())
                self.port.reset_input_buffer()
                return True
            except (OSError, serial.SerialException):
                self.port = None
                return False

    def photo(self):
        with self.lock:
            if not self._ensure():
                return None, "face not connected"
            try:
                self.port.reset_input_buffer()
                self.port.write(b"PHOTO\n")
                self.port.timeout = 8
                while True:
                    line = self.port.readline().decode(errors="replace").strip()
                    if not line:
                        return None, "no answer from camera"
                    if line.startswith("ERROR"):
                        return None, line
                    if line.startswith("JPEG "):
                        size = int(line.split()[1])
                        data = self.port.read(size)
                        return (data, None) if len(data) == size else (None, "photo cut short")
            except (OSError, serial.SerialException, ValueError) as e:
                self.port = None
                return None, str(e)
            finally:
                if self.port:
                    self.port.timeout = 1


car = Car()
face = Face()
last_look = None
PHONE = "--phone" in sys.argv  # opt-in: listen on the Wi-Fi so a phone can drive
KEY = secrets.token_urlsafe(12) if PHONE else None


def clamp(v, lo, hi, default=0):
    try:
        return max(lo, min(hi, int(float(v))))
    except (TypeError, ValueError):
        return default


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, code, body, ctype="application/json"):
        data = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def ok(self, sent):
        self.reply(200, json.dumps({"ok": sent}))

    def allowed(self, url):
        """Phone mode only: the secret key must come in the link (once) or the cookie it sets."""
        if not PHONE:
            return True
        k = parse_qs(url.query).get("k", [""])[0]
        cookie = self.headers.get("Cookie", "")
        if secrets.compare_digest(k, KEY) or f"robotkey={KEY}" in cookie.split("; "):
            return True
        self.reply(403, "Forbidden: open the link with the key that the Mac printed.", "text/plain")
        return False

    def do_GET(self):
        url = urlparse(self.path)
        if not self.allowed(url):
            return
        if url.path == "/":
            data = (HERE / "index.html").read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            if PHONE:
                self.send_header("Set-Cookie", f"robotkey={KEY}; Path=/; HttpOnly; SameSite=Strict")
            self.end_headers()
            self.wfile.write(data)
            return
        if url.path == "/status":
            return self.reply(200, json.dumps({"car": car.connected(), "face": face.connected(), "balance": car.balance, **car.telemetry}))
        if url.path.startswith("/photos/"):
            f = PHOTOS / Path(url.path).name
            if f.is_file():
                return self.reply(200, f.read_bytes(), "image/jpeg")
        self.reply(404, "{}")

    def do_POST(self):
        global last_look
        url = urlparse(self.path)
        if not self.allowed(url):
            return
        q = {k: v[0] for k, v in parse_qs(url.query).items()}
        if url.path == "/move":
            angle = clamp(q.get("a"), 0, 359)
            speed = clamp(q.get("s"), 0, 100)
            rot = clamp(q.get("r"), -100, 100)
            sent = car.send(f"M|{angle}|{speed}|{rot}$")
            # eyes follow the direction of travel
            if rot > 0 or (speed and 112 < angle < 248):
                look = "L"
            elif rot < 0 or (speed and (angle < 68 or angle > 292)):
                look = "R"
            elif speed and 248 <= angle <= 292:
                look = "D"
            else:
                look = "C"
            if look != last_look:
                face.send(f"LOOK {look}\n")
                last_look = look
            return self.ok(sent)
        if url.path == "/led":
            on = q.get("on") == "1"
            r, g, b = (clamp(q.get(k), 0, 255) for k in "rgb")
            return self.ok(car.send(f"C|{r if on else 0}|{g if on else 0}|{b if on else 0}$"))
        if url.path == "/claw":
            return self.ok(car.send(f"G|{clamp(q.get('o'), -90, 90)}$"))
        if url.path == "/avoid":
            return self.ok(car.send(f"A|{1 if q.get('on') == '1' else 0}$"))
        if url.path == "/balance":
            return self.ok(car.send(f"B|{clamp(q.get('b'), -30, 30)}$"))
        if url.path == "/wheel":
            return self.ok(car.send(f"W|{clamp(q.get('i'), 0, 3)}|{clamp(q.get('s'), -100, 100)}$"))
        if url.path == "/photo":
            data, err = face.photo()
            if err and err != "face not connected":
                data, err = face.photo()  # one retry if a transfer was cut short
            if err:
                return self.reply(200, json.dumps({"ok": False, "error": err}))
            name = datetime.now().strftime("photo_%Y-%m-%d_%H-%M-%S.jpg")
            (PHOTOS / name).write_bytes(data)
            return self.reply(200, json.dumps({"ok": True, "url": f"/photos/{name}", "name": name}))
        self.reply(404, "{}")


def lan_ip():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("10.255.255.255", 1))  # no packet is sent; just picks the Wi-Fi address
        return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"
    finally:
        s.close()


if __name__ == "__main__":
    if BLE:
        print("Car link: Bluetooth through CarLink.app on 127.0.0.1:8766", flush=True)
    if PHONE:
        print(f"Robot control panel (phone mode): this Mac  http://127.0.0.1:8765/?k={KEY}", flush=True)
        print(f"Phone on the same Wi-Fi:  http://{lan_ip()}:8765/?k={KEY}  (Ctrl+C to quit)", flush=True)
        ThreadingHTTPServer(("0.0.0.0", 8765), Handler).serve_forever()
    print("Robot control panel: open http://127.0.0.1:8765  (Ctrl+C to quit)")
    ThreadingHTTPServer(("127.0.0.1", 8765), Handler).serve_forever()
