#!/usr/bin/env python3
"""Assemble a scene's objects from scene_disasm.py's text and put them back in SCENE.HQR: their
Life and Track scripts and their records.

  scene_disasm.py SCENE.HQR --cube 0 > cube0.txt
  (edit cube0.txt)
  scene_asm.py SCENE.HQR --cube 0 cube0.txt -o NEW.HQR

Usage:
  scene_asm.py <SCENE.HQR> --cube N <scripts.txt> -o <OUT.HQR>
  scene_asm.py <SCENE.HQR> --check [-o <OUT.HQR>]   put every scene through text and back

LBA2 only. The text is the listing scene_disasm.py --cube prints, one instruction to a
line, and the operands are read in the listing's order and form. The number in front of
an instruction is where it was: it is ignored, and a new line needs none. A place in a
script is named by a label on a line of its own, any word and a colon. A script the text
leaves out stays as the scene has it. `;` starts a comment.

Under a line `-- record` are the object's fields, any number to a line, and a field the text
leaves out stays too. An object with the number after the scene's last is a new one. It needs
a record with flags, x, y, z and a sheet, or a sprite with SPRITE_3D. The other fields it
leaves out get what most objects have, and a script it leaves out is just END.

Where an operand is a number, one of the engine's names for it does as well, as the listing
has them, and so does a name of the text's own, which a line `NAME = number` above it makes.

Everything in the scene that hangs on the objects follows them: their count, jumps, the
offsets scripts hand to each other, the lengths, the table of script bytes a save keeps, the
checksum that tells an older save the scene has changed, and entry 0, the size of the
largest scene. docs/SCRIPTS.md has the format.

What scene_lint.py finds in the scene that was not there before is printed as a warning,
with its line. The file is written all the same.

--check fails (exit 1) unless every scene comes back byte for byte, from the listing with
the engine's names and from the one with bare numbers, and again out of an archive with
every scene written anew; -o keeps that archive.
"""
import argparse
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hqr_inspect  # noqa: E402
import scene_disasm as disasm  # noqa: E402
import scene_lint  # noqa: E402

NUMBER = r"-?\d+|[A-Za-z_]\w*"  # a number or a name for one
TESTS = {sym: disasm.DEFS["LT_" + name] for name, sym in disasm.TEST_SYM.items()}
MAX_SCRIPT = 0x7FFF  # lengths and jumps are s16
MAX_PATCHES = 500    # SOURCES/PATCH.H

# What a new object gets for a field its record leaves out: what most objects of the shipped
# scenes have, those with a body and the sprites.
DEFAULTS = {"body": 0, "anim": 0, "force": 0, "options": 0, "beta": 0, "move": 0,
            "info": -1, "info1": -1, "info2": -1, "info3": -1, "bonus": 0, "colour": 0,
            "armure": 51, "life": 255}
DEFAULTS_BODY = {**DEFAULTS, "sprite": 0, "srot": 40}
DEFAULTS_SPRITE = {**DEFAULTS, "sheet": -1, "srot": 0}


class AsmError(Exception):
    """One line for each thing wrong with the text."""


def value_of(text, field, t, what, names, by):
    """The number that stands for a field in the text by has: the number itself, one of the
    engine's names for it or one of the text's own."""
    known = {**names, **disasm.NUM_BY_NAME.get(what, {})}
    if not re.fullmatch(r"-?\d+", text) and text not in known:
        raise AsmError(f"{by}: there is no {field} {text}")
    bits, value = 8 * disasm.SIZE[t], known[text] if text in known else int(text)
    low = -(1 << bits - 1) if t in "bh" else 0
    if not low <= value < low + (1 << bits):
        raise AsmError(f"{by}: {field} is {low} to {low + (1 << bits) - 1}, not {value}")
    return value


def move_of(text):
    return str(disasm.DEFS.get("MOVE_" + text, text))


