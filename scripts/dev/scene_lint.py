#!/usr/bin/env python3
"""Look for mistakes in the objects of SCENE.HQR, in their Life and Track scripts and records.

Usage:
  scene_lint.py <SCENE.HQR>             every scene
  scene_lint.py <SCENE.HQR> --cube N    one scene
  add --unused for the behaviours and Track labels nothing goes to

LBA2 only. scene_asm.py gives the same warnings, with their lines, for what an edit adds to
a scene. A warning is one of these:

  - a number of something that is not there: an object, track point, zone, cube variable,
    inventory slot or Track label of the scene; an animation or body the object's sheet
    (RESS.HQR) does not have; a sheet, sprite or film (RESS.HQR), a sample (SAMPLES.HQR) or a
    text (TEXT.HQR)
  - a cube variable the scene tests and never sets
  - instructions behind an end or a jump, which nothing gets to
  - a loop that never waits, in which the game hangs
  - a record that starts its object dead or outside the scene, or with flags the engine does
    not have or that do not go together

Of the scripts only what can run is looked at. RESS.HQR, SAMPLES.HQR and TEXT.HQR are read
where they lie beside SCENE.HQR, and what needs a missing one is left out.
"""
import argparse
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hqr_inspect  # noqa: E402
import scene_disasm as disasm  # noqa: E402
import text_dump  # noqa: E402

SPRITE_CLIP, SPRITE_3D, ANIM_3DS = (disasm.FLAGS[f] for f in ("SPRITE_CLIP", "SPRITE_3D", "ANIM_3DS"))

# The type of the zones an instruction or a condition works on (GERELIFE.CPP), and its name in
# docs/ZONES.md. They are found by Num, but type 0 by Info4.
ZONES = {
    "SET_CHANGE_CUBE": (0, "cube"), "SET_CAMERA": (1, "camera"), "ZONE": (2, "scenaric"),
    "ZONE_OBJ": (2, "scenaric"), "SET_GRM": (3, "grid"), "ECHELLE": (6, "ladder"),
    "ESCALATOR": (7, "escalator"), "SET_HIT_ZONE": (8, "hit"), "SET_RAIL": (9, "rail"),
    "RAIL": (9, "rail"),
}

# Conditions on a U8 of the object (GenBody, HitBy), which DoTest compares with a signed byte
UNSIGNED = {"BODY", "BODY_OBJ", "HIT_BY", "HIT_OBJ_BY"}

ENDS = {"END", "END_LIFE", "RETURN", "END_COMPORTEMENT", "SUICIDE", "GAME_OVER", "THE_END",
        "BRUTAL_EXIT", "STOP"}
JUMPS = {"ELSE", "BREAK", "OFFSET", "NEVERIF", "SNIF", "GOTO"}
# Instructions that do nothing by themselves. The compiler leaves them behind ends and jumps.
IDLE = ENDS | JUMPS | {"END_SWITCH", "DEFAULT", "REM", "NOP", "LABEL"}

# at: the instruction's offset in the script, name and args: what it is, unused: the text says
# that no script goes there. For a record at is the field and name the field with its value.
Warn = collections.namedtuple("Warn", "obj kind at name args text unused")


