#!/usr/bin/env python3
"""A script edited as text has to land in SCENE.HQR with everything that hangs on it moved.

The scenes are made up here, byte by byte, so what the tools should write is known without
asking them and without retail data. tests/automation/test_scene_asm.sh does the retail
scenes and runs an edited one in the engine.
"""
import contextlib
import io
from pathlib import Path
import re
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import hqr_inspect  # noqa: E402
import scene_asm  # noqa: E402
import scene_disasm as disasm  # noqa: E402

TRACK, LIFE = 0, 1
SPRITE_3D, ANIM_3DS = 1 << 10, 1 << 18

HERO_TRACK = bytes([
    9, 0,               #  0 LABEL label=0
    3, 1, 0,            #  2 ANIM anim=1
    18, 2, 0, 0, 0, 0,  #  5 WAIT_NB_SECOND seconds=2, its timer at 7
    9, 1,               # 11 LABEL label=1
    10, 0, 0,           # 13 GOTO to 0
    0])                 # 16 END
HERO_LIFE = bytes([
    13, 0, 0, 1, 13, 0,  #  0 SWIF COL == 1 else 13
    23, 11, 0,           #  6 SET_TRACK to 11
    24, 1, 2, 0,         #  9 SET_TRACK_OBJ 1 to 2
    34, 1, 4, 0,         # 13 SET_COMPORTEMENT_OBJ 1 to 4
    0])                  # 17 END
OTHER_TRACK = bytes([
    35, 1,          # 0 REM, NOP
    9, 5,           # 2 LABEL label=5
    7, 0, 8,        # 4 ANGLE beta=2048, which the engine marks when it starts turning
    11, 0])         # 7 STOP, END
OTHER_LIFE = bytes([
    25, 7, 0, 35,   # 0 MESSAGE text=7, END_COMPORTEMENT
    25, 8, 0, 35,   # 4 MESSAGE text=8, END_COMPORTEMENT
    0])             # 8 END
PATCHES = [(4, 0, TRACK, 7), (1, 0, LIFE, 0), (2, 1, TRACK, 5)]


def fields(flags, sheet, body=0, anim=1, sprite=7, at=(100, 200, 300), force=5, options=48, beta=1024,
           srot=30, move=0, info=(-2, 9, 10, 11), bonus=12, colour=13, num3ds=14, fps=24, armure=16, life=17):
    """An object's record, as LoadScene reads it."""
    out = struct.pack("<IhBHhhhhBhhhBhhhhhB", flags, sheet, body, anim, sprite, *at, force, options, beta,
                      srot, move, *info, bonus, colour)
    if flags & ANIM_3DS:
        out += struct.pack("<Ih", num3ds, fps)
    return out + bytes([armure, life])


def record(scripts, patches, checksum=1234, flags=(0, SPRITE_3D | ANIM_3DS), zones=(b"Z" * 60,),
           records=()):
    """A scene (LoadScene, DISKFUNC.CPP) with two points. scripts is a (Track, Life) for each
    object, patches (size, object, Track or Life, offset in it), flags those of the even
    objects and of the odd ones, records what fields() has for the objects that are to have
    others. The hero has the sheets 0 to 13 in RESS.HQR, object 1 has 14."""
    out, starts = bytearray(range(62)), {}
    for obj, pair in enumerate(scripts):
        if obj == 1:
            out += struct.pack("<H", len(scripts))
        if obj:
            out += dict(records).get(obj) or fields(flags[obj % 2], 13 + obj, move=7 if obj == 1 else 0)
        for kind, script in enumerate(pair):
            out += struct.pack("<H", len(script))
            starts[obj, kind] = len(out)
            out += script
    if len(scripts) == 1:
        out += struct.pack("<H", 1)
    out += struct.pack("<IH", checksum, len(zones)) + b"".join(zones) + struct.pack("<H", 2) + b"P" * 24
    out += struct.pack("<I", len(patches))
    for size, obj, kind, at in patches:
        out += struct.pack("<hh", size, starts[obj, kind] + at)
    return bytes(out)


