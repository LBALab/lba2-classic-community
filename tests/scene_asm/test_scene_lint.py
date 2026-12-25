#!/usr/bin/env python3
"""The warnings on the scripts of a scene: each has to come where it is due and nowhere else.

Made-up scenes and archives, as in test_scene_asm.py, so no retail data.
"""
import contextlib
import io
from pathlib import Path
import struct
import sys
import tempfile
import unittest

import test_scene_asm as made_up
from test_scene_asm import scene_asm
import scene_lint

NOTHING = b"\0"


def zone(num, zone_type, info4=0):
    return struct.pack("<14ihh", *[0] * 10, info4, *[0] * 3, zone_type, num)


def hqr(entries):
    """An archive with these entries, {number: bytes}, and empty slots between them. The table
    ends where entry 0 begins, so there is always one."""
    entries = {0: b"", **entries}
    count = max(entries) + 2
    table, body = [0] * count, b""
    for i, data in sorted(entries.items()):
        table[i] = 4 * count + len(body)
        body += struct.pack("<IIh", len(data), len(data), 0) + data
    table[-1] = 4 * count + len(body)
    return struct.pack(f"<{count}I", *table) + body


def sheets(*of):
    """RESS_FILE3D: for each sheet its (bodies, animations)."""
    out = []
    for bodies, anims in of:
        # F_BODY and F_ANIM with one more byte for the size to skip, and a command to pass over
        out.append(b"".join(bytes([1, body, 3, 9, 9]) for body in bodies) + bytes([2, 77, 1]) +
                   b"".join(struct.pack("<BHB", 3, anim, 3) + b"\7\7" for anim in anims) + b"\xff")
    starts = [4 * (len(of) + 1)]
    for one in out:
        starts.append(starts[-1] + len(one))
    return struct.pack(f"<{len(starts)}I", *starts) + b"".join(out)


# Bodies and animations. The hero has 14 sheets, the guard is object 1.
HERO, HERO_13, GUARD = ([0], [0, 1]), ([0, 1], [0, 40]), ([0, 146], [0, 1, 300])
FILES = {
    # Sprites 0 to 149, 0 to 9 of those below 100, and 0 to 7 of the 3DS animations
    "RESS.HQR": hqr({5: b"\0" * 16 * 150, 8: b"\0" * 16 * 10, 43: b"\0" * 16 * 8,
                     44: sheets(*[HERO] * 13, HERO_13, GUARD, HERO, ([], [0])), 48: b"INTRO.SMK\r\nBALDINO.SMK\0"}),
    "samples.hqr": hqr({0: b"a", 2: b"c"}),  # some releases have them in lower case
    # Bank 5, island 2, in the first language
    "TEXT.HQR": hqr({10: struct.pack("<2H", 7, 9), 11: struct.pack("<3H", 6, 9, 12) + b"\0A\0" * 2}),
}


