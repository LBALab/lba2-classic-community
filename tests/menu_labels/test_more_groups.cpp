/* Host test: More options' group texts and its groups name each other.
 *
 * A group's name and help are text ids (MENU_LABEL_MORE_GROUP_<G>, MENU_HELP_MORE_GROUP_<G>)
 * in SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP's kGroups. The compiler already refuses a group
 * whose id has no row, and test_menu_labels a row missing a language. What neither sees is
 * the other way round: a group taken away leaves its texts in the TSV files, translated and
 * shipped for nothing. So this reads the three files and fails when:
 *
 *   1. a MORE_GROUP text names no group (in MENU_LABELS.TSV or MENU_HELP.TSV);
 *   2. a group has a name and no help, or a help and no name, of the same <G>.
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

static void EachMissing(const std::set<std::string> &have, const std::set<std::string> &want, const char *what) {
    for (std::set<std::string>::const_iterator i = have.begin(); i != have.end(); ++i)
        if (!want.count(*i)) {
            std::printf("FAIL %s%s\n", what, i->c_str());
            failures++;
        }
}

int main() {
    std::string labels, help, groups;
    if (!ReadFile("SOURCES/MENU_LABELS.TSV", &labels) || !ReadFile("SOURCES/MENU_HELP.TSV", &help) ||
        !ReadFile("SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP", &groups))
        return 1;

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

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("ok: %d More options groups, each with its name and help, and no text left over\n",
                (int)names.size());
    return 0;
}