SCENE = record([(HERO_TRACK, HERO_LIFE), (OTHER_TRACK, OTHER_LIFE)], PATCHES)


def archive(*scenes, packed=()):
    """A SCENE.HQR: the largest size, the scenes, an empty slot, the end of the file."""
    entries = [struct.pack("<I", max(map(len, scenes))), *scenes]
    table, body = [], b""
    first = 4 * (len(entries) + 2)
    for i, data in enumerate(entries):
        table.append(first + len(body))
        if i - 1 in packed:  # LZSS with nothing but literals
            lz = b"".join(b"\xff" + data[k:k + 8] for k in range(0, len(data), 8))
            body += struct.pack("<IIh", len(data), len(lz), 1) + lz
        else:
            body += struct.pack("<IIh", len(data), len(data), 0) + data
    return struct.pack(f"<{len(table) + 2}I", *table, 0, first + len(body)) + body


def text_of(scene, numbers=False):
    lines, errors = disasm.cube_listing(0, scene, numbers)
    assert not errors, errors
    return "\n".join(lines)


def without_checksum(scene):
    """The scene in front of its checksum and behind it, and the checksum."""
    _, pos, track, life = disasm.scripts_of(scene)[-1]
    at = pos + 4 + len(track) + len(life)
    return scene[:at] + scene[at + 4:], scene[at:at + 4]


GUARD = """
== object 2
-- record
flags = CHECK_OBJ_COL | CHECK_BRICK_COL|OBJ_FALLABLE   ; walks and falls
sheet=31 x=-1 y=0
z=32767
-- track
ANGLE beta=0
END
"""


