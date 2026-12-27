"""Makes the rock and grass models that Content/Python/setup_nature.py imports.

    python Terrain/make_props.py Saved/Terrain

Needs numpy. Writes OBJ files in centimetres with Z up.
"""

import os
import sys

import numpy as np


def write(path, points, normals, uvs, faces):
    with open(path, "w") as file:
        file.writelines(f"v {x:.3f} {y:.3f} {z:.3f}\n" for x, y, z in points)
        file.writelines(f"vt {u:.4f} {v:.4f}\n" for u, v in uvs)
        file.writelines(f"vn {x:.4f} {y:.4f} {z:.4f}\n" for x, y, z in normals)
        file.writelines("f " + " ".join(f"{i + 1}/{i + 1}/{i + 1}" for i in face) + "\n" for face in faces)
    print(f"{os.path.basename(path)}: {len(faces)} triangles, "
          f"{' x '.join(f'{s:.0f}' for s in np.ptp(points, axis=0))} cm")


def sphere(splits):
    """An icosahedron split into smaller triangles: points on the unit sphere, and faces."""
    g = (1 + 5 ** 0.5) / 2
    points = [(-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g),
              (0, -1, -g), (0, 1, -g), (g, 0, -1), (g, 0, 1), (-g, 0, -1), (-g, 0, 1)]
    points = [np.array(p) / np.linalg.norm(p) for p in points]
    faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6),
             (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    for _ in range(splits):
        middles, smaller = {}, []

        def middle(a, b):
            key = (min(a, b), max(a, b))
            if key not in middles:
                p = points[a] + points[b]
                points.append(p / np.linalg.norm(p))
                middles[key] = len(points) - 1
            return middles[key]

        for a, b, c in faces:
            ab, bc, ca = middle(a, b), middle(b, c), middle(c, a)
            smaller += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        faces = smaller
    return np.array(points), np.array(faces)


def rock(path, seed):
    """A boulder about 1 m across: a sphere cut by random planes, then roughened."""
    random = np.random.default_rng(seed)
    unit, faces = sphere(5)
    distance = np.ones(len(unit))
    for _ in range(34):
        cut = random.normal(size=3)
        cut /= np.linalg.norm(cut)
        along = unit @ cut
        with np.errstate(divide="ignore"):
            distance = np.minimum(distance, np.where(along > 0.05, random.uniform(0.62, 0.92) / along, 9.0))
    for wavelength, size in ((0.9, 0.035), (0.3, 0.018), (0.12, 0.010), (0.05, 0.005)):
        bumps = np.zeros(len(unit))
        for _ in range(12):
            wave = random.normal(size=3)
            wave *= 2 * np.pi / wavelength / np.linalg.norm(wave)
            bumps += np.sin(unit @ wave + random.uniform(0, 7))
        distance += size * bumps / 3.5
    points = unit * distance[:, None] * 62.0 * random.uniform([0.9, 0.7, 0.55], [1.1, 0.95, 0.75])
    corners = points[faces]
    flat = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
    normals = np.zeros_like(points)
    for corner in range(3):
        np.add.at(normals, faces[:, corner], flat)
    normals /= np.linalg.norm(normals, axis=1)[:, None]
    uvs = np.stack([np.arctan2(unit[:, 1], unit[:, 0]) / 6.2832 + 0.5, unit[:, 2] * 0.5 + 0.5], axis=1)
    write(path, points, normals, uvs, faces)


def grass(path, seed, blades, spread, height):
    """A tuft of curved blades. V runs from 0 at the root to 1 at the tip."""
    random = np.random.default_rng(seed)
    points, normals, uvs, faces = [], [], [], []
    for _ in range(blades):
        angle = random.uniform(0, 2 * np.pi)
        root = np.array([np.cos(angle), np.sin(angle), 0]) * spread * np.sqrt(random.uniform())
        facing = random.uniform(0, 2 * np.pi)
        lean = np.array([np.cos(facing), np.sin(facing), 0])
        across = np.array([-lean[1], lean[0], 0])
        tall, width = height * random.uniform(0.55, 1.0), random.uniform(0.35, 0.65)
        bend = tall * random.uniform(0.15, 0.75)
        first = len(points)
        for part in (0.0, 0.4, 0.75, 1.0):
            centre = root + lean * bend * part ** 2 + np.array([0, 0, tall * (part - 0.18 * part ** 3) - 3.0 * (1 - part)])
            for side in ((-1, 1) if part < 1 else (0,)):
                points.append(centre + across * side * width * (1 - 0.65 * part))
                # Mostly upwards, so that a field of grass is lit like the ground it stands on.
                normal = np.array([0, 0, 1.0]) + 0.35 * across * side - 0.25 * lean
                normals.append(normal / np.linalg.norm(normal))
                uvs.append((side * 0.5 + 0.5, part))
        for row in (0, 2):
            a = first + row
            faces += [(a, a + 1, a + 3), (a, a + 3, a + 2)]
        faces.append((first + 4, first + 5, first + 6))
    write(path, np.array(points), np.array(normals), np.array(uvs), faces)


if __name__ == "__main__":
    folder = sys.argv[1]
    os.makedirs(folder, exist_ok=True)
    for number in (1, 2, 3, 4):
        rock(os.path.join(folder, f"SM_Rock_{number}.obj"), number)
    grass(os.path.join(folder, "SM_Grass_1.obj"), 1, 46, 26.0, 26.0)
    grass(os.path.join(folder, "SM_Grass_2.obj"), 2, 34, 18.0, 38.0)
