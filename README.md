# LoneSniper

Realistic single-player sniper game for PC. Unreal Engine 5, C++.

## Setup (Windows)

1. Install Visual Studio 2026 (or 2022, version 17.14 or newer) with the **Game development with C++** workload, and Git LFS (`git lfs install`).
2. Clone the repository. If your engine is not 5.8, right-click `LoneSniper.uproject` > **Switch Unreal Engine version**.
3. Right-click `LoneSniper.uproject` > **Generate Visual Studio project files**.
4. Open the solution, select **Development Editor / Win64**, and build.
5. Open the project and press **Play**. The terrain is in the map `Content/Maps/Range`; targets, walls, enemies and barrels appear when the game starts.

## Controls

| Input | Action |
|---|---|
| WASD, mouse | Move, look |
| Left mouse | Fire |
| Right mouse (hold) | Look through the scope (first person); release for third person |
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
| `Source/LoneSniper/Player` | Character, input, third-person and scope cameras, placeholder body and HUD |
| `Source/LoneSniper/Range` | Test range and its game mode |
| `Source/LoneSniper/Enemy` | Enemy behaviour, hit zones, animation blending and ragdoll |
| `Content/Python` | Editor script that connects a character to the enemy |
| `Audio` | Prompts for the sounds (`lonesniper-sounds.csv`, for a ComfyUI text-to-sound workflow), the takes and cuts in use (`takes.csv`) and the tool that applies them |
| `Terrain` | Scripts that shape the hills, check that every target can be seen, and make the rock and grass models |
| `Tests` | Tests that run without Unreal |

## Fighting the enemies

Enemies react when a bullet lands within 20 m of them. They run to cover, then alternate between hiding and
firing one to three shots. Their aim improves while you stay put and resets when you move 3 m. A shot landing
within 3 m makes them duck. Health recovers after 6 seconds without a hit; when killed, the range restarts.
Stand behind the tall wall to the right to be safe.

Red barrels explode when shot. The blast kills up to about 6 m away, wounds up to 9 m, throws bodies and
sets off other barrels; walls shield whoever is behind them. Damage and radius are set in `ExplodingBarrel.h`.

## Enemy character

Enemies are simple dummies until `/Game/Enemies/DA_Enemy` exists. When that folder holds several looks, the
enemies take turns through them; delete a look to stop using it. To create one:

1. **Mannequin:** Content Drawer > **Add** > **Add Feature or Content Pack** > **Third Person**.
   **Mixamo:** download the character as FBX, and each clip as FBX *without skin* with **In Place** ticked.
   Import the character into `/Game/Mixamo/<name>`, then the clips, choosing the character's skeleton.
   Or let the script import both from disk: `import setup_enemy; setup_enemy.import_fbx("C:/path/Character.fbx", "C:/path/clips")`.
   Name the clips after what they show, such as `Rifle Idle`, `Rifle Walk`, `Rifle Run`, `Rifle Aiming Idle` and `Idle Crouching`.
   Any clips with `Dying` or `Death` in the name are used for body shots, those with `Back` only for shots from behind.
   `Death From Front Headshot`, `Death From Back Headshot` and `Death Crouching Headshot Front` are for head shots.
   `Reloading Crouching` is played in cover when the magazine is empty.
2. Window > **Output Log**, switch the command box to **Python**, and enter one of:

   ```
   import setup_enemy; setup_enemy.run("/Game/Characters/Mannequins")
   import setup_enemy; setup_enemy.run("/Game/Mixamo/<name>")
   ```
3. The log lists the clips it chose. Open `DA_Enemy` to change them, or the speeds if the feet slide.
   To add a look instead of replacing that one, name it: `setup_enemy.run("/Game/Mixamo/<name>", look="DA_Enemy_<name>")`.

`Content/Characters` and `Content/Mixamo` are ignored by git because this repository is public and those
files may not be redistributed on their own.

## Player character

The player is a grey placeholder until `/Game/Player/DA_Player` exists. To use a Mixamo character, download it
as FBX, download clips *without skin* and with **In Place** ticked into one folder, and enter this in the
Output Log's **Python** box:

