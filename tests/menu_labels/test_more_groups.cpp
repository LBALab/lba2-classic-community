/* Host test: More options' group texts and its groups name each other.
 *
 * A group's name and help are text ids (MENU_LABEL_MORE_GROUP_<G>, MENU_HELP_MORE_GROUP_<G>)
 * in SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP's kGroups. The compiler already refuses a group
 * whose id has no row, and test_menu_labels a row missing a language. What neither sees is
 * the other way round: a group taken away leaves its texts in the TSV files, translated and
 * shipped for nothing. So this reads the three files and fails when (reading kGroups alone: a
 * page's row may take a group's name as its own label, as Fix retail bugs does):
 *
 *   1. a MORE_GROUP text names no group (in MENU_LABELS.TSV or MENU_HELP.TSV);
 *   2. a group has a name and no help, or a help and no name, of the same <G>;
 *   3. a group's entry names another group's help (two groups swapped use every text).
 */

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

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

static bool IdChar(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// The <G> of every row id in a TSV file that starts with prefix.
static std::set<std::string> TsvIds(const std::string &tsv, const char *prefix) {
    std::set<std::string> ids;
    const size_t plen = std::strlen(prefix);
    size_t at = 0;
    while (at < tsv.size()) {
        size_t end = tsv.find('\n', at);
        if (end == std::string::npos)
            end = tsv.size();
        if (tsv.compare(at, plen, prefix) == 0) {
            size_t tab = tsv.find('\t', at);
            if (tab != std::string::npos && tab < end)
                ids.insert(tsv.substr(at + plen, tab - at - plen));
        }
        at = end + 1;
    }
    return ids;
}

// The <G> of every use of macro(prefix<G>) in the source.
static std::set<std::string> SourceIds(const std::string &src, const char *macro, const char *prefix) {
    std::set<std::string> ids;
    const std::string open = std::string(macro) + "(" + prefix;
    for (size_t at = src.find(open); at != std::string::npos; at = src.find(open, at + 1)) {
        size_t from = at + open.size(), to = from;
        while (to < src.size() && IdChar(src[to]))
            to++;
        ids.insert(src.substr(from, to - from));
    }
    return ids;
}

// Each group's entry names its help by its own <G>: the first HELP(prefix<G>) after each
// LABEL(MENU_LABEL_MORE_GROUP_<G>). Two groups given each other's help use every text, so the
// checks of sets above cannot see it.
static void EachPairMatches(const std::string &src) {
    const std::string name = "LABEL(MENU_LABEL_MORE_GROUP_", help = "HELP(MENU_HELP_MORE_GROUP_";
    for (size_t at = src.find(name); at != std::string::npos; at = src.find(name, at + 1)) {
        size_t from = at + name.size(), to = from;
        while (to < src.size() && IdChar(src[to]))
            to++;
        const std::string g = src.substr(from, to - from);
        const size_t h = src.find(help, to);
        const size_t next = src.find(name, to);
        std::string hg;
        if (h != std::string::npos && (next == std::string::npos || h < next)) {
            size_t hf = h + help.size(), ht = hf;
            while (ht < src.size() && IdChar(src[ht]))
                ht++;
            hg = src.substr(hf, ht - hf);
        }
        if (hg != g) {
            std::printf("FAIL the group named MENU_LABEL_MORE_GROUP_%s has %s%s\n", g.c_str(),
                        hg.empty() ? "no help after it" : "the help MENU_HELP_MORE_GROUP_", hg.c_str());
            failures++;
        }
    }
}

// kGroups' initialiser, from its name to the "};" that closes it; empty when it is not found.
static std::string GroupsTable(const std::string &src) {
    const size_t at = src.find("kGroups[] = {");
    const size_t end = at == std::string::npos ? at : src.find("\n};", at);
    return end == std::string::npos ? std::string() : src.substr(at, end - at);
}

static void EachMissing(const std::set<std::string> &have, const std::set<std::string> &want, const char *what) {
    for (std::set<std::string>::const_iterator i = have.begin(); i != have.end(); ++i)
        if (!want.count(*i)) {
            std::printf("FAIL %s%s\n", what, i->c_str());
            failures++;
        }
}

int main() {
    std::string labels, help, settings;
    if (!ReadFile("SOURCES/MENU_LABELS.TSV", &labels) || !ReadFile("SOURCES/MENU_HELP.TSV", &help) ||
        !ReadFile("SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP", &settings))
        return 1;
    const std::string groups = GroupsTable(settings);
    if (groups.empty()) {
        std::printf("FAIL OPTIONS_SETTINGS.CPP has no kGroups[] = { ... };\n");
        return 1;
    }

    const std::set<std::string> tsvNames = TsvIds(labels, "MENU_LABEL_MORE_GROUP_");
    const std::set<std::string> tsvHelp = TsvIds(help, "MENU_HELP_MORE_GROUP_");
    const std::set<std::string> names = SourceIds(groups, "LABEL", "MENU_LABEL_MORE_GROUP_");
    const std::set<std::string> helps = SourceIds(groups, "HELP", "MENU_HELP_MORE_GROUP_");

    if (names.empty()) {
        std::printf("FAIL no group in OPTIONS_SETTINGS.CPP names a MENU_LABEL_MORE_GROUP_ text\n");
        failures++;
    }
    EachMissing(tsvNames, names, "MENU_LABELS.TSV has a text no group names: MENU_LABEL_MORE_GROUP_");
    EachMissing(tsvHelp, helps, "MENU_HELP.TSV has a text no group names: MENU_HELP_MORE_GROUP_");
    EachMissing(names, helps, "a group has a name and no help: MENU_HELP_MORE_GROUP_");
    EachMissing(helps, names, "a group has a help and no name: MENU_LABEL_MORE_GROUP_");
    EachPairMatches(groups);

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("ok: %d More options groups, each with its name and help, and no text left over\n",
                (int)names.size());
    return 0;
}
