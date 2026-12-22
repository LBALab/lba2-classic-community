#!/usr/bin/env python3
"""Self-test for check-settings-fields.py.

Each case is a small tree written to a temporary directory: a settings table under
SOURCES/, the menu's kFields and kPageSettings in SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP, the
page tables in SOURCES/OPTIONS/OPTIONS_PAGES.CPP, and VERSION. Each
rule the checker holds has a case that breaks it, and a clean tree passes, so a rule that
stops firing, or a parser that drifts to reading nothing, fails here.

  scripts/ci/check-settings-fields-selftest.py
"""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CHECKER = os.path.join(ROOT, "scripts", "ci", "check-settings-fields.py")


def row(key, value, record="SETTING_RECORDED", before="SETTING_BEFORE(0)", cvar=None):
    cvar = f'"{cvar}"' if cvar else "NULL"
    key = f'"{key}"' if key else "NULL"
    return (f"    {{{key}, NULL, {cvar}, &{value}, SETTING_CLAMP, 0, 0, 1, NULL, NULL, NULL, NULL,\n"
            f'     "help", {record}, {before}}},\n')


def table(*rows):
    return "static const T_SETTING Rows[] = {\n" + "".join(rows) + "};\n"


def entry(key, ring="RING_EXPERIMENTAL", role="ROLE_SWITCH", feature=None, plays="false",
          category="CAT_CONTROLS", since="0.14.0"):
    feature = f'"{feature}"' if feature else "NULL"
    return f'    {{"{key}", {ring}, {role}, {feature}, {plays}, {category}, "{since}"}},\n'


# The hub pages' rows that are settings-table rows, named by console name as kPageSettings
# names them (both in OPTIONS_SETTINGS.CPP), and the page tables (OPTIONS_PAGES.CPP).
PAGE_SETTINGS = ('static PageSetting kPageSettings[] = {\n'
                 '    {S_FEAT, "feat", {"feat", NO_TEXT, K_TOGGLE, 1, {NO_TEXT}, 0, 0, false, NO_TEXT, NO_TEXT}},\n'
                 '    {S_ALIAS, "feat_alias", {"alias", NO_TEXT, K_TOGGLE, 1, {NO_TEXT}, 0, 0, false, NO_TEXT, NO_TEXT}},\n'
                 '};\n')


def pages(controls="    SETTING_ROW(S_FEAT),\n", advanced=""):
    def t(name, body):
        return f"static const Row {name}[] = {{\n    PAGE_HEAD(x),\n{body}}};\n"
    return (t("kLangRows", "") + t("kDisplayRows", "") + t("kSoundRows", "")
            + t("kControlsRows", controls) + t("kAdvancedRows", advanced))


PAGES = pages()


def fields(*entries):
    return ("// kFields, as the menu keeps it.\nstatic const Field kFields[] = {\n"
            + "".join(entries) + "};\n" + PAGE_SETTINGS)


SWITCH = row("Feature", "Feature", cvar="feat")
TUNE = row("Tune", "Tune", before="SETTING_BEFORE_NONE", cvar="feat_tune")
OWN = row("Volume", "Volume", record="SETTING_NOT_RECORDED", before="SETTING_BEFORE_NONE", cvar="vol")
UNNAMED = row("Volume", "Volume", record="SETTING_NOT_RECORDED", before="SETTING_BEFORE_NONE")
ALIAS = row(None, "Feature", cvar="feat_alias")

E_SWITCH = entry("Feature")
E_TUNE = entry("Tune", role="ROLE_TUNING", feature="Feature")
E_OWN = entry("Volume", ring="RING_NONE", role="ROLE_SETTING", category="CAT_SOUND", since="1997")

CLEAN_TABLE = table(SWITCH, TUNE, OWN)
CLEAN_FIELDS = fields(E_SWITCH, E_TUNE, E_OWN)