class GameData:
    """What the HQRs beside SCENE.HQR hold. None for a file that is not there."""

    def __init__(self, scene_path):
        folder = os.path.dirname(os.path.abspath(scene_path))
        self.files = {f.lower(): os.path.join(folder, f) for f in os.listdir(folder)}
        self.banks = {}
        self.samples = self.sheets = self.sprites = self.films = None
        if "samples.hqr" in self.files:
            entries, _ = hqr_inspect.entries(self.files["samples.hqr"])
            self.samples = {i for i, _, size, _, _ in entries if size is not None}
        if "ress.hqr" in self.files:
            entries, data = hqr_inspect.entries(self.files["ress.hqr"])
            file3d, films = (hqr_inspect.decompress_entry(data, *entries[disasm.DEFS[name]][1:])
                             for name in ("RESS_FILE3D", "RESS_ACFLIST"))
            starts = struct.unpack_from(f"<{struct.unpack_from('<I', file3d)[0] // 4}I", file3d)
            self.sheets = [sheet(file3d, start) for start in starts if start < len(file3d)]
            self.films = {film_name(f.decode("latin-1")) for f in re.findall(rb"[!-\xff]+", films)}
            # How many, by the list of their boxes, 16 bytes each.
            self.sprites = {name: (entries[disasm.DEFS[name]][2] or 0) // 16
                            for name in ("RESS_ANIM3DS_GPC", "RESS_GOODIES_GPC", "RESS_GOODRAW_GPC")}

    def texts(self, island):
        """The ids of the island's texts (InitDial, MESSAGE.CPP), in any language."""
        if "text.hqr" not in self.files:
            return None
        if island not in self.banks:
            bank = disasm.DEFS["START_FILE_ISLAND"] + island
            self.banks[island] = {row[0] for lang in range(len(text_dump.LANGUAGES))
                                  for row in text_dump.bank_rows(self.files["text.hqr"], lang, bank)}
        return self.banks[island]


def film_name(name):
    return name.split(".")[0].upper()  # as GetNumAcf compares them (PLAYACF.CPP)


def sheet(file3d, p):
    """The bodies and the animations in an object's sheet (SearchBody, SearchAnim, FICHE.CPP)."""
    bodies, anims = set(), set()
    while file3d[p] != 255:
        command = file3d[p]
        if command == disasm.DEFS["F_ANIM"]:
            anims.add(struct.unpack_from("<H", file3d, p + 1)[0])
            p += 1
        elif command == disasm.DEFS["F_BODY"]:
            bodies.add(file3d[p + 1])
        p += 2 + file3d[p + 2]
    return {"body": bodies, "anim": anims}


class Scene:
    """One scene's scripts, with what is around them that they can name."""

    def __init__(self, sc):
        objs, broken = disasm.decode_cube(sc)
        if broken:
            raise disasm.DecodeError("a script does not decode, see scene_disasm.py --check")
        self.island = sc[0]
        self.records = [record for _, record, *_ in disasm.scene_objects(sc)]
        self.flags = [record.get("flags", 0) for record in self.records]  # the hero has none here
        end = disasm.objects_end(sc)
        count, = struct.unpack_from("<H", sc, end + 4)  # behind the checksum
        self.zones = collections.defaultdict(set)
        for at in range(end + 6, end + 6 + 60 * count, 60):
            info4, zone_type, num = struct.unpack_from("<i12xhh", sc, at + 40)
            self.zones[zone_type].add(num if zone_type else info4)
        self.points = len(disasm.track_points(sc))
        self.code = {(obj, kind): {at: (name, args) for at, name, args in ins}
                     for obj, pair in objs.items() for kind, ins in enumerate(pair)}
        self.next = {key: dict(zip(code, list(code)[1:])) for key, code in self.code.items()}
        self.reached = self.walk()

    def after(self, key, at):
        """The places in its own script an instruction can go on at."""
        name, args = self.code[key][at]
        if name in ENDS:
            return []
        out = [v for _, v, t in args if t in "JG" and name != "SET_COMPORTEMENT"]
        return out if name in JUMPS else out + [self.next[key][at]]

    def walk(self):
        """Every instruction that can run, as (object, kind, offset)."""
        todo = [(*key, 0) for key in self.code]
        reached = set()
        while todo:
            obj, kind, at = todo.pop()
            if (obj, kind, at) in reached:
                continue
            reached.add((obj, kind, at))
            todo += [(obj, kind, to) for to in self.after((obj, kind), at)]
            name, args = self.code[obj, kind][at]
            ref = disasm.script_ref(obj, name, args) if kind else None
            if ref:
                todo.append(ref)
            elif name == "SET_COMPORTEMENT":
                todo.append((obj, 1, args[0][1]))
            elif name == "VAR_GAME_TO_TRACK":  # any label
                todo += [(obj, 0, s) for s, (n, _) in self.code[obj, 0].items() if n == "LABEL"]
        return reached

    def numbers(self, obj, name, args):
        """Every number in an instruction, as (what it stands for, value, the object it is
        about, where it is used, whether a condition compares with it)."""
        about = next((v for f, v, _ in args if f == "obj"), obj)
        for field, value, t in args:
            if t in "CFT":
                func, param, *test = value
                param_name = disasm.FUNC[func][0]
                if param is not None and t != "T":
                    yield disasm.meaning(func, param_name), param, obj, func, False
                # < and > work with numbers that are not there
                if test and test[0] in ("==", "!="):
                    yield disasm.ANSWER.get(func), test[1], param if param_name == "obj" else obj, func, True
            elif field == "info3":
                yield leads(args[-2][1]), value, obj, name, False
            else:
                yield disasm.meaning(name, field), value, about, name, False


