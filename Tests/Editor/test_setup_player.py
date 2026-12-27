"""Tests the clip picker without Unreal: python Tests/Editor/test_setup_player.py"""

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "Content" / "Python"))
from setup_player import pick

assert pick([
    "Rifle_Idle", "Rifle_Aiming_Idle", "Rifle_Walk", "Rifle_Run", "Rifle_Walk_Back", "Rifle_Strafe_Left",
    "Rifle_Strafe_Right", "Idle_Crouching", "Crouch_Walk", "Rifle_Fire", "Rifle_Reload", "Rifle_Death",
]) == {
    "idle": "Rifle_Aiming_Idle", "forward": "Rifle_Run", "backward": "Rifle_Walk_Back",
    "left": "Rifle_Strafe_Left", "right": "Rifle_Strafe_Right",
    "crouch_idle": "Idle_Crouching", "crouch_move": "Crouch_Walk",
}
assert set(pick([]).values()) == {None}
assert pick(["Walking"])["forward"] == "Walking"
assert pick(["Crouch_Walk"])["forward"] is None
print("ok")
