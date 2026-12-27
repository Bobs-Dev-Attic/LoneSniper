"""Shapes the hills of the test range, ready for Content/Python/setup_terrain.py.

    python Terrain/make_heightmap.py Saved/Terrain/heights.r16 [preview.png]

Needs numpy (and Pillow for the preview). Checks that everything on the range can be
seen from the player's hill. Distances in metres, X away from the player, Y to the right.
"""

import os
import sys

import numpy as np

SIZE = 1009  # points a side; Content/Python/setup_terrain.py and TerrainBuilder.cpp rely on it
SPACING = 2.0
WEST, SOUTH = -400.0, -1008.0  # of the first point
EYE = 1.6

# Must match ShootingRange.cpp: distance, side, centre height above the ground.
TARGETS = [(100, -3, 1.4), (200, 3, 1.3), (300, -8, 1.25), (500, 10, 1.15), (800, -20, 1.0), (1000, 22, 0.9), (50, 0, 0.9)]
ENEMIES = [(150, -16, -8, -20), (320, 14, 26, 32), (450, -45, -28, -52)]  # distance, patrol from, to, wall


def smooth(low, high, x):
    t = np.clip((x - low) / (high - low), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def noise(x, y, wavelength, seed):
    """Smooth noise from about -1 to 1."""
    grid = np.random.default_rng(seed).uniform(0.0, 2.0 * np.pi, (64, 64))
    u, v = x / wavelength, y / wavelength
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    fu, fv = u - i, v - j

    def corner(di, dj):
        angle = grid[(i + di) % 64, (j + dj) % 64]
        return np.cos(angle) * (fu - di) + np.sin(angle) * (fv - dj)

    def fade(t):
        return t * t * t * (t * (6.0 * t - 15.0) + 10.0)

    a, b = fade(fu), fade(fv)
    low = corner(0, 0) * (1 - a) + corner(1, 0) * a
    high = corner(0, 1) * (1 - a) + corner(1, 1) * a
    return 1.4 * (low * (1 - b) + high * b)


def heights():
    x, y = np.meshgrid(WEST + SPACING * np.arange(SIZE), SOUTH + SPACING * np.arange(SIZE))  # [row = y][column = x]
    rolling = 5.0 * noise(x, y, 170, 1) + 1.6 * noise(x, y, 60, 2) + 0.35 * noise(x, y, 18, 3)
    hills = 0.5 + 0.5 * noise(x, y, 420, 4) + 0.3 * noise(x, y, 160, 5) + 0.1 * noise(x, y, 55, 6)

    # A valley runs away from the player, climbs at the far end and has hills on every side.
    centre = 25.0 * np.sin(x / 260.0)
    side = smooth(70, 620, np.abs(y - centre))
    far = smooth(550, 1250, x)
    behind = smooth(-90, -380, x)
    z = rolling + 95.0 * side * hills + 45.0 * far + 60.0 * behind * hills

    # The player's hill: a flat top, then steepest near the brow so that it hides nothing below.
    down = np.maximum(np.hypot(x, y) - 4.0, 0.0)
    top = 14.0
    z = z + (top - z) * np.exp(-down * down / (down + 4.0) / 27.0)

    # Level the ground a little where the enemies walk.
    for distance, start, end, wall in ENEMIES:
        low, high = min(start, end, wall) - 4, max(start, end, wall) + 4
        away = np.hypot(np.maximum(np.abs(x - distance - 1) - 5, 0), np.maximum(np.maximum(low - y, y - high), 0))
        here = (np.abs(x - distance) < 12) & (y > low) & (y < high)
        z = z + (z[here].mean() - z) * 0.85 * (1.0 - smooth(0, 25, away))
    return z


def height_at(z, x, y):
    u, v = (x - WEST) / SPACING, (y - SOUTH) / SPACING
    i, j = int(u), int(v)
    fu, fv = u - i, v - j
    return ((z[j, i] * (1 - fu) + z[j, i + 1] * fu) * (1 - fv)
            + (z[j + 1, i] * (1 - fu) + z[j + 1, i + 1] * fu) * fv)


def clearance(z, x, y, above):
    """Smallest gap between the ground and the player's view of a point, metres."""
    eye, end = height_at(z, 0, 0) + EYE, height_at(z, x, y) + above
    part = np.linspace(0.0, 1.0, 2000)[1:-1]
    # Within 3 m of the target the ground is as close as the target itself.
    part = part[part * np.hypot(x, y) < np.hypot(x, y) - 3]
    return min(eye + (end - eye) * p - height_at(z, x * p, y * p) for p in part)


def blocked(z):
    points = [(f"target {t[0]} m", *t) for t in TARGETS]
    for d, start, end, wall in ENEMIES:
        middle = (start + end) / 2
        points += [(f"enemy {d} m at {s}", d, s, 0.6) for s in (start, middle, end)]
        points += [(f"wall {d} m", d, wall, 1.0), (f"barrel {d} m", d + 2, middle, 0.4),
                   (f"wall barrel {d} m", d + 2.5, wall + np.sign(middle - wall) * 2.2, 0.4)]
    return [(name, gap) for name, x, y, above in points if (gap := clearance(z, x, y, above)) < 0.15]


def main():
    z = heights()
    slope = np.degrees(np.arctan(np.hypot(*np.gradient(z, SPACING))))
    print(f"heights {z.min():.0f} to {z.max():.0f} m, player at {height_at(z, 0, 0):.1f} m, "
          f"steepest {slope.max():.0f} degrees")
    for d, start, end, wall in ENEMIES:
        print(f"enemy {d} m: ground", " ".join(f"{height_at(z, d, s):.1f}" for s in (start, end, wall)))
    hidden = blocked(z)
    for name, gap in hidden:
        print(f"HIDDEN {name}: {gap:.2f} m")
    if hidden:
        sys.exit(1)
    print("everything on the range can be seen from the player's hill")

    os.makedirs(os.path.dirname(os.path.abspath(sys.argv[1])), exist_ok=True)
    # Unreal: 0 is -256 m, 32768 is 0 m and 65535 is almost 256 m.
    np.clip(np.round(z * 128.0) + 32768, 0, 65535).astype("<u2").tofile(sys.argv[1])
    if len(sys.argv) > 2:
        from PIL import Image
        gy, gx = np.gradient(z, SPACING)
        light = np.clip(0.55 - 1.2 * gx + 0.6 * gy, 0, 1) * (0.5 + 0.5 * (z - z.min()) / np.ptp(z))
        Image.fromarray((255 * light).astype(np.uint8)).save(sys.argv[2])


if __name__ == "__main__":
    main()
