// autoexec.cfg's settings last only for the run (SOURCES/CONFIG_OVERLAY.H), driven
// through the real DefFile writer: the write filter seam, the capture renders around
// each command, the writes dropped during one, and what a later full write puts in
// the file.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <SYSTEM/ADELINE.H>
#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/DEFFILE.H>
#include <SYSTEM/FILES.H>

#include "CONFIG_OVERLAY.H"

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            std::abort();                                                                 \
        }                                                                                 \
    } while (0)

namespace {

const char *kCfg = "test_config_overlay.tmp.cfg";
std::vector<char> g_buffer(16384, 0);

/* The engine's settings, as a full config write serialises them. A key with an
   empty value is one the writer leaves out, as the resolution is when nothing
   chose it. */
std::map<std::string, std::string> g_live;
std::vector<std::string> g_reports;

void WriteFile(const std::string &contents) {
    FILE *f = std::fopen(kCfg, "wb");
    CHECK(f != NULL);
    std::fwrite(contents.data(), 1, contents.size(), f);
    std::fclose(f);
}

std::string ReadFile() {
    FILE *f = std::fopen(kCfg, "rb");
    CHECK(f != NULL);
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::string out((size_t)n, '\0');
    if (n > 0)
        CHECK(std::fread(&out[0], 1, (size_t)n, f) == (size_t)n);
    std::fclose(f);
    return out;
}

bool Holds(const char *line) {
    return ReadFile().find(line) != std::string::npos;
}

/* WriteConfigFile: reload the owned file, write every key. */
void FullWrite() {
    CHECK(DefFileBufferInit((char *)kCfg, &g_buffer[0], (S32)g_buffer.size()) == TRUE);
    for (std::map<std::string, std::string>::const_iterator it = g_live.begin(); it != g_live.end(); ++it) {
        if (!it->second.empty())
            CHECK(DefFileBufferWriteString(it->first.c_str(), it->second.c_str()) == TRUE);
    }
}

void Capture(int which) {
    ConfigOverlay_CaptureBegin(which);
    FullWrite();
    ConfigOverlay_CaptureEnd();
}

void Report(const char *key, const char *kept, const char *now) {
    std::string s = key;
    s += ":";
    s += kept ? kept : "(none)";
    s += "->";
    s += now ? now : "(full)";
    g_reports.push_back(s);
}

/* One command from autoexec.cfg, as the engine's line hook frames it. */
template <typename F>
void AutoexecLine(F command) {
    Capture(0);
    ConfigOverlay_Suppress(1);
    command();
    ConfigOverlay_Suppress(0);
    Capture(1);
    ConfigOverlay_Fold(Report);
}

void SetVsyncOffAndSaveAtOnce() {
    g_live["VSync"] = "0";
    /* `vsync off` saves the key at once, the way WriteConfigValue does. */
    CHECK(DefFileBufferInit((char *)kCfg, &g_buffer[0], (S32)g_buffer.size()) == TRUE);
    CHECK(DefFileBufferWriteValue("VSync", 0) == TRUE);
}

void SetEaseAndResolution() {
    g_live["Ease"] = "450";
    g_live["ResolutionX"] = "800";
}

void SetNothing() {}

} // namespace