def leads(move):
    """What an object with this move goes by, whose number is in its Info3 (DoDir, OBJECT.CPP)."""
    name = disasm.MOVE_BY_NUM.get(move, "")
    return "point" if name.startswith("CIRCLE") else "obj" if name.startswith(("FOLLOW", "SAME_XZ")) else None


def lint(sc, data):
    """The warnings for one scene, in the order of its scripts."""
    scene, out = Scene(sc), []

    def warn(at, text, unused=False):
        if text:
            out.append(Warn(*at, *scene.code[at[:2]][at[2]], text, unused))

    is_set = {args[0][1] for obj, kind, at in scene.reached
              for name, args in [scene.code[obj, kind][at]] if name in ("SET_VAR_CUBE", "ADD_VAR_CUBE")}
    for (obj, kind), code in scene.code.items():
        for at, (name, args) in code.items():
            if (obj, kind, at) not in scene.reached:
                continue
            for number in scene.numbers(obj, name, args):
                warn((obj, kind, at), missing(scene, data, is_set, *number))
            warn((obj, kind, at), hangs(scene, (obj, kind), at))
        for at, text, unused in dead(scene, obj, kind):
            warn((obj, kind, at), text, unused)
    for obj, record in enumerate(scene.records):
        words = disasm.record_words(obj, record)
        out += [Warn(obj, 2, field, words[field], [], text, False)
                for field, text in check_record(scene, data, obj, record) if text]
    return sorted(out, key=lambda w: w[:3])


def check_record(scene, data, obj, record):
    """What is wrong with an object's record, as (field, text or None)."""
    for field in "xyz":
        if record[field] < 0:
            yield field, "this is outside the scene, which is 0 to 32767"
    if obj == 0:
        return
    for field in ("flags", "options"):
        if unknown := record[field] & ~sum(disasm.NUM_BY_NAME[field].values()):
            yield field, f"the engine has nothing for {unknown} in it"
    for flag, name in ((SPRITE_CLIP, "SPRITE_CLIP"), (ANIM_3DS, "ANIM_3DS")):
        if record["flags"] & (flag | SPRITE_3D) == flag:
            yield "flags", f"{name} only goes with SPRITE_3D"
    if record["life"] == 0:
        yield "life", "the object is dead when the scene starts"
    fields = ("sprite",) if record["flags"] & SPRITE_3D else ("sheet", "body", "anim")
    for field in (*fields, "move", "info3"):
        what = leads(record["move"]) if field == "info3" else field
        yield field, missing(scene, data, set(), what, record[field], obj, "record", False)