# (name, table source, fields source, VERSION, expect pass, substring expected in output)
CASES = [
    ("clean", CLEAN_TABLE, CLEAN_FIELDS, "0.14.0-dev", True, "clean (3 entries"),
    ("a row with no key that aliases a keyed row passes", table(SWITCH, TUNE, OWN, ALIAS), CLEAN_FIELDS,
     "0.14.0", True, "clean (3 entries for 4"),
    ("a row the console cannot set", table(SWITCH, TUNE, UNNAMED), CLEAN_FIELDS, "0.14.0", False,
     "Volume cannot be set from the console"),
    ("a row named through a keyless one passes", table(SWITCH, TUNE, UNNAMED, row(None, "Volume", cvar="vol")),
     CLEAN_FIELDS, "0.14.0", True, "clean (3 entries for 4"),
    ("a row with a command of its own passes", table(SWITCH, TUNE, UNNAMED), CLEAN_FIELDS, "0.14.0", True,
     "clean (3 entries", PAGES, '    Console_RegisterCommandEx("volume", cmd_volume, "help");\n'),
    ("a commented-out command is not one", table(SWITCH, TUNE, UNNAMED), CLEAN_FIELDS, "0.14.0", False,
     "Volume cannot be set from the console", PAGES, '    // Console_RegisterCommand("volume", cmd_volume);\n'),
    ("a row with no entry", CLEAN_TABLE, fields(E_SWITCH, E_OWN), "0.14.0", False, "Tune has no entry"),
    ("a second entry", CLEAN_TABLE, fields(E_SWITCH, E_TUNE, E_OWN, E_SWITCH), "0.14.0", False,
     "Feature has a second entry"),
    ("an entry naming no row", CLEAN_TABLE, fields(E_SWITCH, E_TUNE, E_OWN, entry("Gone")), "0.14.0", False,
     "Gone names no settings row"),
    ("a keyless row aliasing nothing", table(SWITCH, TUNE, OWN, row(None, "Other", cvar="stray")),
     CLEAN_FIELDS, "0.14.0", False, "stray has no lba2.cfg key"),
    ("a part further in than its feature", CLEAN_TABLE,
     fields(E_SWITCH, entry("Tune", ring="RING_NONE", role="ROLE_TUNING", feature="Feature"), E_OWN),
     "0.14.0", False, "further in than its feature"),
    ("a tuning value of no feature", CLEAN_TABLE, fields(E_SWITCH, entry("Tune", role="ROLE_TUNING"), E_OWN),
     "0.14.0", False, "tuning value of no feature"),
    ("a feature with no entry", CLEAN_TABLE,
     fields(E_SWITCH, entry("Tune", role="ROLE_TUNING", feature="Nobody"), E_OWN), "0.14.0", False,
     "belongs to `Nobody`"),
    ("a switch with no value from before", table(row("Feature", "Feature", before="SETTING_BEFORE_NONE"), TUNE, OWN),
     CLEAN_FIELDS, "0.14.0", False, "a switch says the value"),
    ("a player's setting of no feature in Shell", CLEAN_TABLE,
     fields(E_SWITCH, E_TUNE, entry("Volume", ring="RING_SHELL", role="ROLE_SETTING", since="1997")),
     "0.14.0", False, "in Shell but is a player's own setting"),
    ("a player's setting of a Shell feature passes", CLEAN_TABLE,
     fields(entry("Feature", ring="RING_SHELL"), E_TUNE,
            entry("Volume", ring="RING_SHELL", role="ROLE_SETTING", feature="Feature")),
     "0.14.0", True, "clean (3 entries"),
    ("a player's setting further in than its feature", CLEAN_TABLE,
     fields(E_SWITCH, E_TUNE, entry("Volume", ring="RING_SHELL", role="ROLE_SETTING", feature="Feature")),
     "0.14.0", False, "further in than its feature"),
    ("Shell over a Shell feature passes", CLEAN_TABLE,
     fields(entry("Feature", ring="RING_SHELL"), entry("Tune", ring="RING_SHELL", role="ROLE_TUNING",
                                                       feature="Feature"), E_OWN), "0.14.0", True, "clean (3 entries"),
    ("changes play but not recorded", CLEAN_TABLE,
     fields(E_SWITCH, E_TUNE, entry("Volume", ring="RING_NONE", role="ROLE_SETTING", plays="true",
                                    since="1997")), "0.14.0", False, "changes play"),
    ("since after VERSION", CLEAN_TABLE, fields(entry("Feature", since="0.15.0"), E_TUNE, E_OWN), "0.14.0-dev",
     False, "later than VERSION"),
    ("since not a release", CLEAN_TABLE, fields(entry("Feature", since="soon"), E_TUNE, E_OWN), "0.14.0",
     False, "neither \"1997\""),
    ("a ring this check does not know", CLEAN_TABLE, fields(entry("Feature", ring="RING_MODERN"), E_TUNE, E_OWN),
     "0.14.0", False, "ring `RING_MODERN`"),
    ("an entry short of a field", CLEAN_TABLE,
     fields(E_SWITCH, E_TUNE, E_OWN, '    {"Feature", RING_NONE, ROLE_SWITCH},\n'), "0.14.0", False,
     "an entry with 3 fields"),
    # A commented-out entry is not one; the table still reads to its end.
    ("a commented-out entry", CLEAN_TABLE,
     fields(E_SWITCH, '    // {"Gone", RING_NONE},\n    /* {"Gone2"}, } */\n', E_TUNE, E_OWN), "0.14.0", True,
     "clean (3 entries"),
    ("no kFields table", CLEAN_TABLE, "static const int kOther[] = {1};\n" + PAGE_SETTINGS, "0.14.0", False,
     "no `Field kFields[] = {` found"),
    ("a page row in another category", CLEAN_TABLE, CLEAN_FIELDS, "0.14.0", False,
     "its row is on SOURCES/OPTIONS/OPTIONS_PAGES.CPP: kAdvancedRows",
     pages(controls="", advanced="    SETTING_ROW_WHEN(S_FEAT, Options_Has),\n")),
    ("a page row through a keyless name", table(SWITCH, TUNE, OWN, ALIAS), CLEAN_FIELDS, "0.14.0", False,
     "Feature is in CAT_CONTROLS, but its row is on SOURCES/OPTIONS/OPTIONS_PAGES.CPP: kSoundRows",
     pages().replace("kSoundRows[] = {\n    PAGE_HEAD(x),\n", "kSoundRows[] = {\n    PAGE_HEAD(x),\n    SETTING_ROW(S_ALIAS),\n")),
    ("a page row naming no setting", CLEAN_TABLE, CLEAN_FIELDS, "0.14.0", False,
     "shows feat_alias, which no settings row is named",
     pages(controls="    SETTING_ROW(S_ALIAS),\n")),
    ("a page table gone", CLEAN_TABLE, CLEAN_FIELDS, "0.14.0", False, "no kSoundRows found",
     pages().replace("kSoundRows", "kNoise")),
    ("an empty kFields and no rows", "", fields(), "0.14.0", False, "the parser has drifted"),
]


