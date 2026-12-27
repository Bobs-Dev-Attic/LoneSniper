# LoneSniper

Realistic single-player sniper game for PC. Unreal Engine 5, C++.

## Setup (Windows)

1. Install Visual Studio 2026 (or 2022, version 17.14 or newer) with the **Game development with C++** workload, and Git LFS (`git lfs install`).
2. Clone the repository. If your engine is not 5.9, right-click `LoneSniper.uproject` > **Switch Unreal Engine version**.
3. Right-click `LoneSniper.uproject` > **Generate Visual Studio project files**.
4. Open the solution, select **Development Editor / Win64**, and build.
5. Open the project and press **Play**. The test range is spawned from C++, so the editor viewport is empty until then.

## Controls

| Input | Action |
|---|---|
| WASD, mouse | Move, look |
| Left mouse | Fire |
| Right mouse (hold) | Scope |
| Mouse wheel | Magnification, 5-25x |
| Left Shift (hold) | Hold breath |
| C | Crouch |
| R | Reload |
| Up / Down | Elevation turret, 0.1 mil per click |
| Left / Right | Windage turret, 0.1 mil per click |
| Page Up / Page Down | Zero range, 100 m steps |

Enter `ls.DrawBallistics 1` in the console (`~`) to see bullet paths.

## Layout

| Path | Contents |
|---|---|
| `Source/LoneSniper/Ballistics` | `BallisticsCore.h` is the maths, free of Unreal; the subsystem flies the bullets |
| `Source/LoneSniper/Weapons` | Rifle: magazine, bolt, zero, turrets |
| `Source/LoneSniper/Player` | Character, input, scope, placeholder HUD |
| `Source/LoneSniper/Range` | Test range and its game mode |
| `Tests/Ballistics` | Tests for the maths; Unreal is not needed |

## Ballistics

Modelled: gravity, G7 drag, wind, air density, zeroing, penetration and ricochet.
Not modelled: spin drift, Coriolis, aerodynamic jump.

Flight is tested against [py_ballisticcalc](https://pypi.org/project/py-ballisticcalc/) from 100 to 1000 m.
Penetration and ricochet values are tuned for gameplay, not measured.

```
cmake -S Tests/Ballistics -B Tests/Ballistics/build
cmake --build Tests/Ballistics/build
ctest --test-dir Tests/Ballistics/build --output-on-failure -C Debug
```

New ammunition: create a **Data Asset** of type `SniperAmmoData`. Surfaces: create a **Physical Material**
of type `BallisticPhysicalMaterial`.