def missing(scene, data, is_set, what, value, about, where, compared):
    """What is wrong with a number that is to stand for something, or None."""
    def outside(count, of):
        if not 0 <= value < count:
            return f"there is no {of} {value}, the scene has " + (f"0 to {count - 1}" if count else "none")

    if compared and value < 0:
        if where in UNSIGNED:
            return f"{where} is never negative, and the scripts have no way to compare it with {value & 255}"
        return None  # no object, no zone, no Track label yet
    if what == "obj":
        return outside(len(scene.flags), "object")
    if what == "point":
        return outside(scene.points, "track point")
    if what == "zone":
        zone_type, of = ZONES[where]
        if value not in scene.zones[zone_type]:
            return f"the scene has no {of} zone {value}"
    if what == "label":
        if ("LABEL", [("label", value, "B")]) not in scene.code.get((about, 0), {}).values():
            return f"object {about}'s Track has no LABEL {value}"
    if what == "var":
        if value >= disasm.DEFS["MAX_VARS_CUBE"]:
            return f"there is no cube variable {value}, only 0 to {disasm.DEFS['MAX_VARS_CUBE'] - 1}"
        if where == "VAR_CUBE" and value not in is_set:
            return f"no script of the scene sets cube variable {value}, so it is always 0"
    if what == "flag" and "VAR_GAME" not in where and value >= disasm.DEFS["MAX_INVENTORY"]:
        return f"there is no inventory slot {value}, only 0 to {disasm.DEFS['MAX_INVENTORY'] - 1}"
    if what == "text":
        texts = data.texts(scene.island)
        if texts is not None and value not in texts:
            return f"the texts of island {scene.island} have no {value} (TEXT.HQR)"
    if what == "sample" and data.samples is not None and value not in data.samples:
        return f"there is no sample {value} (SAMPLES.HQR)"
    if what == "name" and data.films is not None and film_name(value) not in data.films:
        return f"the list of films has no {value} (RESS.HQR)"
    if what == "move" and value and value not in disasm.MOVE_BY_NUM:
        return f"there is no move {value}"
    if what == "sheet" and data.sheets is not None and not 0 <= value < len(data.sheets):
        return f"there is no sheet {value}, only 0 to {len(data.sheets) - 1} (RESS.HQR)"
    if what == "sprite" and data.sprites is not None and scene.flags[about] & SPRITE_3D and value != -1:
        ress = ("RESS_ANIM3DS_GPC" if scene.flags[about] & ANIM_3DS  # InitSprite, OBJECT.CPP
                else "RESS_GOODIES_GPC" if value >= 100 else "RESS_GOODRAW_GPC")
        if not 0 <= value < data.sprites[ress]:
            return f"there is no sprite {value}, only 0 to {data.sprites[ress] - 1} (RESS.HQR)"
    if what in ("body", "anim") and about < len(scene.flags):
        return missing_model(scene, data, what, value, about, compared)
    return None


def missing_model(scene, data, what, value, about, compared):
    """The same for a body or an animation, which are numbers in the object's sheet."""
    if scene.flags[about] & SPRITE_3D:
        return f"object {about} is a sprite, which has no bodies and no animations"
    if data.sheets is None or what == "body" and value == disasm.DEFS["NO_BODY"]:
        return None
    # The hero has a sheet for each of his behaviours (LoadFicPerso, OBJECT.CPP).
    sheets = data.sheets[:disasm.DEFS["MAX_COMPORTEMENTS"]]
    if about:
        number = scene.records[about]["sheet"]
        if not 0 <= number < len(data.sheets):
            return None  # the record has a warning of its own
        sheets = data.sheets[number:][:1]
    if any(value in sheet[what] for sheet in sheets):
        return None
    of = {"body": "body", "anim": "animation"}[what]
    return (f"object {about} has no {of} {value} (RESS.HQR)"
            + (f", so the engine gives it {of} 0" if not compared and any(0 in sheet[what] for sheet in sheets)
               else ""))


def hangs(scene, key, at):
    """What is wrong with a jump back, or None. DoLife goes on until an instruction ends the
    behaviour, DoTrack until one waits."""
    name, args = scene.code[key][at]
    back = [v for _, v, t in args if t in "JG" and v <= at]
    if not back or name in ("SET_COMPORTEMENT", "LOOP"):
        return None
    if key[1]:
        todo, seen = back, set()
        while todo:
            to = todo.pop()
            if to == at:
                return ("this jumps back, and Life does not wait: the game hangs unless the loop "
                        "changes what it tests")
            if to not in seen:
                seen.add(to)
                todo += scene.after(key, to)
        return None
    loop, to = [], back[0]
    while to not in loop and scene.code[key][to][0] not in ENDS:
        loop.append(to)
        # LOOP goes on after so many times
        to = scene.next[key][to] if scene.code[key][to][0] == "LOOP" else scene.after(key, to)[0]
    if at not in loop or waits([scene.code[key][to] for to in loop], scene.flags[key[0]]):
        return None
    return "this loop can go round without a wait, and then the game hangs"


