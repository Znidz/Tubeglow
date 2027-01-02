"""Reads "dumpsys activity top" and prints the middle of the view with the given id, on the screen.
With "end" after the id, the panel it is in is taken to be scrolled to its end: dumpsys does not tell."""
import re, sys
end = 'end' in sys.argv[2:]
path = []  # (indent, class, left, top, right, bottom) of the views around the line
for line in sys.stdin:
    m = re.match(r'( *)([\w.$]+)\{[0-9a-f]+ \S+ \S+ (-?\d+),(-?\d+)-(-?\d+),(-?\d+)(.*)\}', line)
    if not m: continue
    indent, (l, t, r, b) = len(m[1]), map(int, m.groups()[2:6])
    while path and path[-1][0] >= indent: path.pop()
    if m[7].endswith(':id/' + sys.argv[1]):
        x, y = sum(p[2] for p in path), sum(p[3] for p in path)
        if end:
            for outer, inner in zip(path, path[1:]):
                if outer[1].endswith('.ScrollView'): y -= max(0, inner[5] - (outer[5] - outer[3]))
        print(x + (l + r) // 2, y + (t + b) // 2); break
    path.append((indent, m[2], l, t, r, b))
