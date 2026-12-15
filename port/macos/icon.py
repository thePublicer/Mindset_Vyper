"""Draws the app icon: an original design (a wedge ship over a horizon grid), not art from the game."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import png
N = 64
SHIP = ["......##......", "......##......", ".....#oo#.....", ".....#oo#.....", "....##oo##....", "...###oo###...", "..####oo####..", ".#####oo#####.", "######..######", "###........###"]
pal = [(0, 0, 0), (26, 20, 66), (66, 38, 130), (255, 122, 89), (64, 224, 208), (245, 245, 255), (255, 200, 87)]
g = [[0] * N for _ in range(N)]
for y in range(6, 58):
    for x in range(6, 58):
        cx = min(x - 6, 57 - x); cy = min(y - 6, 57 - y)
        if cx + cy < 5: continue
        c = 1 if y < 38 else 2
        if 22 <= y < 38 and (x - 32) ** 2 + (y - 38) ** 2 < 200: c = 3
        if y in (38, 41, 46, 53): c = 4
        if y > 38 and any(abs((x - 31.5) - k * (y - 34) * .55) < .5 for k in range(-9, 10)): c = 4
        g[y][x] = c
for j, r in enumerate(SHIP):
    for i, ch in enumerate(r):
        if ch != ".":
            for a in range(2):
                for b in range(2): g[24 + 2 * j + a][18 + 2 * i + b] = 5 if ch == "#" else 6
png.write(sys.argv[1], N, N, g, pal, int(sys.argv[2]) if len(sys.argv) > 2 else 16, 0)