def waits(loop, flags):
    """Whether a Track that goes round these instructions always comes to one that waits
    (DoTrack, GERETRAK.CPP). One point or one angle alone is not enough: once the object is
    there it no longer waits for it."""
    anims = {args[0][1] for name, args in loop if name == "ANIM"}
    points, angles, to_point, to_angle = set(), set(), False, False
    for name, args in loop:
        n = args[0][1] if args else None
        if name == "WAIT_ANIM" or name == "ANIM" and flags & SPRITE_3D:
            return True
        # MyRnd(1) is 0, and one animation that has ended stays so until the next begins.
        if name.startswith("WAIT_NB_") and (n > 1 or n == 1 and (
                len(anims) > 1 if name == "WAIT_NB_ANIM" else not name.endswith("_RND"))):
            return True
        if name == "WAIT_DOOR" and flags & SPRITE_CLIP or name.endswith("_3DS") and flags & ANIM_3DS \
                and name.startswith("WAIT_"):
            return True
        if name in ("GOTO_POINT", "GOTO_SYM_POINT", "POS_POINT") or name == "GOTO_POINT_3D" and flags & SPRITE_3D:
            points.add(n)
            to_point |= name != "POS_POINT"
        if not flags & SPRITE_3D:
            if name == "ANGLE_RND":
                return True
            if name in ("ANGLE", "FACE_TWINSEN", "BETA"):
                angles.add(name if name == "FACE_TWINSEN" else n)
                to_angle |= name != "BETA"
    return to_point and len(points) > 1 or to_angle and len(angles) > 1


def dead(scene, obj, kind):
    """The stretches of a script nothing gets to, as (offset, what is wrong, unused)."""
    behind = before = None
    # An object whose Life begins with one of these is switched off, whatever is behind it.
    if scene.code[obj, 1][0][0] in ("SUICIDE", "END_LIFE"):
        return
    for at, (name, _) in scene.code[obj, kind].items():
        if (obj, kind, at) in scene.reached:
            behind = None
        elif not behind or before in (("END_COMPORTEMENT",) if kind else ENDS | JUMPS):
            behind, label = before, None  # a stretch begins
        if behind and behind != "told":
            if name == "LABEL" and label is None:
                label = at
            elif name not in IDLE:
                if label is not None:
                    yield label, "nothing that runs goes to this label", True
                elif behind == "END_COMPORTEMENT":
                    yield at, "nothing that runs sets this behaviour", True
                else:
                    yield at, f"nothing gets here, behind {behind}", False
                behind = "told"
        before = name


def added(old, new, data):
    """The warnings for a scene that it did not have as it was. If one it had comes more
    often now, all of them."""
    def key(w):  # without how many the scene has, which a new object changes
        return w.obj, w.kind, w.name, w.text.partition(", the scene has")[0]

    try:
        had = collections.Counter(map(key, lint(old, data)))
    except disasm.DecodeError:
        had = collections.Counter()
    now = lint(new, data)
    have = collections.Counter(map(key, now))
    return [w for w in now if have[key(w)] > had[key(w)]]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("hqr", help="path to SCENE.HQR")
    ap.add_argument("--cube", type=int, help="this scene only")
    ap.add_argument("--unused", action="store_true",
                    help="list the behaviours and Track labels nothing goes to as well")
    a = ap.parse_args()
    data = GameData(a.hqr)
    count = collections.Counter()
    for cube, sc in disasm.cubes(a.hqr):
        if a.cube not in (None, cube):
            continue
        count["scenes"] += 1
        try:
            found = lint(sc, data)
        except disasm.DecodeError as e:
            print(f"cube {cube}: {e}")
            continue
        for w in found:
            count["unused" if w.unused else "warnings"] += 1
            if a.unused or not w.unused:
                text = " ".join([w.name] + disasm.operands(w.obj, w.name, w.args, {}))
                print(f"cube {cube} object {w.obj} {disasm.KINDS[w.kind]} @{w.at}: {text}  ; {w.text}")
    if not count["scenes"]:
        sys.exit(f"no cube {a.cube} in {a.hqr}")
    print(f"scenes: {count['scenes']}, warnings: {count['warnings']}, "
          f"behaviours and labels nothing goes to: {count['unused']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