def run_case(name, table_src, fields_src, version, expect_pass, needle, pages_src=PAGES, commands_src=""):
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(os.path.join(tmp, "SOURCES", "OPTIONS"))
        with open(os.path.join(tmp, "SOURCES", "T.CPP"), "w") as fh:
            fh.write(table_src)
        with open(os.path.join(tmp, "SOURCES", "OPTIONS", "OPTIONS_SETTINGS.CPP"), "w") as fh:
            fh.write(fields_src)
        with open(os.path.join(tmp, "SOURCES", "OPTIONS", "OPTIONS_PAGES.CPP"), "w") as fh:
            fh.write(pages_src)
        os.makedirs(os.path.join(tmp, "SOURCES", "CONSOLE"))
        with open(os.path.join(tmp, "SOURCES", "CONSOLE", "CONSOLE_CMD.CPP"), "w") as fh:
            fh.write(commands_src)
        with open(os.path.join(tmp, "VERSION"), "w") as fh:
            fh.write(version + "\n")
        r = subprocess.run([sys.executable, CHECKER, "--root", tmp], capture_output=True, text=True)
    out = r.stdout + r.stderr
    ok = (r.returncode == 0) == expect_pass and needle in out
    if not ok:
        print(f"FAIL {name}: exit {r.returncode}, expected {'pass' if expect_pass else 'fail'} "
              f"with {needle!r}\n{out}")
    return ok


def main():
    passed = sum(run_case(*c) for c in CASES)
    print(f"check-settings-fields selftest: {passed}/{len(CASES)} passed")
    return 0 if passed == len(CASES) else 1


if __name__ == "__main__":
    sys.exit(main())
