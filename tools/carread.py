# usage: carread.py PORT SECONDS [command without $ ...]  -> prints what the car reports (9600 baud)
import sys, time, serial
port, secs, cmds = sys.argv[1], float(sys.argv[2]), sys.argv[3:]
s = serial.Serial(port, 9600, timeout=0.1)
t0 = time.time(); buf = b""; sent = False
while time.time() - t0 < secs:
    buf += s.read(4096)
    if cmds and not sent and time.time() - t0 > 2.5:      # the Uno restarts when the port opens; wait for it
        for c in cmds:
            s.write(("$" + c + "$").encode()); s.flush(); time.sleep(0.2)
        sent = True
s.close()
sys.stdout.write(buf.decode("utf-8", "replace"))
