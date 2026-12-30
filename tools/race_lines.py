#!/usr/bin/env python3
"""The racing lines of Formula GTA (pancakeofwallst, GPL-3.0-or-later) as payload/own/race_lines.h.

  python3 tools/race_lines.py <a clone of github.com/pancakeofwallst/formulagta>

Kept of each course: its practised line, a point about every 4 m, how fast each place is taken against what the car's grip gives,
and how far the road goes to both sides of the line.
"""
import glob, json, math, os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "payload/own/race_lines.h")
TEST = os.path.join(ROOT, "tests/beach_blast.h")


def line_of(t):
    # a sample: x, y, z, the road to the right of its middle, to the left (that way round every line stays 1.3 m or more inside)
    s, off, n = t["samples"], t["fastLine"], len(t["samples"])
    out = []
    for i in range(n):
        a, b = (s[i - 1], s[(i + 1) % n]) if t["closed"] else (s[max(i - 1, 0)], s[min(i + 1, n - 1)])
        dx, dy = b[0] - a[0], b[1] - a[1]
        l = math.hypot(dx, dy)
        out.append((s[i][0] - dy / l * off[i], s[i][1] + dx / l * off[i], s[i][2], t["cornerPace"][i], s[i][4] - off[i], s[i][3] + off[i]))
    return out


def main():
    src = sys.argv[1]
    rev = subprocess.run(["git", "-C", src, "rev-parse", "--short", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()
    pts, tracks = [], []
    for f in sorted(glob.glob(os.path.join(src, "package/race_ai/tracks/*.json"))):
        t = json.load(open(f))
        line = line_of(t)
        keep = line[::2] if t["closed"] or len(line) % 2 else line[::2] + [line[-1]]
        x, y = round(keep[0][0] * 100), round(keep[0][1] * 100)
        tracks.append((t["name"], len(pts), len(keep), int(t["closed"]), x, y))
        for p in keep:  # each from the rounded one before, so that no error adds up
            nx, ny = round(p[0] * 100), round(p[1] * 100)
            assert abs(nx - x) < 32768 and abs(ny - y) < 32768 and p[3] > 0
            pts.append((nx - x, ny - y, round(p[2] * 10), min(round(p[3] * 160), 255), *(max(0, min(int(w * 10), 255)) for w in p[4:])))
            x, y = nx, ny
        if t["name"] == "Beach Blast":
            with open(TEST, "w") as o:
                o.write("/* The middle of the course Beach Blast, m. From Formula GTA (GPL-3.0-or-later), made by tools/race_lines.py */\n")
                o.write("static const float BEACH[][2] = {\n" + "\n".join("{%.1ff,%.1ff}," % (s[0], s[1]) for s in t["samples"][::4]) + "\n};\n")
    with open(OUT, "w") as o:
        o.write("""// The practised racing lines of Formula GTA, https://github.com/pancakeofwallst/formulagta (%s).
// Copyright (C) 2026 pancakeofwallst. GPL-3.0-or-later, see LICENSE-formulagta.txt. Changed: a point every 4 m, in whole cm.
// Made by tools/race_lines.py: do not edit.
#pragma once
#include <cstdint>

namespace race_lines {

struct Track { const char* name; int from, many; bool closed; int32_t x, y; };  // cm: where its first point is counted from
struct Point { int16_t dx, dy, z; uint8_t pace, left, right; };  // cm from the one before; dm; 160 = as fast as the grip gives; dm of road to both sides

inline constexpr Track kTracks[] = {
""" % rev)
        for name, a, n, c, x, y in tracks:
            o.write('    {"%s", %d, %d, %s, %d, %d},\n' % (name, a, n, "true" if c else "false", x, y))
        o.write("};\n\ninline constexpr Point kPoints[] = {\n")
        for i in range(0, len(pts), 10):
            o.write("".join("{%d,%d,%d,%d,%d,%d}," % p for p in pts[i:i + 10]) + "\n")
        o.write("};\n\n}  // namespace race_lines\n")
    print(len(tracks), "courses,", len(pts), "points")


main()
