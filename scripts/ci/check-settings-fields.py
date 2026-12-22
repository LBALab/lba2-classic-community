#!/usr/bin/env python3

"""Check the menu's table of every setting's fields against the settings tables.

The menu keeps what a settings row does not say in a table of its own, kFields in
SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP (the menu plan's S2): the ring; the role, which
says what the presets do with it (a player's setting, a switch or a tuning value); the
feature it belongs to; whether it changes the game's rules; the hub page it belongs on;
and the release it came in. One entry per lba2.cfg key. A setting added without an entry
would reach no page and no preset, and nothing would say so, so this check holds the
table to the settings tables (SOURCES/SETTINGS.H):

- every row with a key has one entry, and every entry names a row;
- a row with no key shares its value with a keyed row (cam_follow is FollowCamera);
- every row with a key can be set from the console: it has a console name, shares its
  value with a row that has one, or has a command named as its key is, in lower case
  (vsync, fixedtimestep);
- a row that belongs to a feature is no further in than that feature;
- a switch says its value from before, SETTING_BEFORE(v), and a tuning value names
  its feature;
- a player's own setting is in Shell only with the Shell feature it belongs to;
- a row that changes the game's rules is recorded, or a replay would play it wrong;
- `since` is "1997" or a release no later than VERSION;
- a setting with a row on one of the hub's pages has that page as its category (the
  page tables in SOURCES/OPTIONS/OPTIONS_PAGES.CPP, through kPageSettings).

It reads the C source as check-settings-before.py does, with that script's parser, and
fails when it finds no entry or no row, so a parser that drifts does not report clean.

Usage: python3 scripts/ci/check-settings-fields.py [--root DIR]   (or: make settings-fields-check)
       scripts/ci/check-settings-fields-selftest.py exercises it.
"""

from __future__ import annotations

import importlib.util
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("check_settings_before",
                                               os.path.join(HERE, "check-settings-before.py"))
before = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(before)

FIELDS_FILE = os.path.join("SOURCES", "OPTIONS", "OPTIONS_SETTINGS.CPP")
FIELDS_INIT_RE = re.compile(r"\bField\s+kFields\s*\[\s*\]\s*=\s*\{")
PAGES_FILE = os.path.join("SOURCES", "OPTIONS", "OPTIONS_PAGES.CPP")
# The hub's pages, by the table that lists their rows, and the category each is.
PAGE_TABLES = {"kLangRows": "CAT_LANG", "kDisplayRows": "CAT_DISPLAY", "kSoundRows": "CAT_SOUND",
               "kControlsRows": "CAT_CONTROLS", "kAdvancedRows": "CAT_ADVANCED"}
PAGE_SETTING_RE = re.compile(r'\{\s*(S_\w+)\s*,\s*"(\w+)"')

COMMANDS_FILE = os.path.join("SOURCES", "CONSOLE", "CONSOLE_CMD.CPP")
COMMAND_RE = re.compile(r'\bConsole_RegisterCommand(?:Ex)?\s*\(\s*"(\w+)"')

# T_SETTING's fields (SOURCES/SETTINGS.H).
KEY_FIELD, VALUE_FIELD, RECORD_FIELD = 0, 3, 13

RINGS = {"RING_NONE": 0, "RING_SHELL": 1, "RING_EXPERIMENTAL": 2}
ROLES = ("ROLE_SETTING", "ROLE_SWITCH", "ROLE_TUNING")
CATEGORIES = ("CAT_LANG", "CAT_DISPLAY", "CAT_SOUND", "CAT_CONTROLS", "CAT_ADVANCED")
BOOLS = ("true", "false")
SINCE_RE = re.compile(r"^(1997|(\d+)\.(\d+)\.(\d+))$")
VERSION_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)")


def settings_rows(root: str, errors: list[str]):
    """Every settings row as a dict: key, cvar, value, recorded, before, where."""
    rows = []
    for path in before.source_files(root):
        rel = os.path.relpath(path, root)
        with open(path, encoding="utf-8", errors="replace") as fh:
            text = before.blank_comments(fh.read())
        for m in before.TABLE_INIT_RE.finditer(text):
            read = before.read_rows(text, m.end() - 1)
            if read is None:
                errors.append(f"{rel}: table {m.group(1)}: braces never close; cannot read its rows")
                continue
            for at, fields in read:
                where = f"{rel}:{text.count(chr(10), 0, at) + 1}"
                if len(fields) <= RECORD_FIELD:
                    errors.append(f"{where}: {m.group(1)}: a row with {len(fields)} fields; cannot read it")
                    continue
                rows.append({
                    "key": before.cvar_of(fields[KEY_FIELD]),
                    "cvar": before.cvar_of(fields[before.CVAR_FIELD]),
                    "value": re.sub(r"\s+", "", fields[VALUE_FIELD]),
                    "recorded": fields[RECORD_FIELD] == "SETTING_RECORDED",
                    "before": fields[before.BEFORE_FIELD] if len(fields) > before.BEFORE_FIELD else "",
                    "where": where,
                })
    return rows


