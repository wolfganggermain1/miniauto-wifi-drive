# usage: talk.py PORT SECONDS [line to send] ...   (sends each line, then prints everything received)
import sys, time, serial
port, secs, lines = sys.argv[1], float(sys.argv[2]), sys.argv[3:]
s = serial.Serial(port, 115200, timeout=0.1)
time.sleep(0.3); s.reset_input_buffer()
for l in lines:
    s.write((l + "\n").encode()); s.flush(); time.sleep(0.15)
t0 = time.time(); buf = b""
while time.time() - t0 < secs:
    buf += s.read(8192)
s.close()
sys.stdout.write(buf.decode("utf-8", "replace"))
