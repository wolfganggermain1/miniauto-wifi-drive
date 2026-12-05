# usage: drain.py PORT
# Opens the car's USB port, throws away the old data that pours out of it, and returns
# once the port has been quiet for a second. Run it straight before an upload that hangs
# (see docs/003-build-and-flash.md).
import sys, time, serial
s = serial.Serial(sys.argv[1], 115200, timeout=0.05)
t0 = time.time(); n = 0; quiet_since = None
while time.time() - t0 < 6:
    d = s.read(65536); n += len(d)
    if len(d) > 2000: quiet_since = None
    elif quiet_since is None: quiet_since = time.time()
    elif time.time() - quiet_since > 1.0: break
s.close()
print(f"drained {n} bytes in {time.time()-t0:.1f}s")