def field_entries(root: str, errors: list[str]):
    """kFields' entries as dicts, or [] when the table cannot be read."""
    path = os.path.join(root, FIELDS_FILE)
    try:
        with open(path, encoding="utf-8", errors="replace") as fh:
            text = before.blank_comments(fh.read())
    except OSError as e:
        errors.append(f"{FIELDS_FILE}: cannot read it: {e}")
        return []
    m = FIELDS_INIT_RE.search(text)
    if not m:
        errors.append(f"{FIELDS_FILE}: no `Field kFields[] = {{` found; the parser has drifted, "
                      "or the table moved")
        return []
    read = before.read_rows(text, m.end() - 1)
    if read is None:
        errors.append(f"{FIELDS_FILE}: kFields: braces never close; cannot read its entries")
        return []
    entries = []
    names = ("key", "ring", "role", "feature", "plays", "category", "since")
    for at, fields in read:
        where = f"{FIELDS_FILE}:{text.count(chr(10), 0, at) + 1}"
        if len(fields) != len(names):
            errors.append(f"{where}: an entry with {len(fields)} fields, not {len(names)}")
            continue
        e = dict(zip(names, fields))
        e["where"] = where
        e["key"] = before.cvar_of(e["key"])
        e["feature"] = None if e["feature"] == "NULL" else before.cvar_of(e["feature"]) or e["feature"]
        e["since"] = before.cvar_of(e["since"]) or e["since"]
        if e["key"] is None:
            errors.append(f"{where}: the key is `{fields[0]}`, not a string")
            continue
        entries.append(e)
    return entries


def page_cvars(root: str, errors: list[str]):
    """(cvar, category, where) for each settings-table row the hub's pages show: the page
    tables' S_ ids, named by kPageSettings. A row a page steps its own way (kOwnSettings)
    has no console name to follow and is not here."""
    try:
        with open(os.path.join(root, PAGES_FILE), encoding="utf-8", errors="replace") as fh:
            pages = before.blank_comments(fh.read())
        with open(os.path.join(root, FIELDS_FILE), encoding="utf-8", errors="replace") as fh:
            settings = before.blank_comments(fh.read())
    except OSError as e:
        errors.append(f"cannot read the page tables: {e}")
        return []
    m = re.search(r"\bPageSetting\s+kPageSettings\s*\[\s*\]\s*=\s*\{", settings)
    if not m:
        errors.append(f"{FIELDS_FILE}: no kPageSettings found; the parser has drifted")
        return []
    read = before.read_rows(settings, m.end() - 1) or []
    named = {}
    for _, fields in read:
        if len(fields) >= 2 and fields[0].startswith("S_"):
            named[fields[0]] = before.cvar_of(fields[1])
    out = []
    for table, category in PAGE_TABLES.items():
        t = re.search(r"\b" + table + r"\s*\[\s*\]\s*=\s*\{", pages)
        if not t:
            errors.append(f"{PAGES_FILE}: no {table} found; the parser has drifted, or the page moved")
            continue
        body = pages[t.end():pages.find("};", t.end())]
        for s in re.findall(r"SETTING_ROW(?:_WHEN)?\(\s*(S_\w+)", body):
            if named.get(s):
                out.append((named[s], category, f"{PAGES_FILE}: {table}"))
    if not named or not out:
        errors.append(f"read {len(named)} kPageSettings entr(ies) and {len(out)} page row(s) with a "
                      "console name; the parser has drifted")
    return out


def console_commands(root: str) -> set[str]:
    """The commands CONSOLE_CMD.CPP registers by a literal name."""
    try:
        with open(os.path.join(root, COMMANDS_FILE), encoding="utf-8", errors="replace") as fh:
            return set(COMMAND_RE.findall(before.blank_comments(fh.read())))
    except OSError:
        return set()


def version_of(root: str):
    try:
        with open(os.path.join(root, "VERSION"), encoding="utf-8") as fh:
            m = VERSION_RE.match(fh.read().strip())
    except OSError:
        return None
    return tuple(int(x) for x in m.groups()) if m else None


