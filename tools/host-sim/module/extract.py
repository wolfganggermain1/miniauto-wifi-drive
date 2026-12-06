# Copies the car-link and HTTP decision code out of robot_wifi.ino, VERBATIM, for a test on a computer (review 2, R16).
# robot_wifi.ino is not changed. Usage: python3 extract.py <robot_wifi.ino> <out.inc>
import re, sys
src = open(sys.argv[1]).read().split('\n')
def find(pat, start=0):
    for i in range(start, len(src)):
        if re.search(pat, src[i]): return i
    raise SystemExit('not found: ' + pat)
def func_end(i):  # index of the closing "}" at column 0 of the function starting at line i
    for k in range(i, len(src)):
        if src[k] == '}': return k
    raise SystemExit('no end')
out = []
a = find(r'^#define LINK_SDA'); b = find(r'^// If the car was asking and then goes quiet')
out += src[a:b]                                   # link state, setMotion..lineOn, onCarAsks, onCarTells, phonePresent, linkAlive...
a = find(r'^#define CONTROL_PORT'); e = func_end(find(r'^static esp_err_t onLine\('))
skip = set()
for name in ('clientIp', 'onPage'):                # need sockets / the page: stubbed in the test
    s = find(r'^static \w+ ' + name + r'\(', a); skip |= set(range(s, func_end(s) + 1))
out += [src[i] for i in range(a, e + 1) if i not in skip]
txt = '\n'.join(out)
if 'bootId' not in txt: txt = 'static uint32_t bootId = 0;  // (pre-fix file: no "boot" field)\n' + txt
open(sys.argv[2], 'w').write(txt + '\n')
print('extracted', len(out), 'lines')