int main() {
    const std::string original = "VSync: 1\r\nEase: 300\r\nKeep: me\r\n";
    WriteFile(original);
    g_live["VSync"] = "1";
    g_live["Ease"] = "300";
    g_live["Keep"] = "me";
    g_live["ResolutionX"] = "";

    CHECK(DefFileBufferSetWriteFilter(ConfigOverlay_Filter) == NULL);

    // A capture renders without writing.
    Capture(0);
    CHECK(ReadFile() == original);

    // A command that saves at once is dropped while it runs, and still answers TRUE.
    AutoexecLine(SetVsyncOffAndSaveAtOnce);
    CHECK(ReadFile() == original);
    CHECK(g_reports.size() == 1 && g_reports[0] == "VSync:1->0");

    // A key the file did not hold is held back as absent.
    AutoexecLine(SetEaseAndResolution);
    CHECK(ReadFile() == original);
    CHECK(g_reports.size() == 3);
    CHECK(g_reports[1] == "Ease:300->450");
    CHECK(g_reports[2] == "ResolutionX:(none)->800");

    // A command that changes nothing adds nothing.
    AutoexecLine(SetNothing);
    CHECK(g_reports.size() == 3 && ConfigOverlay_Count() == 3);

    // The run's full write keeps the file's own values and leaves the new key out.
    FullWrite();
    CHECK(Holds("VSync: 1") && Holds("Ease: 300") && Holds("Keep: me"));
    CHECK(!Holds("ResolutionX"));

    // The player moving a setting during the run is theirs, and is written; the
    // others stay held back.
    g_live["Ease"] = "500";
    FullWrite();
    CHECK(Holds("Ease: 500") && Holds("VSync: 1"));

    // A later autoexec line changing a held key again: the file still keeps the
    // first value.
    g_live["Ease"] = "300";
    FullWrite();
    AutoexecLine([] { g_live["VSync"] = "2"; });
    CHECK(g_reports.size() == 3); /* already held: no second report */
    FullWrite();
    CHECK(Holds("VSync: 1"));

    // The player moves a held key during a wait, then a later autoexec line changes
    // it again: the file keeps the player's value, not the one from before autoexec.
    ConfigOverlay_ResetForTests();
    g_reports.clear();
    WriteFile(original);
    g_live["Ease"] = "300";
    AutoexecLine([] { g_live["Ease"] = "450"; });
    g_live["Ease"] = "500"; // the player, in the menu
    FullWrite();
    CHECK(Holds("Ease: 500"));
    AutoexecLine([] { g_live["Ease"] = "600"; });
    FullWrite();
    CHECK(Holds("Ease: 500"));

    // A capture with more keys than it holds says so.
    ConfigOverlay_ResetForTests();
    CHECK(!ConfigOverlay_CaptureOverflowed());
    {
        std::map<std::string, std::string> saved = g_live;
        for (int i = 0; i < CONFIG_OVERLAY_MAX_CAPTURE + 1; i++) {
            char k[16];
            std::snprintf(k, sizeof k, "Many%03d", i);
            g_live[k] = "1";
        }
        Capture(0);
        CHECK(ConfigOverlay_CaptureOverflowed());
        g_live = saved;
        WriteFile(original);
    }

    // Past the limit, a key is reported as not fitting and is saved as it comes.
    ConfigOverlay_ResetForTests();
    g_reports.clear();
    AutoexecLine([] {
        for (int i = 0; i < CONFIG_OVERLAY_MAX_KEYS + 1; i++) {
            char k[16];
            std::snprintf(k, sizeof k, "K%03d", i);
            g_live[k] = "1";
        }
    });
    CHECK(ConfigOverlay_Count() == CONFIG_OVERLAY_MAX_KEYS);
    CHECK(g_reports.size() == (size_t)CONFIG_OVERLAY_MAX_KEYS + 1);
    CHECK(g_reports.back().find("(full)") != std::string::npos);

    // DefFile finds a key whatever its case, so a writer spelling a held key another
    // way is held back too: the file keeps its value.
    ConfigOverlay_ResetForTests();
    g_reports.clear();
    WriteFile(original);
    g_live.clear();
    g_live["VSync"] = "1";
    g_live["Ease"] = "300";
    g_live["Keep"] = "me";
    AutoexecLine([] { g_live["VSync"] = "0"; });
    CHECK(DefFileBufferInit((char *)kCfg, &g_buffer[0], (S32)g_buffer.size()) == TRUE);
    CHECK(DefFileBufferWriteValue("vsync", 0) == TRUE);
    CHECK(Holds("VSync: 1") || Holds("vsync: 1"));
    CHECK(!Holds("VSync: 0") && !Holds("vsync: 0"));

    // Without the filter a write goes through.
    DefFileBufferSetWriteFilter(NULL);
    ConfigOverlay_ResetForTests();
    WriteFile(original);
    CHECK(DefFileBufferInit((char *)kCfg, &g_buffer[0], (S32)g_buffer.size()) == TRUE);
    CHECK(DefFileBufferWriteValue("VSync", 0) == TRUE);
    CHECK(Holds("VSync: 0"));

    std::remove(kCfg);
    std::printf("test_config_overlay: ok\n");
    return 0;
}
