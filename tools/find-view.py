"""Reads "dumpsys activity top" and prints the middle of the view with the given id, on the screen."""
import re, sys
path = []  # (indent, left, top) of the views around the line
for line in sys.stdin:
    m = re.match(r'( *)[\w.$]+\{[0-9a-f]+ \S+ \S+ (-?\d+),(-?\d+)-(-?\d+),(-?\d+)(.*)\}', line)
    if not m: continue
    indent, (l, t, r, b) = len(m[1]), map(int, m.groups()[1:5])
    while path and path[-1][0] >= indent: path.pop()
    x, y = sum(p[1] for p in path), sum(p[2] for p in path)
    if m[6].endswith(':id/' + sys.argv[1]): print(x + (l + r) // 2, y + (t + b) // 2); break
    path.append((indent, l, t))
