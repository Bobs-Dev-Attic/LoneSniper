import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).parents[2] / "Content" / "Python"))
from setup_enemy import pick, pick_deaths, pick_reload


class PickTest(unittest.TestCase):
    def test_mannequin_style_names(self):
        self.assertEqual(
            pick(["MM_Idle", "MF_Rifle_Idle", "MF_Rifle_Walk_Fwd", "MF_Rifle_Walk_Bwd", "MF_Rifle_Walk_Fwd_Start",
                  "MF_Unarmed_Walk_Fwd", "MF_Rifle_Jog_Fwd", "MF_Rifle_Jog_Left", "MF_Rifle_Crouch_Idle",
                  "MF_Rifle_Crouch_Walk_Fwd", "MF_Pistol_Idle", "MF_Rifle_Idle_ADS", "AO_Rifle_Aim_Offset", "MM_Rifle_Fire", "MM_Death_Front_01"]),
            {"idle": "MF_Rifle_Idle", "walk": "MF_Rifle_Walk_Fwd", "run": "MF_Rifle_Jog_Fwd",
             "aim": "MF_Rifle_Idle_ADS", "cover": "MF_Rifle_Crouch_Idle"})

    def test_unarmed_only(self):
        self.assertEqual(
            pick(["MM_Idle", "MF_Unarmed_Walk_Fwd", "MF_Unarmed_Jog_Fwd", "MM_Jump"]),
            {"idle": "MM_Idle", "walk": "MF_Unarmed_Walk_Fwd", "run": "MF_Unarmed_Jog_Fwd", "aim": None,
             "cover": None})

    def test_mixamo_style_names(self):
        self.assertEqual(
            pick(["Rifle Idle", "Rifle Aiming Idle", "Walk With Rifle", "Rifle Run", "Idle Crouching", "Rifle Turn", "Firing Rifle"]),
            {"idle": "Rifle Idle", "walk": "Walk With Rifle", "run": "Rifle Run", "aim": "Rifle Aiming Idle",
             "cover": "Idle Crouching"})

    def test_deaths(self):
        body, behind, heads = pick_deaths(["Dying_2", "Rifle_Idle", "MM_Death_Front_01", "Dying_1",
                                   "Death_From_Back_Headshot", "Death_Crouching_Headshot_Front",
                                           "Death_From_Front_Headshot", "Death_From_The_Back"])
        self.assertEqual(body, ["Dying_1", "Dying_2", "MM_Death_Front_01"])
        self.assertEqual(behind, ["Death_From_The_Back"])
        self.assertEqual(heads, {"headshot_front": "Death_From_Front_Headshot",
                                 "headshot_back": "Death_From_Back_Headshot",
                                 "headshot_crouching": "Death_Crouching_Headshot_Front"})

    def test_reload(self):
        self.assertEqual(pick_reload(["Reloading_Standing", "Reloading_Crouching"]), "Reloading_Crouching")
        self.assertIsNone(pick_reload(["Reloading_Standing"]))

    def test_nothing_found(self):
        self.assertEqual(pick([]), dict.fromkeys(("idle", "walk", "run", "aim", "cover")))


if __name__ == "__main__":
    unittest.main()