class SceneLint(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory(dir=Path.cwd())
        cls.addClassCleanup(cls.folder.cleanup)
        for name, data in FILES.items():
            (Path(cls.folder.name) / name).write_bytes(data)
        cls.data = scene_lint.GameData(Path(cls.folder.name) / "SCENE.HQR")

    def warnings(self, *scripts, data=None, **scene):
        """What the lint says of a scene with the hero and two others, as "the instruction
        (without its offset): the warning". scripts: (object, track or life, text)."""
        empty = made_up.record([(NOTHING, NOTHING)] * 3, [], **{"flags": (0, 0), **scene})
        empty = b"\2" + empty[1:]  # the island
        text = "".join(f"== object {obj}\n-- {kind}\n{code}\n" + "END\n" * (kind != "record")
                       for obj, kind, code in scripts)
        lines = {}
        new = scene_asm.assemble(text, "t", 0, empty, lines)
        text = text.splitlines()
        return [f"{text[int(lines[w[:3]].split(':')[1]) - 1]}: {w.text}"
                for w in scene_lint.lint(new, data or self.data)]

    def test_what_is_there(self):
        """No word on numbers that are all there, or on what a scene does not have to have."""
        self.assertEqual([], self.warnings(
            (0, "track", "LABEL label=5\nGOTO_POINT point=1\nANIM anim=40\nBODY body=1\nSAMPLE sample=2\n"
                         'PLAY_ACF name="baldino"'),
            (0, "life", "IF COL == 2 else L\nL:\nIF COL == -1 else M\nM:\nIF ZONE_OBJ(2) == 12 else N\nN:\n"
                        "IF L_TRACK == 5 else O\nO:\nIF L_TRACK > 77 else P\nP:\nIF ZONE < 100 else Q\nQ:\n"
                        "SET_CHANGE_CUBE zone=200 on=1\nSET_CAMERA zone=4 on=1\nMESSAGE text=9\n"
                        "SET_VAR_CUBE var=79 value=1\nADD_VAR_CUBE var=0 value=1\nSET_USED_INVENTORY item=39\nSET_DIR move=FOLLOW info3=2\n"
                        "SET_DIR move=CIRCLE info3=1"),
            (1, "life", "IF VAR_CUBE(79) == 1 else L\nL:\nIF VAR_CUBE(0) == 1 else K\nK:\nBODY body=146\nBODY body=NO_BODY\nANIM_OBJ obj=0 anim=40\n"
                        "IF VAR_GAME(255) == 1 else M\nM:\nIF ANIM_OBJ(1) == 300 else N\nN:"),
            zones=(zone(12, 2), zone(4, 1), zone(3, 0, info4=200))))

    def test_what_is_not_there(self):
        hero = "object 0"
        for kind, code, want in (
                ("life", "SET_LIFE_POINT_OBJ obj=3 points=1", "there is no object 3, the scene has 0 to 2"),
                ("life", "IF COL_OBJ(3) == 1 else L\nL:", "there is no object 3, the scene has 0 to 2"),
                ("life", "IF COL_OBJ(1) == 3 else L\nL:", "there is no object 3, the scene has 0 to 2"),
                ("life", "SWITCH COL\nCASE next L == 3\nL:\nEND_SWITCH", "there is no object 3, the scene has 0 to 2"),
                ("life", "SET_DIR move=FOLLOW info3=3", "there is no object 3, the scene has 0 to 2"),
                ("life", "SET_DIR move=CIRCLE info3=2", "there is no track point 2, the scene has 0 to 1"),
                ("life", "POS_POINT point=2", "there is no track point 2, the scene has 0 to 1"),
                ("track", "GOTO_POINT point=255", "there is no track point 255, the scene has 0 to 1"),
                ("life", "IF ZONE == 13 else L\nL:", "the scene has no scenaric zone 13"),
                ("life", "IF ZONE_OBJ(1) != 4 else L\nL:", "the scene has no scenaric zone 4"),
                ("life", "SET_CAMERA zone=12 on=1", "the scene has no camera zone 12"),
                ("life", "SET_CHANGE_CUBE zone=3 on=1", "the scene has no cube zone 3"),
                ("life", "ECHELLE zone=12 on=1", "the scene has no ladder zone 12"),
                ("life", "IF L_TRACK == 6 else L\nL:", f"{hero}'s Track has no LABEL 6"),
                ("life", "IF L_TRACK_OBJ(1) != 5 else L\nL:", "object 1's Track has no LABEL 5"),
                ("life", "MESSAGE text=8", "the texts of island 2 have no 8 (TEXT.HQR)"),
                ("life", "IF CHOICE == 8 else L\nL:", "the texts of island 2 have no 8 (TEXT.HQR)"),
                ("track", "SAMPLE sample=1", "there is no sample 1 (SAMPLES.HQR)"),
                ("track", "SAMPLE sample=3", "there is no sample 3 (SAMPLES.HQR)"),
                ("life", 'PLAY_ACF name="OUTRO"', "the list of films has no OUTRO (RESS.HQR)"),
                ("track", "ANIM anim=300",
                 f"{hero} has no animation 300 (RESS.HQR), so the engine gives it animation 0"),
                ("life", "ANIM_OBJ obj=1 anim=40",
                 "object 1 has no animation 40 (RESS.HQR), so the engine gives it animation 0"),
                ("life", "BODY body=146", f"{hero} has no body 146 (RESS.HQR), so the engine gives it body 0"),
                ("life", "IF ANIM == 300 else L\nL:", f"{hero} has no animation 300 (RESS.HQR)"),
                ("life", "IF BODY_OBJ(1) == -110 else L\nL:",
                 "BODY_OBJ is never negative, and the scripts have no way to compare it with 146"),
                ("life", "SET_USED_INVENTORY item=40", "there is no inventory slot 40, only 0 to 39"),
                ("life", "SET_VAR_CUBE var=80 value=1", "there is no cube variable 80, only 0 to 79"),
                ("life", "IF VAR_CUBE(3) == 0 else L\nL:",
                 "no script of the scene sets cube variable 3, so it is always 0")):
            with self.subTest(code):
                line = code.splitlines()[1 if code.startswith("SWITCH") else 0]
                got = self.warnings((0, "track", "LABEL label=5") if kind == "life" else (1, "track", ""),
                                    (0, kind, code), zones=(zone(12, 2), zone(4, 1), zone(3, 0, info4=200)))
                self.assertEqual(got, [f"{line}: {want}"])

    def test_sprites_have_no_bodies(self):
        self.assertEqual(self.warnings((1, "track", "ANIM anim=0"), flags=(0, scene_lint.SPRITE_3D)),
                         ["ANIM anim=0: object 1 is a sprite, which has no bodies and no animations"])

    def test_without_the_other_archives(self):
        """What needs a file that is not there is left out, the rest is not."""
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as folder:
            none = scene_lint.GameData(Path(folder) / "SCENE.HQR")
        self.assertEqual(self.warnings((0, "track", 'ANIM anim=300\nSAMPLE sample=1\nPLAY_ACF name="OUTRO"'),
                                       (1, "life", "MESSAGE text=8\nPOS_POINT point=9"), data=none),
                         ["POS_POINT point=9: there is no track point 9, the scene has 0 to 1"])

    def test_records(self):
        def said(line, obj=2):
            return self.warnings((obj, "record", line))

        sprite, both = "flags=SPRITE_3D", "flags=SPRITE_3D|ANIM_3DS num3ds=0 fps=1"
        for line in ("flags=CHECK_ZONE|OBJ_IN_WATER options=EXTRA_GIVE_MONEY|1 body=255 move=FOLLOW info3=1",
                     "sheet=15 anim=1 move=CIRCLE info3=1", f"{sprite} sprite=149 sheet=-1 anim=77", f"{sprite} sprite=-1",
                     f"{sprite}|SPRITE_CLIP sprite=9", f"{both} sprite=7", "x=0 z=32767 move=TRACK info3=77"):
            self.assertEqual(said(line), [])
        for line, want in (
                ("sheet=17 body=9", "there is no sheet 17, only 0 to 16 (RESS.HQR)"),
                ("sheet=-1", "there is no sheet -1, only 0 to 16 (RESS.HQR)"),
                ("sheet=16 body=0 anim=0", "object 2 has no body 0 (RESS.HQR)"),
                ("body=1", "object 2 has no body 1 (RESS.HQR), so the engine gives it body 0"),
                ("anim=40", "object 2 has no animation 40 (RESS.HQR), so the engine gives it animation 0"),
                (f"{sprite} sprite=150", "there is no sprite 150, only 0 to 149 (RESS.HQR)"),
                (f"{sprite} sprite=10", "there is no sprite 10, only 0 to 9 (RESS.HQR)"),
                (f"{both} sprite=8", "there is no sprite 8, only 0 to 7 (RESS.HQR)"),
                ("y=-1", "this is outside the scene, which is 0 to 32767"),
                ("flags=5|256|33554432", "the engine has nothing for 33554688 in it"),
                ("options=EXTRA_GIVE_LIFE|2", "the engine has nothing for 2 in it"),
                ("flags=SPRITE_CLIP", "SPRITE_CLIP only goes with SPRITE_3D"),
                ("flags=ANIM_3DS num3ds=0 fps=1", "ANIM_3DS only goes with SPRITE_3D"),
                ("life=0", "the object is dead when the scene starts"),
                ("move=14", "there is no move 14"),
                ("move=FOLLOW info3=-1", "there is no object -1, the scene has 0 to 2"),
                ("move=SAME_XZ info3=3", "there is no object 3, the scene has 0 to 2"),
                ("move=CIRCLE info3=2", "there is no track point 2, the scene has 0 to 1")):
            with self.subTest(line):
                self.assertEqual(said(line), [f"{line}: {want}"])
        self.assertEqual(said("z=-1", 0), ["z=-1: this is outside the scene, which is 0 to 32767"])
        # What a script gives an object that is a sprite
        script = (2, "track", "SPRITE sprite=150")
        self.assertEqual(self.warnings(script), [])
        self.assertEqual(self.warnings(script, flags=(1 << 10, 0)),
                         ["SPRITE sprite=150: there is no sprite 150, only 0 to 149 (RESS.HQR)"])

    def test_dead_code(self):
        unused = "nothing that runs sets this behaviour"
        self.assertEqual(self.warnings(
            (0, "track", "Start:\nLABEL label=1\nSTOP\nWAIT_ANIM\nWAIT_ANIM\nSTOP\nLABEL label=2\nBody:\n"
                         "WAIT_ANIM\nGOTO to Start\nLABEL label=3\nSTOP\nREM"),
            (0, "life", "SET_COMPORTEMENT life Next\nEND_COMPORTEMENT\nUSE_ONE_LITTLE_KEY\nEND_COMPORTEMENT\n"
                        "Next:\nIF COL == 0 else L\nEND_LIFE\nBULLE on=0\nL:\nELSE to M\nFULL_POINT\n"
                        "M:\nEND_COMPORTEMENT\n"
                        "Other:\nNO_BODY\nEND_COMPORTEMENT\nOwn:\nSET_COMPORTEMENT life Own"),
            # One script goes to another's
            (1, "life", "SET_COMPORTEMENT_OBJ obj=0 life Other"),
            # An object switched off
            (2, "life", "SUICIDE\nNO_BODY\nEND_COMPORTEMENT\nNO_BODY")),
            ["WAIT_ANIM: nothing gets here, behind STOP",
             "LABEL label=2: nothing that runs goes to this label",
             f"USE_ONE_LITTLE_KEY: {unused}",
             "BULLE on=0: nothing gets here, behind END_LIFE",
             "FULL_POINT: nothing gets here, behind ELSE",
             f"SET_COMPORTEMENT life Own: {unused}"])
        # What cannot run is not looked at any further, nor does it count as setting a variable.
        self.assertEqual(self.warnings((0, "life", "IF VAR_CUBE(1) == 0 else L\nL:\nEND_LIFE\n"
                                                   "SET_VAR_CUBE var=1 value=1\nPOS_POINT point=9")),
                         ["IF VAR_CUBE(1) == 0 else L: no script of the scene sets cube variable 1, so it is always 0",
                          "SET_VAR_CUBE var=1 value=1: nothing gets here, behind END_LIFE"])
        # Any label is one that a game variable can name.
        self.assertEqual([], self.warnings((0, "track", "STOP\nLABEL label=2\nWAIT_ANIM"),
                                           (0, "life", "VAR_GAME_TO_TRACK var=60")))

    def test_loops(self):
        def hangs(track, flags=0):
            got = self.warnings((1, "track", f"Loop:\n{track}\nGOTO to Loop"), flags=(0, flags))
            self.assertIn(got, ([], ["GOTO to Loop: this loop can go round without a wait, and then the game hangs"]))
            return bool(got)

        sprite, clip, anim_3ds = 1 << 10, 1 << 10 | 1 << 3, 1 << 10 | 1 << 18
        for track, flags in (
                ("NOP", 0),
                ("Again:\nLOOP count=3 counter=0 to Again", 0),
                ("ANIM anim=1", 0),
                ("GOTO_POINT point=0", 0),
                ("ANGLE beta=1024", 0),
                ("ANIM anim=1\nWAIT_NB_ANIM count=1 counter=0", 0),
                ("WAIT_NB_ANIM count=0 counter=0", 0),
                ("WAIT_NB_SECOND_RND seconds=1 timer=0", 0),
                ("WAIT_NB_SECOND seconds=0 timer=0", 0),
                ("FACE_TWINSEN state=-1", 0),
                ("WAIT_DOOR", 0),
                ("GOTO_POINT_3D point=0\nGOTO_POINT_3D point=1", 0),
                ("ANGLE beta=0\nANGLE beta=1024", sprite),
                ("WAIT_ANIM_3DS", 0),
                ("POS_POINT point=0\nPOS_POINT point=1\nBETA beta=0\nBETA beta=1", 0)):
            with self.subTest(track, flags=flags):
                self.assertTrue(hangs(track, flags))
        for track, flags in (
                ("WAIT_ANIM", 0),
                ("WAIT_NB_SECOND seconds=1 timer=0", 0),
                ("WAIT_NB_ANIM count=2 counter=0", 0),
                ("WAIT_NB_DIZIEME_RND tenths=2 timer=0", 0),
                ("GOTO_POINT point=0\nGOTO_POINT point=1", 0),
                ("POS_POINT point=0\nGOTO_SYM_POINT point=1", 0),
                ("ANGLE beta=0\nANGLE beta=1024", 0),
                ("BETA beta=0\nANGLE beta=1024", 0),
                ("ANGLE_RND beta=256 state=-1", 0),
                ("ANIM anim=0\nWAIT_NB_ANIM count=1 counter=0\nANIM anim=1", 0),
                ("WAIT_DOOR", clip),
                ("GOTO_POINT_3D point=0\nGOTO_POINT_3D point=1", sprite),
                ("WAIT_ANIM_3DS", anim_3ds),
                ("STOP", 0)):
            with self.subTest(track, flags=flags):
                self.assertFalse(hangs(track, flags))
        # LOOP goes on after its count, so what waits may be behind it.
        self.assertFalse(hangs("Again:\nLOOP count=3 counter=0 to Again\nWAIT_ANIM"))
        self.assertEqual(self.warnings((0, "life", "Loop:\nIF COL == 1 else L\nELSE to Loop\nL:")),
                         ["ELSE to Loop: this jumps back, and Life does not wait: the game hangs unless the "
                          "loop changes what it tests"])
        for life in ("ELSE to Two\nOne:\nEND_COMPORTEMENT\nTwo:\nELSE to One",
                     "Own:\nSET_COMPORTEMENT life Own\nEND_COMPORTEMENT"):
            self.assertEqual([], self.warnings((0, "life", life)))

    def test_an_edit_is_told_of_what_it_adds(self):
        """Not of what the scene had, but of what the edit does to scripts it leaves alone."""
        text = "== object {}\n-- life\n{}\nEND\n"
        old = scene_asm.assemble(text.format(0, "SET_VAR_CUBE var=1 value=1\nPOS_POINT point=9") +
                                 text.format(1, "POS_POINT point=8\nIF VAR_CUBE(1) == 1 else L\nL:"),
                                 "t", 0, made_up.record([(NOTHING, NOTHING)] * 2, []))
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as folder:
            hqr_path, text_path, out = (Path(folder) / name for name in ("SCENE.HQR", "e.txt", "NEW.HQR"))
            hqr_path.write_bytes(made_up.archive(old))

            def said(tool, *args):
                sys.argv = [tool.__name__, str(hqr_path), *map(str, args)]
                stdout, stderr = io.StringIO(), io.StringIO()
                with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
                    self.assertEqual(tool.main(), 0)
                return stdout.getvalue().splitlines(), stderr.getvalue().splitlines()

            text_path.write_text(text.format(0, "POS_POINT point=9"))
            self.assertEqual(said(scene_asm, "--cube", 0, text_path, "-o", out)[1],
                             ["cube 0's own listing:29: warning: IF: no script of the scene sets cube variable 1, "
                              "so it is always 0"])
            text_path.write_text(text.format(0, "SET_VAR_CUBE var=1 value=1\nPOS_POINT point=9\nPOS_POINT point=8"))
            self.assertEqual(said(scene_asm, "--cube", 0, text_path, "-o", out)[1],
                             [f"{text_path}:5: warning: POS_POINT: there is no track point 8, the scene has 0 to 1"])
            # Which of two is the new one cannot be told.
            text_path.write_text(text.format(0, "SET_VAR_CUBE var=1 value=1\nPOS_POINT point=9\nPOS_POINT point=9"))
            self.assertEqual(len(said(scene_asm, "--cube", 0, text_path, "-o", out)[1]), 2)
            self.assertTrue(out.exists())
            self.assertEqual(said(scene_lint)[0],
                             ["cube 0 object 0 life @3: POS_POINT point=9  "
                              "; there is no track point 9, the scene has 0 to 1",
                              "cube 0 object 1 life @0: POS_POINT point=8  "
                              "; there is no track point 8, the scene has 0 to 1",
                              "scenes: 1, warnings: 2, behaviours and labels nothing goes to: 0"])
            # An object the scene gets: with its line, and the scene's own warnings stay out of it
            new = "== object 2\n-- record\nflags=0\nsheet=15 x=0 y=0\nz=0 move=CIRCLE info3=2\n-- life\nPOS_POINT point=7\nEND\n"
            text_path.write_text(new)
            out_text, warned = said(scene_asm, "--cube", 0, text_path, "-o", out)
            self.assertEqual(warned, [
                f"{text_path}:7: warning: POS_POINT: there is no track point 7, the scene has 0 to 1",
                f"{text_path}:5: warning: info3=2: there is no track point 2, the scene has 0 to 1"])
            self.assertRegex(out_text[0], r"^cube 0: \d+ -> \d+ bytes; object 2 is new$")
            hqr_path.write_bytes(made_up.archive(scene_asm.assemble(
                text.format(0, "SET_LIFE_POINT_OBJ obj=9 points=1"), "t", 0, old)))
            text_path.write_text(new.replace("point=7", "point=1").replace("info3=2", "info3=1"))
            self.assertEqual(said(scene_asm, "--cube", 0, text_path, "-o", out)[1], [])
            # A scene with a script that does not decode: said, and replaced without a word
            hqr_path.write_bytes(made_up.archive(made_up.record([(b"\xfe\0", NOTHING)], [])))
            self.assertEqual(said(scene_lint)[0][0],
                             "cube 0: a script does not decode, see scene_disasm.py --check")
            text_path.write_text("== object 0\n-- track\nEND\n-- life\nEND\n")
            self.assertEqual(said(scene_asm, "--cube", 0, text_path, "-o", out)[1], [])


if __name__ == "__main__":
    unittest.main()
