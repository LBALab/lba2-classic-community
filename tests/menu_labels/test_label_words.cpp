/* Host test: no menu label uses a reserved word against its rule (docs/GLOSSARY.md, "Reserved
 * words"; docs/plan/MENU_PLAN.md M2).
 *
 * It reads the English column of SOURCES/MENU_LABELS.TSV, a "word|" prefix dropped as the menu
 * drops it, and links nothing. Words are matched whole and in any case. A label fails when:
 *
 *   1. it says "mode": a preset, a ring or a menu is never a mode;
 *   2. it says "profile": a profile is the --profile folder, never a preset or a backup;
 *   3. it says "classic" beside "menu", "release", "edition", "version" or "2022": Classic is the
 *      player's word for the original's behaviour, never the 2022 release or a menu;
 *   4. it says "options" beside a word that acts on values: Options is a place;
 *   5. it calls a place settings: "Settings" alone, or a place of the table's (a label with
 *      "options" and no word that acts on values) with "settings" for "options" ("More settings").
 *      Settings are the values chosen there; "New settings" over a list of them is fine.
 *
 * A label that may use a word anyway (a Profile row, when profiles have one) goes in kAllowed by
 * id, with the reason.
 *
 * The glossary is read too, both ways: a bold word in its Reserved words section that this test
 * has no rule for fails, and so does a word with a rule that the section no longer has.
 */

#include <cctype>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

static int failures = 0;

static bool ReadFile(const char *rel, std::string *out) {
    std::string path = std::string(TEST_DATA_ROOT) + rel;
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) {
        std::printf("FAIL cannot open %s\n", path.c_str());
        failures++;
        return false;
    }
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0)
        out->append(buf, n);
    std::fclose(f);
    return true;
}

// The words the rules know, as the glossary writes them in bold.
static const char *const kRuled[] = {"Classic", "Mode", "Profile", "Options", "Settings"};

// Words that act on values: a row with one of them does something to the settings.
static const char *const kActs[] = {"reset", "restore", "undo", "save", "load", "keep", "confirm",
                                    "apply", "change", "default", "backup", "copy"};

// Labels that use a reserved word on purpose, by id, each with its reason. None yet.
static const char *const kAllowed[] = {NULL};

static std::set<std::string> Words(const std::string &s) {
    std::set<std::string> out;
    std::string w;
    for (size_t i = 0; i <= s.size(); i++) {
        const unsigned char c = i < s.size() ? (unsigned char)s[i] : ' ';
        if (std::isalnum(c)) {
            w += (char)std::tolower(c);
        } else if (!w.empty()) {
            out.insert(w);
            w.clear();
        }
    }
    return out;
}

static bool HasAny(const std::set<std::string> &w, const char *const *list, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (w.count(list[i]))
            return true;
    return false;
}

static void Fail(const std::string &id, const std::string &en, const char *why) {
    std::printf("FAIL %s \"%s\": %s (docs/GLOSSARY.md, Reserved words)\n", id.c_str(), en.c_str(), why);
    failures++;
}

static std::string Lower(const std::string &s) {
    std::string out(s);
    for (size_t i = 0; i < out.size(); i++)
        out[i] = (char)std::tolower((unsigned char)out[i]);
    return out;
}

// The places the table names: a label with "options" and no word that acts on values.
static std::set<std::string> s_places;

static void CheckLabel(const std::string &id, const std::string &en) {
    for (size_t i = 0; i < sizeof kAllowed / sizeof kAllowed[0]; i++)
        if (kAllowed[i] && id == kAllowed[i])
            return;
    static const char *const kNotClassic[] = {"menu", "menus", "release", "edition", "version", "2022"};
    const std::set<std::string> w = Words(en);
    const bool acts = HasAny(w, kActs, sizeof kActs / sizeof kActs[0]);
    if (w.count("mode") || w.count("modes"))
        Fail(id, en, "says mode; a preset, a ring or a menu is never a mode");
    if (w.count("profile") || w.count("profiles"))
        Fail(id, en, "says profile; a profile is the --profile folder, never a preset or a backup");
    if (w.count("classic") && HasAny(w, kNotClassic, sizeof kNotClassic / sizeof kNotClassic[0]))
        Fail(id, en, "Classic names the original's behaviour, never the 2022 release or a menu");
    if (w.count("options") && acts)
        Fail(id, en, "Options is a place; a row that acts on values says settings");
    if (w.count("settings")) {
        std::string asPlace = Lower(en);
        const size_t s = asPlace.find("settings");
        asPlace.replace(s, 8, "options");
        if (Lower(en) == "settings" || s_places.count(asPlace))
            Fail(id, en, "a place is Options; settings are the values chosen there");
    }
}