class Script:
    """One Track or Life being assembled."""

    def __init__(self, obj, kind, where, names):
        self.obj, self.kind, self.where = obj, kind, where
        self.names = names  # the text's own: name -> number
        self.code = bytearray()
        self.lines = {}    # offset of an instruction -> the line it is on
        self.labels = {}   # name -> offset
        self.offsets = []  # (position in code, (object, kind), label, the line it is on)
        self.patches = []  # (size, offset) of the bytes the engine rewrites as it runs
        self.last = None   # the last instruction's name
        self.switch = None  # the function of the last SWITCH, whose width its CASEs have

    def __str__(self):
        return f"object {self.obj}'s {disasm.KINDS[self.kind]}"

    def add(self, name, rest, where):
        """Append one instruction, given its name and the text of its operands."""
        spec = disasm.LIFE if self.kind else disasm.TRACK
        if name not in spec:
            raise AsmError(f"{name} is not a {disasm.KINDS[self.kind]} opcode")
        if self.last == "END":
            raise AsmError(f"{name} comes after END, which is a script's last instruction")
        start, args, offsets, patches = len(self.code), [], [], []
        code = bytearray([disasm.DEFS[("LM_" if self.kind else "TM_") + name]])

        def take(pattern, what):
            nonlocal rest
            m = re.match(rf"(?:{pattern})(?!\w)\s*", rest)
            if not m:
                raise AsmError(f"{name} takes {what} here, not {repr(rest) if rest else 'the end of the line'}")
            rest = rest[m.end():]
            return m

        def number(field, t, text, what=None):
            value = value_of(text, field, t, what, self.names, name)
            args.append((field, value, t))
            code.extend(struct.pack(disasm.FMT[t], value))

        def function():
            m = take(r"([A-Z]\w*)(?:\((\w+)\))?", "a condition")
            if m[1] not in disasm.FUNC:
                raise AsmError(f"{m[1]} is not a condition")
            param = disasm.FUNC[m[1]][0]
            if (param is None) != (m[2] is None):
                raise AsmError(f"{m[1]} takes " + (f"its {param}: {m[1]}(0)" if param else "nothing in brackets"))
            code.append(disasm.DEFS["LF_" + m[1]])
            if param:
                number(param, "B", m[2], disasm.meaning(m[1], param))
            return m[1]

        def test(func):
            m = take(rf"(==|!=|<=|>=|<|>)\s*({NUMBER})", "a comparison such as == 1")
            code.append(TESTS[m[1]])
            wide = disasm.FUNC[func][1] == 2
            number(func, "h" if wide else "B" if func in disasm.FUNC_U8 else "b", m[2],
                   disasm.ANSWER.get(func))

        for field, t in spec[name]:
            # The offset another script is entered at is a plain s16 in the tables.
            handed = t == "h" and field in ("track", "life")
            if t in "JG" or handed:
                label = take(rf"{field}[\s=]+([A-Za-z_]\w*|-1)", f"`{field}` and a label")[1]
                if label == "-1":  # hands over no script at all
                    if not handed:
                        raise AsmError(f"{name} has to jump to a label")
                elif handed:
                    target, kind, _ = disasm.script_ref(self.obj, name, args + [(field, 0, t)])
                    offsets.append((start + len(code), (target, kind), label, where))
                else:
                    offsets.append((start + len(code), (self.obj, self.kind), label, where))
                number(field, "h", "-1")
            elif t == "C":
                test(function())
            elif t == "F":
                self.switch = function()
            elif t == "T":
                # As in the interpreter: the last SWITCH run, even a nested one that has ended.
                if self.switch is None:
                    raise AsmError(f"{name} before any SWITCH")
                test(self.switch)
            elif t == "Z":
                name_text = take(rf'{field}="([\x01-!#-\xff]*)"', f'{field}="..."')[1]
                code.extend(name_text.encode("latin-1") + b"\0")
            elif t == "M":
                move = take(rf"{field}=(\w+)", f"{field}=")[1]
                number(field, "B", move_of(move), "move")
                if args[-1][1] in disasm.MOVE_WITH_ARG:
                    number("info3", "B", take(rf"info3=({NUMBER})", "info3=")[1])
            else:
                at = start + len(code)
                number(field, t, take(rf"{field}=({NUMBER})", f"{field}=")[1],
                       disasm.meaning(name, field))
                if self.kind == 0 and (field in ("timer", "counter", "state") or name == "ANGLE"):
                    patches.append((disasm.SIZE[t], at))
        if rest:
            raise AsmError(f"{name}: {rest!r} is left over")
        if self.kind == 1 and name in ("SWIF", "SNIF", "ONEIF", "NEVERIF"):
            patches.append((1, start))  # the opcode itself
        self.lines[start] = where
        self.code += code
        self.offsets += offsets
        self.patches += patches
        self.last = name


