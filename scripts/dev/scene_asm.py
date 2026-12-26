#!/usr/bin/env python3
"""Assemble Life and Track scripts from scene_disasm.py's text and put them back in SCENE.HQR.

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

Where an operand is a number, one of the engine's names for it does as well, as the listing
has them, and so does a name of the text's own, which a line `NAME = number` above it makes.

Everything in the scene that hangs on the scripts follows them: jumps, the offsets
scripts hand to each other, the lengths, the table of script bytes a save keeps, the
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


class AsmError(Exception):
    """One line for each thing wrong with the text."""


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
            known = {**self.names, **disasm.NUM_BY_NAME.get(what, {})}
            if not re.fullmatch(r"-?\d+", text) and text not in known:
                raise AsmError(f"{name}: there is no {field} {text}")
            bits, value = 8 * disasm.SIZE[t], known[text] if text in known else int(text)
            low = -(1 << bits - 1) if t in "bh" else 0
            if not low <= value < low + (1 << bits):
                raise AsmError(f"{name}: {field} is {low} to {low + (1 << bits) - 1}, not {value}")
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
                number(field, "B", str(disasm.DEFS.get("MOVE_" + move, move)), "move")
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


def read_text(text, source, errors):
    """The scripts in a listing as {(object, 0 Track or 1 Life): Script}."""
    scripts, names, obj, script = {}, {}, None, None
    for n, line in enumerate(text.splitlines(), 1):
        where = f"{source}:{n}"
        line = re.match(r'(?:[^;"]|"[^"]*")*"?', line)[0].strip()
        if not line:
            continue
        try:
            if m := re.fullmatch(r"([A-Za-z_]\w*)\s*=\s*(-?\d+)", line):
                if m[1] in names or any(m[1] in known for known in disasm.NUM_BY_NAME.values()):
                    raise AsmError(f"{m[1]} is a name for something already")
                names[m[1]] = int(m[2])
            elif m := re.fullmatch(r"== object (\d+)\b.*", line):
                obj, script = int(m[1]), None
            elif m := re.fullmatch(r"-- (track|life)", line):
                if obj is None:
                    raise AsmError(f"`{line}` needs a line `== object N` above it")
                kind = disasm.KINDS.index(m[1])
                script = Script(obj, kind, where, names)
                if (obj, kind) in scripts:
                    raise AsmError(f"{script} is in the text twice")
                scripts[obj, kind] = script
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
    return scripts


def assemble(text, source, cube, scene, lines=None):
    """The scene with the scripts the text has. AsmError if anything is wrong with them.
    lines, if given, gets the line of each instruction: (object, kind, offset) -> line."""
    errors = []
    scripts = read_text(text, source, errors)
    there = [(obj, kind) for obj, _, _, _ in disasm.scripts_of(scene) for kind in (0, 1)]
    for at in [at for at in scripts if at not in there]:
        errors.append(f"{scripts[at].where}: cube {cube} has no object {at[0]}")
    if any(at not in scripts for at in there):
        # What the text leaves out: from the scene, through its own listing, so that it
        # follows the labels of the scripts that did change.
        own, broken = disasm.cube_listing(cube, scene)
        if broken:
            raise AsmError(f"cube {cube}: a script does not decode, see scene_disasm.py --check")
        scripts = {**read_text("\n".join(own), f"cube {cube}'s own listing", errors), **scripts}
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
    new = rebuild(scene, scripts, cube)
    # The disassembler has the last word on what a sound scene is.
    broken = disasm.decode_cube(new)[1]
    if broken:
        raise AsmError("\n".join(f"cube {cube} object {o} {kind}: {e}" for o, kind, _, e in broken))
    return new


def rebuild(scene, scripts, cube):
    """The scene's bytes around new scripts (LoadScene, DISKFUNC.CPP)."""
    out, done, patches = bytearray(), 0, []
    for obj, pos, track, life in disasm.scripts_of(scene):
        out += scene[done:pos]
        for kind in (0, 1):
            code = scripts[obj, kind].code
            out += struct.pack("<H", len(code))
            patches += [(size, len(out) + at) for size, at in scripts[obj, kind].patches]
            out += code
        done = pos + 4 + len(track) + len(life)
    if len(scripts) == 2:  # only the hero: the object count is still to come
        out += scene[done:done + 2]
        done += 2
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
        print(f"{lines[w.obj, w.kind, w.at]}: warning: {w.name}: {w.text}", file=sys.stderr)
    with open(path, "rb") as f:
        data = f.read()
    data = put_scene(data, cube, new)
    with open(out, "wb") as f:
        f.write(data)
    changed = [f"object {o} {disasm.KINDS[k]} {len(a)} -> {len(b)}"
               for (o, _, *old), (_, _, *now) in zip(disasm.scripts_of(scene), disasm.scripts_of(new))
               for k, (a, b) in enumerate(zip(old, now)) if a != b]
    print(f"cube {cube}: {len(scene)} -> {len(new)} bytes; {', '.join(changed) or 'no script changed'}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("hqr", help="path to SCENE.HQR; read, never written unless -o names it")
    ap.add_argument("scripts", nargs="?", help="the text to assemble")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--cube", type=int, help="the scene the text is for")
    g.add_argument("--check", action="store_true", help="put every scene through text and back")
    ap.add_argument("-o", "--out", help="the SCENE.HQR to write")
    # Intermixed: the text's name may follow --cube, which a plain parse refuses for an
    # optional positional on Python 3.12 and older.
    a = ap.parse_intermixed_args()
    if a.check:
        return cmd_check(a.hqr, a.out)
    if not a.scripts or not a.out:
        ap.error("--cube needs the text to assemble and -o")
    return cmd_cube(a.hqr, a.cube, a.scripts, a.out)


if __name__ == "__main__":
    sys.exit(main())