// The bold words of the glossary's Reserved words section.
static std::set<std::string> ReservedInGlossary(const std::string &md) {
    std::set<std::string> out;
    const size_t at = md.find("### Reserved words");
    if (at == std::string::npos)
        return out;
    size_t end = md.find("\n#", at + 1);
    if (end == std::string::npos)
        end = md.size();
    for (size_t b = md.find("**", at); b != std::string::npos && b < end; b = md.find("**", b)) {
        const size_t e = md.find("**", b + 2);
        if (e == std::string::npos || e >= end)
            break;
        out.insert(md.substr(b + 2, e - b - 2));
        b = e + 2;
    }
    return out;
}

int main() {
    std::string tsv, md;
    if (!ReadFile("SOURCES/MENU_LABELS.TSV", &tsv) || !ReadFile("docs/GLOSSARY.md", &md))
        return 1;

    // The labels' ids and English, a "word|" prefix dropped as the menu drops it.
    std::vector<std::pair<std::string, std::string>> rows;
    size_t at = 0;
    while (at < tsv.size()) {
        size_t end = tsv.find('\n', at);
        if (end == std::string::npos)
            end = tsv.size();
        const std::string line = tsv.substr(at, end - at);
        at = end + 1;
        if (line.compare(0, 11, "MENU_LABEL_") != 0)
            continue;
        const size_t t1 = line.find('\t');
        if (t1 == std::string::npos)
            continue;
        const size_t t2 = line.find('\t', t1 + 1);
        std::string en = line.substr(t1 + 1, t2 == std::string::npos ? std::string::npos : t2 - t1 - 1);
        const size_t word = en.find_first_of("| ");
        if (word != std::string::npos && word > 0 && en[word] == '|') // "camera|Classic"
            en = en.substr(word + 1);
        rows.push_back(std::make_pair(line.substr(0, t1), en));
    }
    for (size_t i = 0; i < rows.size(); i++) {
        const std::set<std::string> w = Words(rows[i].second);
        if (w.count("options") && !HasAny(w, kActs, sizeof kActs / sizeof kActs[0]))
            s_places.insert(Lower(rows[i].second));
    }
    for (size_t i = 0; i < rows.size(); i++)
        CheckLabel(rows[i].first, rows[i].second);
    const int labels = (int)rows.size();
    if (labels == 0) {
        std::printf("FAIL no MENU_LABEL_ row read from MENU_LABELS.TSV\n");
        failures++;
    }

    const std::set<std::string> glossary = ReservedInGlossary(md);
    if (glossary.empty()) {
        std::printf("FAIL docs/GLOSSARY.md has no bold word under \"### Reserved words\"\n");
        failures++;
    }
    std::set<std::string> ruled(kRuled, kRuled + sizeof kRuled / sizeof kRuled[0]);
    for (std::set<std::string>::const_iterator i = glossary.begin(); i != glossary.end(); ++i)
        if (!ruled.count(*i)) {
            std::printf("FAIL the glossary reserves \"%s\" and this test has no rule for it\n", i->c_str());
            failures++;
        }
    for (std::set<std::string>::const_iterator i = ruled.begin(); i != ruled.end(); ++i)
        if (!glossary.empty() && !glossary.count(*i)) {
            std::printf("FAIL this test has a rule for \"%s\", which the glossary no longer reserves\n", i->c_str());
            failures++;
        }

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("ok: %d labels, none using a reserved word against its rule (%d words)\n", labels,
                (int)glossary.size());
    return 0;
}