class Record:
    """The record of one object being assembled."""

    def __init__(self, obj, where, names):
        self.obj, self.where, self.names = obj, where, names
        self.fields = {}  # field -> value
        self.lines = {}   # field -> the line it is on

    def __str__(self):
        return f"object {self.obj}'s record"

    def add(self, line, where):
        """Read a line of fields."""
        types = dict(disasm.record_fields(self.obj, disasm.FLAGS["ANIM_3DS"]))
        while line:
            m = re.match(rf"(\w+)\s*=\s*((?:{NUMBER})(?:\s*\|\s*(?:{NUMBER}))*)(?!\S)\s*", line)
            if not m:
                raise AsmError(f"{self} takes fields such as x=512, not {line!r}")
            field, words, line = m[1], re.split(r"\s*\|\s*", m[2]), line[m.end():]
            if field not in types:
                raise AsmError(f"{self} has no field {field}, only {', '.join(types)}")
            if field in self.fields:
                raise AsmError(f"{self} has {field} twice")
            many = field in ("flags", "options")
            if len(words) > 1 and not many:
                raise AsmError(f"{self}: {field} is one number")
            value = 0
            for word in words:
                value |= value_of(move_of(word) if field == "move" else word, field[:-1] if many else field,
                                  types[field], field, self.names, self)
            self.fields[field], self.lines[field] = value, where

    def whole(self, old):
        """Every field, with what the text leaves out from the object as it was, or from
        DEFAULTS if it is None."""
        flags = self.fields.get("flags", old.get("flags", 0) if old else 0)
        values = {**(old or (DEFAULTS_SPRITE if flags & disasm.FLAGS["SPRITE_3D"] else DEFAULTS_BODY)),
                  **self.fields}
        fields = [field for field, _ in disasm.record_fields(self.obj, flags)]
        if lacking := [field for field in fields if field not in values]:
            raise AsmError(f"{self} lacks {', '.join(lacking)}")
        if idle := [field for field in self.fields if field not in fields]:
            raise AsmError(f"{self} has {' and '.join(idle)}, which only go with ANIM_3DS")
        if self.obj == disasm.DEFS["NUM_PINGOUIN"] and values != old \
                and values["move"] != disasm.DEFS["MOVE_PINGOUIN"]:
            raise AsmError("object 1 is the Meca-Penguin's place, so its move is PINGOUIN")
        return {field: values[field] for field in fields}


def read_text(text, source, errors):
    """What a listing has: {(object, 0 Track or 1 Life): Script} and {object: Record}."""
    scripts, records, names, obj, script = {}, {}, {}, None, None
    for n, line in enumerate(text.splitlines(), 1):
        where = f"{source}:{n}"
        line = re.match(r'(?:[^;"]|"[^"]*")*"?', line)[0].strip()
        if not line:
            continue
        try:
            if m := re.fullmatch(r"== object (\d+)\b.*", line):
                obj, script = int(m[1]), None
            elif m := re.fullmatch(r"-- (track|life|record)", line):
                if obj is None:
                    raise AsmError(f"`{line}` needs a line `== object N` above it")
                kind = disasm.KINDS.index(m[1])
                at, there = (obj, records) if m[1] == "record" else ((obj, kind), scripts)
                script = Record(obj, where, names) if there is records else Script(obj, kind, where, names)
                if at in there:
                    raise AsmError(f"{script} is in the text twice")
                there[at] = script
            elif isinstance(script, Record):
                script.add(line, where)
            elif m := re.fullmatch(r"([A-Za-z_]\w*)\s*=\s*(-?\d+)", line):
                if m[1] in names or any(m[1] in known for known in disasm.NUM_BY_NAME.values()):
                    raise AsmError(f"{m[1]} is a name for something already")
                names[m[1]] = int(m[2])
            elif script is None:
                raise AsmError(f"{line!r} is in no script: a line `-- track` or `-- life` starts one")
            elif m := re.fullmatch(r"([A-Za-z_]\w*):", line):
                if m[1] in script.labels:
                    raise AsmError(f"{script} has label {m[1]} twice")
                script.labels[m[1]] = len(script.code)
            elif m := re.fullmatch(r"(?:\d+\s+)?([A-Za-z]\w*)\s*(.*)", line):
                script.add(m[1], m[2], where)
            else:
                raise AsmError(f"{line!r} is neither a label nor an instruction")
        except AsmError as e:
            errors.append(f"{where}: {e}")
    return scripts, records