class SceneAsm(unittest.TestCase):
    def test_a_record_is_listed_whole(self):
        for numbers, flags, options, anim, move in (
                (False, "SPRITE_CLIP|ANIM_3DS|OBJ_IN_WATER|16777216", "EXTRA_GIVE_MONEY|EXTRA_GIVE_LIFE|2",
                 "GEN_ANIM_MARCHE", "PINGOUIN"), (True, 1 << 3 | 1 << 18 | 1 << 21 | 1 << 24, 50, 1, "PINGOUIN")):
            scene = record([(b"\0", b"\0")] * 2, [], records={1: fields(
                1 << 3 | 1 << 18 | 1 << 21 | 1 << 24, 14, options=50, move=7)})
            self.assertEqual(re.findall(r"-- record\n(.*?)\n--", text_of(scene, numbers), re.S), [
                "  x=14648 y=15162 z=15676",
                f"  flags={flags}\n  sheet=14 body=0 anim={anim} sprite=7\n  x=100 y=200 z=300\n"
                f"  force=5 options={options}\n  beta=1024 srot=30 move={move}\n"
                "  info=-2 info1=9 info2=10 info3=11\n  bonus=12 colour=13\n  num3ds=14 fps=24\n"
                "  armure=16 life=17"])
            self.assertEqual(scene_asm.assemble(text_of(scene, numbers), "t", 0, scene), scene)
        self.assertIn("\n; points 0 ({0} {0} {0})  1 ({0} {0} {0})\n".format(0x50505050), text_of(scene))

    def test_a_field_changes_alone(self):
        """In a scene whose object 1 has a 3DS animation, and in one where it gets or loses one."""
        def change(text, before, after):
            scenes = [record([(HERO_TRACK, HERO_LIFE), (OTHER_TRACK, OTHER_LIFE)], PATCHES,
                             records={1: fields(sheet=14, move=7, **of)}) for of in (before, after)]
            got = scene_asm.assemble(f"== object 1\n-- record\n{text}", "t", 0, scenes[0])
            self.assertEqual(without_checksum(got)[0], without_checksum(scenes[1])[0])
            self.assertNotEqual(without_checksum(got)[1], without_checksum(scenes[0])[1])

        change("life=200 x=5", {"flags": ANIM_3DS}, {"flags": ANIM_3DS, "life": 200, "at": (5, 200, 300)})
        change("flags=1", {"flags": ANIM_3DS}, {"flags": 1})
        change("flags=ANIM_3DS|1 num3ds=3 fps=4", {"flags": 2}, {"flags": ANIM_3DS | 1, "num3ds": 3, "fps": 4})
        got = scene_asm.assemble("== object 0\n-- record\ny=-5", "t", 0, SCENE)
        self.assertEqual(got[:62], SCENE[:58] + b"\xfb\xff" + SCENE[60:62])

    def test_a_new_object(self):
        """Behind the others, with what hangs on the count and the offsets following."""
        old = [(HERO_TRACK, HERO_LIFE), (OTHER_TRACK, OTHER_LIFE)]
        usual = {"body": 0, "anim": 0, "force": 0, "options": 0, "beta": 0, "info": (-1, -1, -1, -1),
                 "bonus": 0, "colour": 0, "armure": 51, "life": 255}
        guard = fields(1 | 2 | 1 << 11, 31, sprite=0, at=(-1, 0, 32767), srot=40, **usual)
        want = record([*old, (bytes([7, 0, 0, 0]), b"\0")], PATCHES + [(2, 2, TRACK, 1)], records={2: guard})
        got = scene_asm.assemble(GUARD, "t", 0, SCENE)
        self.assertEqual(without_checksum(got)[0], without_checksum(want)[0])
        self.assertNotEqual(without_checksum(got)[1], without_checksum(SCENE)[1])
        self.assertEqual(scene_asm.assemble(text_of(got), "t", 0, got), got)

        # A sprite and one with an animation, named by a script of an object the scene had
        text = """DOOR = 3
== object 1
-- life
SET_TRACK_OBJ obj=DOOR track Open
END
== object 2
-- record
flags=SPRITE_3D sprite=100 x=1 y=2 z=3
== object 3
-- record
flags=SPRITE_3D|ANIM_3DS sprite=4 num3ds=5 fps=6 x=1 y=2 z=3 life=9
-- track
STOP
Open:
END
"""
        flat = dict(usual, sheet=-1, srot=0, at=(1, 2, 3))
        want = record([(HERO_TRACK, bytes([0])), (OTHER_TRACK, bytes([24, 3, 1, 0, 0])), (b"\0", b"\0"),
                       (bytes([11, 0]), b"\0")], [(4, 0, TRACK, 7), (2, 1, TRACK, 5)], records={
            2: fields(SPRITE_3D, sprite=100, **flat),
            3: fields(SPRITE_3D | ANIM_3DS, sprite=4, num3ds=5, fps=6, **{**flat, "life": 9})})
        got = scene_asm.assemble(text + "== object 0\n-- life\nEND\n", "t", 0, SCENE)
        self.assertEqual(without_checksum(got)[0], without_checksum(want)[0])

        # The first behind the hero, whose count is all there is behind his scripts
        alone = record([(HERO_TRACK, b"\0")], PATCHES[:1])
        got = scene_asm.assemble("== object 1\n-- record\nflags=0 sheet=14 x=0 y=0 z=0 move=PINGOUIN", "t", 0, alone)
        want = record([(HERO_TRACK, b"\0"), (b"\0", b"\0")], PATCHES[:1], records={
            1: fields(0, 14, sprite=0, at=(0, 0, 0), srot=40, move=7, **usual)})
        self.assertEqual(without_checksum(got)[0], without_checksum(want)[0])

    def test_errors_of_records(self):
        def errors(text, scene=SCENE):
            with self.assertRaises(scene_asm.AsmError) as caught:
                scene_asm.assemble(text, "t", 0, scene)
            return str(caught.exception).splitlines()

        new = "== object {}\n-- record\nflags=0 sheet=1 x=0 y=0 z=0\n"
        for obj, want in (
                (3, "cube 0 has objects 0 to 1, so a new one is object 2, not 3"),
                (100, "a scene has 100 objects at most, 0 to 99, so there can be no object 100")):
            self.assertEqual(errors(new.format(obj)), [f"t:2: {want}"])
        self.assertEqual(errors(new.format(2) + new.format(4)),
                         ["t:5: cube 0 has objects 0 to 2, so a new one is object 3, not 4"])
        full = "".join(new.format(obj) for obj in range(2, 100))
        self.assertEqual(len(disasm.scripts_of(scene_asm.assemble(full, "t", 0, SCENE))), 100)
        self.assertEqual(errors("== object 2\n-- track\nEND\n-- life\nEND"),
                         ["t:2: cube 0 has no object 2, and a new one needs a `-- record`"])
        alone = record([(b"\0", b"\0")], [])
        penguin = "object 1 is the Meca-Penguin's place, so its move is PINGOUIN"
        self.assertEqual(errors(new.format(1), alone), [f"t:2: {penguin}"])
        self.assertEqual(errors("== object 1\n-- record\nmove=TRACK"), [f"t:2: {penguin}"])
        other = record([(b"\0", b"\0")] * 2, [], records={1: fields(0, 14, options=-1)})  # as it was: no word
        self.assertEqual(scene_asm.assemble(text_of(other), "t", 0, other), other)
        for line, want in (
                ("x=1", "object 2's record lacks flags, sheet, y, z"),
                ("flags=SPRITE_3D sheet=1 x=0 y=0 z=0", "object 2's record lacks sprite"),
                ("flags=ANIM_3DS|SPRITE_3D sprite=1 x=0 y=0 z=0", "object 2's record lacks num3ds, fps"),
                ("flags=0 sheet=1 x=0 y=0 z=0 fps=1", "object 2's record has fps, which only go with ANIM_3DS")):
            self.assertEqual(errors(f"== object 2\n-- record\n{line}"), [f"t:2: {want}"])
        names = "flags, sheet, body, anim, sprite, x, y, z, force, options, beta, srot, move, info, info1, " \
                "info2, info3, bonus, colour, num3ds, fps, armure, life"
        for line, want in (
                ("armor=5", f"object 1's record has no field armor, only {names}"),
                ("GUARD = 5", f"object 1's record has no field GUARD, only {names}"),
                ("x=1 x=1", "object 1's record has x twice"),
                ("x=32768", "object 1's record: x is -32768 to 32767, not 32768"),
                ("life=-1", "object 1's record: life is 0 to 255, not -1"),
                ("flags=SOLID", "object 1's record: there is no flag SOLID"),
                ("flags=EXTRA_GIVE_LIFE", "object 1's record: there is no flag EXTRA_GIVE_LIFE"),
                ("life=1|2", "object 1's record: life is one number"),
                ("move=RUN", "object 1's record: there is no move RUN"),
                ("STOP", "object 1's record takes fields such as x=512, not 'STOP'"),
                ("x=1 y=", "object 1's record takes fields such as x=512, not 'y='"),
                ("x=1,2", "object 1's record takes fields such as x=512, not 'x=1,2'")):
            with self.subTest(line):
                self.assertEqual(errors(f"== object 1\n-- record\nbeta=0\n{line}"), [f"t:4: {want}"])
        self.assertEqual(errors("== object 0\n-- record\nlife=1"),
                         ["t:3: object 0's record has no field life, only x, y, z"])
        self.assertEqual(errors("== object 1\n-- record\n-- record"),
                         ["t:3: object 1's record is in the text twice"])
        self.assertEqual(errors("-- record"), ["t:1: `-- record` needs a line `== object N` above it"])

    def test_unchanged_text_gives_the_same_scene(self):
        self.assertEqual(scene_asm.assemble(text_of(SCENE), "t", 0, SCENE), SCENE)
        alone = record([(HERO_TRACK, bytes([13, 0, 0, 1, 6, 0, 0]))], PATCHES[:2])
        self.assertEqual(scene_asm.assemble(text_of(alone), "t", 0, alone), alone)

    def test_an_edit_moves_all_that_hangs_on_it(self):
        lines = text_of(SCENE).splitlines()
        for old, new in (("ANIM anim=GEN_ANIM_MARCHE", "SPEED speed=-3"), ("MESSAGE text=7", "MESSAGE_OBJ obj=0 text=9")):
            at, = [i for i, line in enumerate(lines) if line.endswith(old)]
            lines.insert(at, new)  # with no offset in front, as a person writes it
        # Three bytes more in the hero's Track, four in the other's Life.
        hero_track = HERO_TRACK[:2] + bytes([16, 0xFD, 0xFF]) + HERO_TRACK[2:]
        hero_life = bytearray(HERO_LIFE)
        hero_life[7], hero_life[15] = 14, 8
        other_life = bytes([44, 0, 9, 0]) + OTHER_LIFE
        want = record([(hero_track, bytes(hero_life)), (OTHER_TRACK, other_life)],
                      [(4, 0, TRACK, 10), (1, 0, LIFE, 0), (2, 1, TRACK, 5)])
        got = scene_asm.assemble("\n".join(lines), "t", 0, SCENE)
        self.assertEqual(without_checksum(got)[0], without_checksum(want)[0])
        self.assertNotEqual(without_checksum(got)[1], without_checksum(SCENE)[1],
                            "a save from the scene as it was has to start the new one afresh")

    def test_a_script_the_text_leaves_out_follows_the_ones_it_has(self):
        text = "== object 0\n-- track\nNOP\nL_0000:\nLABEL label=0\nL_0011:\nLABEL label=1\nEND\n"
        got = {o: pair for o, _, *pair in disasm.scripts_of(scene_asm.assemble(text, "t", 0, SCENE))}
        self.assertEqual(got[0], [bytes([1, 9, 0, 9, 1, 0]), HERO_LIFE[:7] + b"\x03" + HERO_LIFE[8:]])
        self.assertEqual(got[1], [OTHER_TRACK, OTHER_LIFE])
        with self.assertRaisesRegex(scene_asm.AsmError,
                                    r"^cube 0's own listing:\d+: there is no label L_0011 in object 0's track$"):
            scene_asm.assemble(text.replace("L_0011", "L_0012"), "t", 0, SCENE)

    def test_names(self):
        """The engine's names come from its headers, and the listing has them where it can."""
        named = """== object 0
-- track
ANIM anim=GEN_ANIM_MARCHE
END
-- life
IF VAR_GAME(FLAG_CHAPTER) == 2 else L
SET_VAR_GAME var=FLAG_CLOVER value=2
IF USE_INVENTORY(FLAG_MECA_PINGOUIN) == 1 else L
IF ANIM == GEN_ANIM_MARCHE else L
IF ANIM_OBJ(1) == GEN_ANIM_SAUTE else L
IF COMPORTEMENT_HERO == C_DISCRET else L
COMPORTEMENT_HERO comportement=C_NORMAL
BODY body=GEN_BODY_TUNIQUE
L:
SET_DIR_OBJ obj=1 move=NO_MOVE
END
"""
        numbers = named
        headers = "".join((ROOT / "SOURCES" / f).read_text("latin-1") for f in ("DEFINES.H", "COMMON.H"))
        for name in ("FLAG_CHAPTER", "FLAG_CLOVER", "FLAG_MECA_PINGOUIN", "GEN_ANIM_MARCHE", "GEN_ANIM_SAUTE",
                     "C_DISCRET", "C_NORMAL", "GEN_BODY_TUNIQUE", "NO_MOVE"):
            value, = re.findall(rf"^#define\s+{name}\s+(\d+)", headers, re.M)
            numbers = re.sub(rf"\b{name}\b", value, numbers)
        empty = record([(b"\0", b"\0")] * 2, [])
        scene = scene_asm.assemble(numbers, "t", 0, empty)
        self.assertEqual(scene_asm.assemble(named, "t", 0, empty), scene)

        def plain(text):
            """A listing without its records and offsets and with L for its one label."""
            text = re.sub(r"-- record\n(  .*\n)+", "", text)
            return re.sub(r"L_\d+", "L", re.sub(r"(?m)^ *\d+  |  track .*bytes$|^(; .*\n)+\n", "", text))

        self.assertEqual(plain(text_of(scene)).split("\n== object 1")[0], named)
        self.assertEqual(plain(text_of(scene, numbers=True)).split("\n== object 1")[0], numbers)

    def test_names_of_the_text(self):
        named = """
GUARD = 1        ; the one at the gate
Hello = 7
FAST = -300
opened = 3
== object 0
-- track
SPEED speed=FAST
GOTO_POINT point=GUARD
END
-- life
IF COL_OBJ(GUARD) == GUARD else L
L:
IF VAR_CUBE(opened) == 0 else L
MESSAGE_OBJ obj=GUARD text=Hello
SET_DIR move=FOLLOW info3=GUARD
END
"""
        numbers = re.sub(r"^\w+ = .*\n", "", named, flags=re.M)
        for name, value in (("GUARD", 1), ("Hello", 7), ("FAST", -300), ("opened", 3)):
            numbers = re.sub(rf"\b{name}\b", str(value), numbers)
        empty = record([(b"\0", b"\0")] * 2, [])
        self.assertEqual(scene_asm.assemble(named, "t", 0, empty), scene_asm.assemble(numbers, "t", 0, empty))

    def test_every_opcode_comes_back(self):
        """Also those no retail script has. Operands are all different and, where the
        type is unsigned, over the signed range."""
        value = 0

        def operand(t):
            nonlocal value
            value = (value + 1) % 100
            return struct.pack(disasm.FMT[t], value + (128 if t == "B" else 0))

        def test_of(func):
            return bytes([value % 6]) + operand("h" if disasm.FUNC[func][1] == 2 else
                                                "B" if func in disasm.FUNC_U8 else "b")

        def function(func):
            return bytes([disasm.DEFS["LF_" + func]]) + (operand("B") if disasm.FUNC[func][0] else b"")

        for kind, prefix, table in ((TRACK, "TM_", disasm.TRACK), (LIFE, "LM_", disasm.LIFE)):
            script = bytearray()

            def emit(name, func, move=0):
                script.append(disasm.DEFS[prefix + name])
                for _, t in table[name]:
                    if t in "JG":
                        script.extend(b"\0\0")
                    elif name in ("SET_TRACK", "SET_TRACK_OBJ", "SET_COMPORTEMENT_OBJ"):
                        script.extend(b"\0" if t == "B" else b"\0\0")
                    elif t in disasm.SIZE:
                        script.extend(operand(t))
                    elif t == "Z":
                        script.extend(b"A;B C\0")
                    elif t == "M":
                        script.extend(bytes([move]) + (operand("B") if move in disasm.MOVE_WITH_ARG else b""))
                    else:
                        script.extend((function(func) if t in "CF" else b"") + (test_of(func) if t in "CT" else b""))

            for name in sorted(table):
                if name not in ("END", "CASE", "OR_CASE"):
                    emit(name, "COL")
            if kind == LIFE:
                for func in sorted(disasm.FUNC):
                    emit("IF", func)
                    emit("SWITCH", func)
                    emit("CASE", func)
                    emit("OR_CASE", func)
                for move in range(15):
                    emit("SET_DIR", None, move)
            script.append(0)
            pair = (bytes(script), b"\0") if kind == TRACK else (b"\0", bytes(script))
            scene = record([pair], [])
            for numbers in (True, False):
                text = text_of(scene, numbers)
                self.assertNotIn("?", text)
                _, _, *got = disasm.scripts_of(scene_asm.assemble(text, "t", 0, scene))[0]
                self.assertEqual(tuple(got), pair)

    def test_a_case_has_the_width_of_the_last_switch(self):
        """One slot, not a stack: after a nested SWITCH the outer CASEs take its width."""
        life = bytes([113, 3,                   # SWITCH ZONE, a byte
                      115, 0, 0, 0, 0xFF,       # CASE next 0 == -1
                      113, 15, 9,               # SWITCH VAR_GAME(9), two bytes
                      118,                      # END_SWITCH
                      115, 0, 0, 0, 0xFF, 0xFF,  # CASE next 0 == -1
                      113, 11, 9,               # SWITCH VAR_CUBE(9), an unsigned byte
                      115, 0, 0, 0, 200,        # CASE next 0 == 200
                      0])
        scene = record([(b"\0", life)], [])
        self.assertIn("CASE next L_0000 == 200", text_of(scene))
        self.assertEqual(scene_asm.assemble(text_of(scene), "t", 0, scene), scene)

    def test_errors_name_their_line(self):
        def errors(track="", life="", more=""):
            text = f"== object 0\n-- track\n{track}\nEND\n-- life\n{life}\nEND\n{more}"
            with self.assertRaises(scene_asm.AsmError) as caught:
                scene_asm.assemble(text, "t.txt", 0, record([(b"\0", b"\0")], []))
            return str(caught.exception).splitlines()

        for track, want in (
                ("ANIMM anim=1", "ANIMM is not a track opcode"),
                ("SUICIDE", "SUICIDE is not a track opcode"),
                ("ANIM", "ANIM takes anim= here, not the end of the line"),
                ("ANIM body=1", "ANIM takes anim= here, not 'body=1'"),
                ("ANIM anim=1 2", "ANIM: '2' is left over"),
                ("BODY body=256", "BODY: body is 0 to 255, not 256"),
                ("BODY body=TUNIC", "BODY: there is no body TUNIC"),
                ("ANIM anim=FLAG_CHAPTER", "ANIM: there is no anim FLAG_CHAPTER"),
                ("FLAG_CHAPTER = 1", "FLAG_CHAPTER is a name for something already"),
                ("GUARD = 1\nGUARD = 1", "GUARD is a name for something already"),
                ("ANGLE beta=-32769", "ANGLE: beta is -32768 to 32767, not -32769"),
                ("GOTO to 12", "GOTO takes `to` and a label here, not 'to 12'"),
                ("GOTO to -1", "GOTO has to jump to a label"),
                ("GOTO to There", "there is no label There in object 0's track"),
                ('PLAY_ACF name="A', "PLAY_ACF takes name=\"...\" here, not 'name=\"'"),
                ("== here", "'== here' is neither a label nor an instruction")):
            self.assertEqual(errors(track=track), [f"t.txt:{3 + track.count(chr(10))}: {want}"])
        for life, want in (
                ("IF COL else L", "IF takes a comparison such as == 1 here, not 'else L'"),
                ("IF COLL == 1 else L", "COLL is not a condition"),
                ("IF COL(1) == 1 else L", "COL takes nothing in brackets"),
                ("IF COL_OBJ == 1 else L", "COL_OBJ takes its obj: COL_OBJ(0)"),
                ("IF COL_OBJ(GUARD) == 1 else L", "IF: there is no obj GUARD"),
                ("IF COL == GUARD else L", "IF: there is no COL GUARD"),
                ("IF COL == 128 else L", "IF: COL is -128 to 127, not 128"),
                ("CASE next L == 1", "CASE before any SWITCH"),
                ("SET_VAR_GAME var=FLAG_INV_FEWER value=1", "SET_VAR_GAME: there is no var FLAG_INV_FEWER"),
                ("SET_DIR move=RUN", "SET_DIR: there is no move RUN"),
                ("SET_DIR move=FOLLOW", "SET_DIR takes info3= here, not the end of the line"),
                ("SET_TRACK_OBJ obj=3 track L", "cube 0 has no object 3")):
            self.assertEqual(errors(life=life), [f"t.txt:6: {want}"])
        self.assertEqual(errors(track="END"), ["t.txt:4: END comes after END, which is a script's last instruction"])
        self.assertEqual(errors(track="A:\nNOP\nA:"), ["t.txt:5: object 0's track has label A twice"])
        self.assertEqual(errors(more="-- life\nEND"), ["t.txt:8: object 0's life is in the text twice"])
        self.assertEqual(errors(more="== object 1\nSTOP\n-- track\nSTOP"),
                         ["t.txt:9: 'STOP' is in no script: a line `-- track` or `-- life` starts one",
                          "t.txt:10: cube 0 has no object 1, and a new one needs a `-- record`",
                          "t.txt:10: object 1's track does not end with END"])
        # All of them at once, not the first alone
        self.assertEqual(len(errors(track="ANIM", life="IF COL")), 2)

    def test_limits(self):
        for track, want in (("STOP\n" * 0x7FFF, "is 32768 bytes, over 32767"),
                            ("ANGLE beta=0\n" * 501, "501 places a save keeps, over 500"),
                            ("STOP\n" * 32760 + "ANGLE beta=0\n", "reach past byte 32767")):
            with self.assertRaisesRegex(scene_asm.AsmError, want):
                scene_asm.assemble(f"== object 0\n-- track\n{track}END\n", "t", 0, record([(b"\0", b"\0")], []))

    def test_the_archive(self):
        other = record([(b"\0", b"\0")] * 3, [], checksum=99)
        data = archive(other, SCENE, other, packed=(0, 1, 2))
        before = [e[1:] for e in hqr_inspect.entries_of(data)]
        with tempfile.TemporaryDirectory(dir=Path.cwd()) as folder:
            old, text, new = (Path(folder) / name for name in ("SCENE.HQR", "cube1.txt", "NEW.HQR"))
            old.write_bytes(data)

            def run(*args):
                sys.argv = ["scene_asm.py", str(old), *map(str, args)]
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    return scene_asm.main(), out.getvalue()

            self.assertEqual(run("--check"), (0, "text and back: 3/3 scenes byte for byte\n"
                                                 "out of the new archive: 3/3 scenes byte for byte\n"))
            listing = "\n".join(disasm.cube_listing(1, SCENE)[0])
            edited = listing.replace("MESSAGE text=7", "MESSAGE text=7\nMESSAGE text=6\nMESSAGE text=5")
            text.write_bytes(edited.encode("utf-16"))  # as Windows PowerShell's > writes it
            code, said = run("--cube", 1, text, "-o", new)
            self.assertEqual(code, 0)
            self.assertEqual(said, f"cube 1: {len(SCENE)} -> {len(SCENE) + 6} bytes; "
                                   "object 0 life 18 -> 18, object 1 life 9 -> 15\n")
            self.assertEqual(old.read_bytes(), data)
            got = new.read_bytes()
        scene = scene_asm.assemble(edited, "t", 1, SCENE)
        after = [e[1:] for e in hqr_inspect.entries_of(got)]
        grown = len(scene) - before[2][2]
        self.assertEqual(len(got), len(data) + grown)
        self.assertEqual(scene_asm.entry(got, 0), struct.pack("<I", len(scene)))
        self.assertEqual(scene_asm.entry(got, 2), scene)
        self.assertEqual(after[2][0], before[2][0])
        # The entries around it are where they were, or moved, and still compressed
        for i, move in ((1, 0), (3, grown)):
            self.assertEqual(after[i], (before[i][0] + move, *before[i][1:]))
            a, b = after[i][0], before[i][0]
            self.assertEqual(got[a:a + 10 + after[i][2]], data[b:b + 10 + before[i][2]])
        self.assertEqual(after[4][0], 0)              # the empty slot
        self.assertEqual(after[5][0], len(got))       # the last one, the end of the file


if __name__ == "__main__":
    unittest.main()