```
import setup_player; setup_player.run("C:/path/Character.fbx", "C:/path/clips")
```

The clips are optional: the code puts the hands on the rifle, leans the back and bends the knees. Name them
`Rifle Aiming Idle`, `Rifle Run`, `Rifle Walk Back`, `Rifle Strafe Left`, `Rifle Strafe Right`,
`Idle Crouching`, `Crouch Walk`, `Crouch Backward Walk` and `Reloading Standing`. Run the same line again after adding more.

### A generated character

A character made with ComfyUI can be the player or the enemy if it is an FBX with a skeleton that uses Unreal's bone names
(`pelvis`, `spine_01`, `upperarm_l` ...). Keep its `_BaseColor`, `_Normal` and `_ORM` pictures beside it, and enter:

```
import setup_generated; setup_generated.run("C:/path/SK_Character_00001_.fbx", "GreenSoldier")
import setup_generated; setup_generated.run("C:/path/SK_Character_00004_.fbx", "Fighter1", look="DA_Enemy_Fighter1")
```

It gets copies of the clips of the Mixamo player (`/Game/Mixamo/Ch15`) or enemy (`/Game/Mixamo/Vanguard`), fitted to its own body, and goes
into `Content/Characters`, which git ignores. Run the line again after adding clips to the Mixamo character.
To switch back: `import setup_player; setup_player.use("/Game/Mixamo/Ch15")` or
`import setup_enemy; setup_enemy.run("/Game/Mixamo/Vanguard")`.

## Terrain

`Content/Maps/Range` holds a 2 x 2 km Unreal Landscape. Reshape it with **Landscape** mode (Shift+2) > **Sculpt**.
Targets, walls, enemies and barrels are placed on whatever ground they find, so they follow your changes.
Keep the valley straight ahead of the player open, or hills will hide the targets.

To start again from the script (this **deletes any sculpting** and anything else added to the map):

1. Run `python Terrain/make_heightmap.py Saved/Terrain/heights.r16` (needs numpy).
2. In the Output Log's **Python** box enter `import setup_terrain; setup_terrain.run(replace=True)`.

The colours come from `Content/Terrain/M_Terrain`, which uses no textures.

### Trees, rocks and grass

The **Nature** actor in the map scatters trees, shrubs and rocks, and keeps them out of the player's view of
the targets and enemies. Select it to change how many there are or the **Seed**, and press **Scatter** after
sculpting. Nothing is saved in the map: they are placed again when it opens and when the game starts. Tree
trunks and rocks stop people and slow or stop bullets; leaves do not.

The tree and shrub models are samples from Unreal's own **Procedural Vegetation Editor** plugin (experimental in
5.8), so they are not in this repository. Put other models in the actor's **Models** section to replace them.
The short grass near the player is grown by the landscape: see `Content/Terrain/LG_Grass`.

After building the terrain again, or to remake the rock and grass models:

1. Run `python Terrain/make_props.py Saved/Terrain` (needs numpy).
2. In the Output Log's **Python** box enter `import setup_nature; setup_nature.run()`.

## Sounds

`Content/Audio/DA_Sounds` lists every sound with its volume and takes; change the volumes there.
The game plays them by the names in `Audio/lonesniper-sounds.csv`. To replace the takes:

1. Run `python Audio/prepare_sounds.py C:/path/to/takes Saved/Sounds` (needs numpy and ffmpeg). It cuts and
   levels the takes named in `Audio/takes.csv` and makes the loops.
2. In the Output Log's **Python** box enter
   `import setup_sounds; setup_sounds.run("C:/path/to/LoneSniper/Saved/Sounds")`.

`python Tests/Editor/test_setup_sounds.py` checks that the lists and the code use the same names.

The barrel's explosion borrows other sounds for now. `Audio/lonesniper-sounds-explosion.csv` has the prompts
for its own.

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

Test the clip pickers with `python Tests/Editor/test_setup_enemy.py` and `python Tests/Editor/test_setup_player.py`.