def add_objects(cube, count, scripts, records, errors):
    """See to it that the objects the text has and the scene has not come after its last."""
    most = disasm.DEFS["MAX_OBJETS"]
    for obj in sorted({obj for obj, _ in scripts} | set(records)):
        if obj < count:
            continue
        where = (records.get(obj) or scripts.get((obj, 0)) or scripts[obj, 1]).where
        if obj not in records:
            errors.append(f"{where}: cube {cube} has no object {obj}, and a new one needs a `-- record`")
        elif obj >= most:
            errors.append(f"{where}: a scene has {most} objects at most, 0 to {most - 1}, so there "
                          f"can be no object {obj}")
        elif obj > count:
            errors.append(f"{where}: cube {cube} has objects 0 to {count - 1}, so a new one is "
                          f"object {count}, not {obj}")
        count = obj + 1
        for kind in (0, 1):
            if (obj, kind) not in scripts:
                scripts[obj, kind] = Script(obj, kind, where, {})
                scripts[obj, kind].add("END", "", where)


def assemble(text, source, cube, scene, lines=None):
    """The scene with the objects the text has. AsmError if anything is wrong with them.
    lines, if given, gets the line of each instruction, (object, kind, offset) -> line, and of
    each field of a record, (object, 2, field) -> line."""
    errors = []
    scripts, records = read_text(text, source, errors)
    there = [(obj, kind) for obj, _, _, _ in disasm.scripts_of(scene) for kind in (0, 1)]
    add_objects(cube, len(there) // 2, scripts, records, errors)
    whole = {obj: record for obj, record, *_ in disasm.scene_objects(scene)}
    for obj, record in records.items():
        try:
            whole[obj] = record.whole(whole.get(obj))
        except AsmError as e:
            errors.append(f"{record.where}: {e}")
    if any(at not in scripts for at in there):
        # What the text leaves out: from the scene, through its own listing, so that it
        # follows the labels of the scripts that did change.
        own, broken = disasm.cube_listing(cube, scene)
        if broken:
            raise AsmError(f"cube {cube}: a script does not decode, see scene_disasm.py --check")
        scripts = {**read_text("\n".join(own), f"cube {cube}'s own listing", errors)[0], **scripts}
    for script in scripts.values():
        if script.last != "END":
            errors.append(f"{script.where}: {script} does not end with END")
        if len(script.code) > MAX_SCRIPT:
            errors.append(f"{script.where}: {script} is {len(script.code)} bytes, over {MAX_SCRIPT}")
        for pos, target, label, where in script.offsets:
            if target not in scripts:
                errors.append(f"{where}: cube {cube} has no object {target[0]}")
            elif label not in scripts[target].labels:
                errors.append(f"{where}: there is no label {label} in {scripts[target]}")
            else:
                struct.pack_into("<H", script.code, pos, scripts[target].labels[label] & 0xFFFF)
    if errors:
        raise AsmError("\n".join(errors))
    if lines is not None:
        lines.update({(*at, start): where for at, script in scripts.items()
                      for start, where in script.lines.items()})
        lines.update({(obj, 2, field): record.lines.get(field, record.where)
                      for obj, record in records.items() for field in whole[obj]})
    new = rebuild(scene, whole, scripts, cube)
    # The disassembler has the last word on what a sound scene is.
    broken = disasm.decode_cube(new)[1]
    if broken:
        raise AsmError("\n".join(f"cube {cube} object {o} {kind}: {e}" for o, kind, _, e in broken))
    return new


def rebuild(scene, records, scripts, cube):
    """The scene's bytes around new objects (LoadScene, DISKFUNC.CPP)."""
    out, patches = bytearray(scene[:disasm.SCENE_HEADER]), []
    for obj, record in sorted(records.items()):
        for field, t in disasm.record_fields(obj, record.get("flags", 0)):
            out += struct.pack(disasm.FMT[t], record[field])
        for kind in (0, 1):
            code = scripts[obj, kind].code
            out += struct.pack("<H", len(code))
            patches += [(size, len(out) + at) for size, at in scripts[obj, kind].patches]
            out += code
        if obj == 0:
            out += struct.pack("<H", len(records))
    done = disasm.objects_end(scene)
    checksum, zones = struct.unpack_from("<IH", scene, done)
    points_at = done + 6 + 60 * zones
    table_at = points_at + 2 + 12 * struct.unpack_from("<H", scene, points_at)[0]
    old, = struct.unpack_from("<I", scene, table_at)
    if len(patches) > MAX_PATCHES:
        raise AsmError(f"cube {cube}: its scripts have {len(patches)} places a save keeps, over {MAX_PATCHES}")
    if any(at + size > MAX_SCRIPT + 1 for size, at in patches):
        raise AsmError(f"cube {cube}: its scripts reach past byte {MAX_SCRIPT}, the last a save can keep")
    table = struct.pack("<I", len(patches)) + b"".join(struct.pack("<HH", *p) for p in patches)
    tail = scene[done + 4:table_at] + table + scene[table_at + 4 + 4 * old:]
    if out + tail != scene[:done] + scene[done + 4:]:
        checksum = zlib.crc32(out + tail)
    return bytes(out + struct.pack("<I", checksum) + tail)


def put_scene(data, cube, scene):
    """The archive with one scene replaced, and entry 0 no smaller than it."""
    data = hqr_inspect.replace_entry(data, disasm.entry_of(cube), scene)
    largest, = struct.unpack("<I", entry(data, 0))
    if len(scene) > largest:
        data = hqr_inspect.replace_entry(data, 0, struct.pack("<I", len(scene)))
    return data


def entry(data, index):
    _, off, size, csize, method = hqr_inspect.entries_of(data)[index]
    return hqr_inspect.decompress_entry(data, off, size, csize, method)


def cmd_check(path, out):
    scenes = list(disasm.cubes(path))
    with open(path, "rb") as f:
        data = f.read()
    largest = entry(data, 0)
    bad = 0
    for cube, scene in scenes:
        try:
            for numbers in (True, False):
                lines, _ = disasm.cube_listing(cube, scene, numbers)
                new = assemble("\n".join(lines), f"cube {cube}'s listing", cube, scene)
                if new != scene:
                    break
        except (AsmError, disasm.DecodeError) as e:
            print(f"FAIL cube {cube}: {e}")
            bad += 1
            continue
        if new != scene:
            at = next((i for i, (a, b) in enumerate(zip(new, scene)) if a != b), min(len(new), len(scene)))
            print(f"FAIL cube {cube}: comes back different from byte {at} on")
            bad += 1
        data = put_scene(data, cube, new)
    print(f"text and back: {len(scenes) - bad}/{len(scenes)} scenes byte for byte")
    kept = sum(entry(data, disasm.entry_of(cube)) == scene for cube, scene in scenes)
    print(f"out of the new archive: {kept}/{len(scenes)} scenes byte for byte")
    if entry(data, 0) != largest:
        print("FAIL entry 0, the size of the largest scene, changed")
        bad += 1
    if out:
        with open(out, "wb") as f:
            f.write(data)
    return 1 if bad or kept != len(scenes) else 0


def cmd_cube(path, cube, text_path, out):
    scene = dict(disasm.cubes(path)).get(cube)
    if scene is None:
        sys.exit(f"no cube {cube} in {path}")
    with open(text_path, "rb") as f:
        text = f.read()
    # Windows PowerShell's > writes UTF-16
    text = text.decode("utf-16" if text[:2] == b"\xff\xfe" else "utf-8-sig", "replace")
    lines = {}
    try:
        new = assemble(text, text_path, cube, scene, lines)
    except (AsmError, disasm.DecodeError) as e:
        sys.exit(str(e))
    for w in scene_lint.added(scene, new, scene_lint.GameData(path)):
        where = lines.get((w.obj, w.kind, w.at), f"cube {cube} object {w.obj}")
        print(f"{where}: warning: {w.name}: {w.text}", file=sys.stderr)
    with open(path, "rb") as f:
        data = f.read()
    data = put_scene(data, cube, new)
    with open(out, "wb") as f:
        f.write(data)
    changed, was = [], {o: old for o, *old in disasm.scene_objects(scene)}
    for o, record, _, *code in disasm.scene_objects(new):
        if o not in was:
            changed.append(f"object {o} is new")
            continue
        old_record, _, *old = was[o]
        changed += [f"object {o} record"] if record != old_record else []
        changed += [f"object {o} {disasm.KINDS[k]} {len(a)} -> {len(b)}"
                    for k, (a, b) in enumerate(zip(old, code)) if a != b]
    print(f"cube {cube}: {len(scene)} -> {len(new)} bytes; {', '.join(changed) or 'nothing changed'}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("hqr", help="path to SCENE.HQR; read, never written unless -o names it")
    ap.add_argument("text", nargs="?", help="the text to assemble")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--cube", type=int, help="the scene the text is for")
    g.add_argument("--check", action="store_true", help="put every scene through text and back")
    ap.add_argument("-o", "--out", help="the SCENE.HQR to write")
    # Intermixed: the text's name may follow --cube, which a plain parse refuses for an
    # optional positional on Python 3.12 and older.
    a = ap.parse_intermixed_args()
    if a.check:
        return cmd_check(a.hqr, a.out)
    if not a.text or not a.out:
        ap.error("--cube needs the text to assemble and -o")
    return cmd_cube(a.hqr, a.cube, a.text, a.out)


if __name__ == "__main__":
    sys.exit(main())