def main(argv: list[str]) -> int:
    root = os.path.dirname(os.path.dirname(HERE))
    if len(argv) == 2 and argv[0] == "--root":
        root = argv[1]
    elif argv:
        print("usage: check-settings-fields.py [--root DIR]", file=sys.stderr)
        return 2

    errors: list[str] = []
    rows = settings_rows(root, errors)
    entries = field_entries(root, errors)
    version = version_of(root)
    if version is None:
        errors.append("VERSION: cannot read a version from it; `since` is checked against it")

    by_key = {}
    for e in entries:
        if e["key"] in by_key:
            errors.append(f"{e['where']}: {e['key']} has a second entry (the first is at "
                          f"{by_key[e['key']]['where']}); one entry per key")
            continue
        by_key[e["key"]] = e

    keyed = {r["key"]: r for r in rows if r["key"]}
    values = {r["value"] for r in rows if r["key"]}
    for r in rows:
        if r["key"] is None:
            if r["value"] not in values:
                errors.append(f"{r['where']}: {r['cvar'] or 'a row'} has no lba2.cfg key and shares its "
                              "value with no row that has one; give it a key, or make it another name "
                              "for a keyed row")
        elif r["key"] not in by_key:
            errors.append(f"{r['where']}: {r['key']} has no entry in kFields ({FIELDS_FILE}); say its "
                          "ring, role, feature, whether it changes play, its page and the release it "
                          "came in")

    commands = console_commands(root)
    named = {r["value"] for r in rows if r["cvar"]}
    for r in rows:
        if r["key"] and r["value"] not in named and r["key"].lower() not in commands:
            errors.append(f"{r['where']}: {r['key']} cannot be set from the console; give its row a "
                          f"console name, or register a command named {r['key'].lower()}")

    for e in entries:
        key, where = e["key"], e["where"]
        row = keyed.get(key)
        if row is None:
            errors.append(f"{where}: {key} names no settings row")
        bad = [f"{f} `{e[f]}`" for f, ok in (("ring", e["ring"] in RINGS), ("role", e["role"] in ROLES),
                                             ("category", e["category"] in CATEGORIES),
                                             ("plays", e["plays"] in BOOLS)) if not ok]
        if bad:
            errors.append(f"{where}: {key}: " + ", ".join(bad) + " is not one this check knows")
            continue
        m = SINCE_RE.match(e["since"])
        if not m:
            errors.append(f'{where}: {key}: since `{e["since"]}` is neither "1997" nor a release such as "0.14.0"')
        elif m.group(2) and version and tuple(int(x) for x in m.groups()[1:]) > version:
            errors.append(f"{where}: {key}: since {e['since']} is later than VERSION")
        feature = e["feature"]
        if feature is not None:
            f = by_key.get(feature)
            if f is None:
                errors.append(f"{where}: {key} belongs to `{feature}`, which has no entry")
            elif f["ring"] in RINGS and RINGS[e["ring"]] < RINGS[f["ring"]]:
                errors.append(f"{where}: {key} is in {e['ring']}, further in than its feature {feature} "
                              f"({f['ring']}); a part is no further in than its feature")
        if e["role"] == "ROLE_TUNING" and feature is None:
            errors.append(f"{where}: {key} is a tuning value of no feature; name the feature it adjusts")
        if row is not None and e["role"] == "ROLE_SWITCH" and not before.BEFORE_VALUE_RE.match(row["before"]):
            errors.append(f"{row['where']}: {key} is a switch in kFields but gives `{row['before']}`; a "
                          "switch says the value that turns it off, SETTING_BEFORE(v)")
        if e["ring"] == "RING_SHELL" and e["role"] == "ROLE_SETTING" and feature is None:
            errors.append(f"{where}: {key} is in Shell but is a player's own setting of no feature; "
                          "one is in Shell only with the feature it belongs to")
        if row is not None and e["plays"] == "true" and not row["recorded"]:
            errors.append(f"{row['where']}: {key} changes play but is SETTING_NOT_RECORDED; a replay "
                          "would play it at the player's value")

    by_cvar = {r["cvar"]: r for r in rows if r["cvar"]}
    by_value = {r["value"]: r for r in rows if r["key"]}
    for cvar, category, where in page_cvars(root, errors):
        r = by_cvar.get(cvar)
        r = r if r is None or r["key"] else by_value.get(r["value"])
        e = by_key.get(r["key"]) if r else None
        if r is None:
            errors.append(f"{where}: shows {cvar}, which no settings row is named")
        elif e is not None and e["category"] != category:
            errors.append(f"{e['where']}: {e['key']} is in {e['category']}, but its row is on "
                          f"{where}, which is {category}")

    if not rows or not entries:
        errors.append(f"read {len(rows)} settings row(s) and {len(entries)} kFields entr(ies); the "
                      "parser has drifted")

    for e in errors:
        print(e)
    if errors:
        print(f"\nsettings-fields: {len(errors)} problem(s). kFields ({FIELDS_FILE}) holds what the "
              "menu knows of each setting; see its comment.")
        return 1
    rings = {r: sum(1 for e in entries if e["ring"] == r) for r in RINGS}
    print(f"settings-fields: clean ({len(entries)} entries for {len(rows)} settings row(s); "
          f"{rings['RING_NONE']} in no ring, {rings['RING_SHELL']} Shell, "
          f"{rings['RING_EXPERIMENTAL']} Experimental)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
