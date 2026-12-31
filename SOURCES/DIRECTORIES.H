#pragma once

#include <SYSTEM/ADELINE_TYPES.H>

/// The marker that makes a tree self-contained. An empty file beside the binary
/// is the whole switch. It may carry one key, `profile:`, naming the profile
/// that tree uses by default; anything else in it is reserved and unread.
#define ADELINE_PORTABLE_MARKER "portable.txt"
/// The folder it names, which then holds one directory per build, keyed the same
/// way the per-user path is: `User/LBA2/` mirrors `Twinsen/LBA2/`. A tree holding
/// more than one build gives each its own without a second naming scheme, which
/// is what a second game hosted on this engine would otherwise need.
#define ADELINE_PORTABLE_DIR "User"

/// Org and app passed to SDL_GetPrefPath, so every user-writable path (saves,
/// lba2.cfg, adeline.log, last_game_dir.txt) agrees on one folder. The app half
/// is also the per-build directory under a portable tree's `User/`.
///
/// The demo SKU takes its own. Its marker, RESS.HQR, is present in retail
/// installs too, so a demo binary handed a retail path validates it; sharing
/// last_game_dir.txt would hand it exactly that path the moment a retail build
/// ran first. Separate folders keep the two SKUs from pointing each other at
/// data neither can use, and keep demo saves out of a retail profile.
#define ADELINE_PREF_ORG "Twinsen"
#ifdef DEMO
#define ADELINE_PREF_APP "LBA2-Demo"
#else
#define ADELINE_PREF_APP "LBA2"
#endif

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// --- Initialization ----------------------------------------------------------
void InitDirectories(const char *userDir, const char *resDir,
                     const char *cfgDir, const char *CDPrefix, S32 distVersion);
void EndDirectories();

/// Point the user directory somewhere other than the per-user default, for the
/// whole run: saves, lba2.cfg, adeline.log and the remembered game-data path
/// all follow it. Precedence is this override, then LBA2_USER_DIR, then the
/// per-user path SDL picks.
///
/// Call before the first GetDefaultUserDir: the resolved root is cached on that
/// first call, and a later override would leave the two halves of a run writing
/// to different folders.
///
/// The directory is created if it does not exist, parents included, so naming a
/// fresh one is enough to get an empty profile. A path that cannot be created
/// is left in place rather than silently swapped for the default; the boot then
/// stops in InitDirectories naming the path that failed.
void Directories_SetUserDirOverride(const char *path);

/// Select a named profile: saves, config, log and the remembered game-data path
/// move into `profiles/<name>/` under the user directory, so several installs
/// can be kept apart without naming a folder for each.
///
/// Composes with the override above, which says where the root is while this
/// says which profile inside it. The default profile is the root itself, so a
/// run that names none writes where it always did.
///
/// Set from --profile, or from LBA2_PROFILE when no flag names one.
///
/// Same timing rule as the override: call before the first GetDefaultUserDir.
void Directories_SetProfileOverride(const char *name);

/// The profile in force, or an empty string for the default one.
const char *Directories_GetProfile(void);

/// Which of the three resolved the user directory: "--user-dir",
/// "LBA2_USER_DIR" or "default". For the boot banner, so a pasted log says how
/// the run chose where to write, not just where it wrote.
const char *Directories_GetUserDirSource(void);

/// True when \p name can be a profile directory: not empty, no path separator
/// in either spelling, no parent-directory hop, not a bare dot, no colon, and
/// no trailing dot or space. A profile lives inside the user directory and has
/// to stay there, and has to name the same folder on every platform: a colon is
/// a drive on Windows, and a trailing dot or space is dropped there, which would
/// silently make two names one profile.
bool Directories_IsValidProfileName(const char *name);

/// The precedence rule behind GetDefaultUserDir, without the caching or the
/// directory creation, so it can be exercised directly: \p overridePath (the
/// command line) beats \p envPath (LBA2_USER_DIR), and an empty string counts
/// as absent.
///
/// Returns false when neither names anything, leaving \p outDir untouched;
/// that is the caller's signal to use the per-user path SDL picks. Otherwise
/// writes the winner with a trailing separator, or verbatim when there is no
/// room left for one.
bool Directories_ResolveUserDir(char *outDir, U16 outMax,
                                const char *overridePath, const char *envPath);

/// The user directory a portable tree writes to, given the folder the binary
/// sits in: `<baseDir>/User/<build>/`, where `<build>` is ADELINE_PREF_APP, so
/// `User/LBA2/` mirrors `Twinsen/LBA2/` and a tree holding more than one build
/// gives each its own.
///
/// Returns false when \p baseDir names nothing, when no marker sits beside the
/// binary, or when the composed path will not fit, leaving \p outDir untouched.
/// A directory called portable.txt is not a marker.
///
/// The marker is looked for beside the binary rather than in the working
/// directory: a shortcut, a file manager and a launcher each set a different
/// working directory, and the one thing this file has to be is stable. Its name
/// is matched whatever the case, because a player types it on a filesystem that
/// ignores case and then carries the tree to one that does not.
bool Directories_PortableUserDir(char *outDir, U16 outMax, const char *baseDir);

/// The profile a portable tree names for itself, from a `profile:` line in the
/// marker. The one key the file carries: a bundle that is somebody's GOG setup
/// can say so, which is the only thing about a tree that no flag can express.
///
/// False when no marker chose this run's root, or the marker names no profile.
/// Only meaningful after GetDefaultUserDir has resolved the root.
bool Directories_PortableProfile(char *outName, U16 outMax);

/// The first of \p candidates the run can actually write into, normalised to a
/// trailing separator. Missing directories are created on the way, so a
/// candidate that does not exist yet still wins if it can be made.
///
/// Writability is settled by writing a file, not by asking whether a permission
/// is held. On Android 11+ the same path can be readable, listable and
/// unwritable at once, and the permission behind it can be revoked between two
/// launches; the only answer that is true at the moment it is needed is a
/// probe. Off Android the loop simply falls through paths that do not exist.
///
/// Returns the index of the winner, or -1 when none of them can be written to,
/// leaving \p outDir untouched. The index is what tells a caller which of the
/// candidates are *less* preferred than the one in force, which is exactly the
/// set Directories_ReconcileUserDir needs.
S32 Directories_SelectWritableRoot(const char *const *candidates, S32 count,
                                   char *outDir, U16 outMax);

/// True when \p dir holds a user directory somebody has used: lba2.cfg, save/
/// or profiles/.
///
/// Deliberately not "the directory is not empty". One of the roots below is the
/// app-specific external folder, and docs/ANDROID.md has long told players they
/// may drop their retail HQR set there, so "not empty" would classify a game
/// data folder as a user directory and copy gigabytes out of it.
bool Directories_HasUserData(const char *dir);

/// Copy a user directory up from the first of \p lower that holds one, when
/// \p chosen holds none. Most preferred first, as for the selection above.
///
/// This is what keeps a save reachable when the root the run may write to
/// changes underneath it: the internal folder every Android build wrote to
/// before, or the app-specific folder a run fell back to while All Files Access
/// was withheld and the player has since granted. Nothing is ever deleted, and
/// nothing is overwritten -- a \p chosen that already holds a save is left
/// exactly as it is, which is also what makes a second launch a no-op.
///
/// When \p chosen already holds one, nothing is copied, and the first of
/// \p lower that also holds one is recorded for Directories_GetRivalUserDir.
/// Two folders both holding somebody's saves is a fork, and choosing a winner
/// between two real save sets is not a decision to make silently.
///
/// Returns true when something was copied.
bool Directories_ReconcileUserDir(const char *chosen, const char *const *lower,
                                  S32 count);

/// The preferred root this run could not write to, or an empty string.
///
/// On Android that is All Files Access being withheld, and it decides whether
/// the player's saves are somewhere they can copy off the device. Recorded
/// rather than logged where it happens: the user directory has to be resolved
/// before the log can be opened, because the log lives inside it, so anything
/// said during the resolution is said to nobody. The boot banner reads this
/// back once there is somewhere for it to go.
const char *Directories_GetUnwritableRoot(void);

/// The folder a user directory was copied up from this launch, or an empty
/// string. Same reason as above for it being a record rather than a log line.
const char *Directories_GetMigratedFrom(void);

/// True when that copy left files behind, so the banner can say so rather than
/// reporting a move that did not entirely happen. The folder is also left
/// unmarked in that case, which is what keeps a later boot naming it.
bool Directories_MigrationWasPartial(void);

/// A second folder holding saves this run is not using, or an empty string.
///
/// It means a player has two save sets. On Android that is what a reinstall
/// leaves behind: the permission is dropped with the old install, so the next
/// launch falls back and starts a fresh folder, and anything played before the
/// permission is granted again lands there and then stops being visible.
///
/// Reported rather than merged. Both folders are somebody's real progress, and
/// there is no way to tell from here which one they want.
const char *Directories_GetRivalUserDir(void);

// --- Interface ---------------------------------------------------------------
void GetCurrentRunningDir(char *outDir); ///< Path where application was run
void GetDefaultUserDir(char *outDir);    ///< Path for user writable data
void GetDefaultResDir(char *outDir);     ///< Path for game resources

/// True if \p path is a directory containing lba2.hqr (case-discovered).
/// Cheap: a handful of stats. Safe to call for every speculative candidate.
bool IsValidResourceDir(const char *path);

/// As IsValidResourceDir, but also accepts a directory whose game data exists
/// only inside a disc image sitting in it (a retail CD rip is one .bin/.cue).
/// Costs a walk of the directory, opening each file to identify it, so use it
/// only for a path somebody named: an explicit override, or the folder already
/// chosen. Calling it across the speculative candidate sweep is what turns
/// discovery from a few stats into minutes of I/O.
bool IsValidResourceDirOrImage(const char *path);

/// True if \p path lives under the resolved resource (game-data) directory.
/// Lets cleanup spare installed assets and only remove transient copies.
bool Directories_IsUnderResDir(const char *path);

/// The filename that marks a valid resource directory ("lba2.hqr"). Used to
/// locate the asset-root subtree inside a mounted disc image.
const char *Directories_GetResMarker(void);

/// Looks for \p marker instead, for a game whose folder is known by another
/// file (GAMEPROFILE.H). Before discovery, which goes by it; the string is kept,
/// not copied.
void Directories_SetResMarker(const char *marker);

void GetDefaultCfgPath(char *outPath, U16 pathMaxSize, const char *cfgFilename);

void GetCfgPath(char *outPath, U16 pathMaxSize, const char *cfgFilename);
void GetSavePath(char *outPath, U16 pathMaxSize, const char *saveFilename);

/// Copy any saves the install ships into this profile's save folder, once,
/// the first time the profile is used. A retail install ships none and this
/// does nothing; the 1997 demo ships the three its fixed slots load.
/// Call before anything creates the save folder.
void Directories_SeedSavesFromGameData(void);
/// The recordings folder, beside the saves. A `--record`/`--replay` argument with
/// no directory in it is a name in here. Spelt out rather than shortened: an abbreviated
/// form of this sits one letter from GetResPath below, with the same signature, and the
/// two name a folder the player writes to and the folder the game was installed into.
void GetRecordingsPath(char *outPath, U16 pathMaxSize, const char *recFilename);
void GetShootPath(char *outPath, U16 pathMaxSize, const char *shootFilename);
void GetBugPath(char *outPath, U16 pathMaxSize, const char *bugFilename);
void GetJinglePath(char *outPath, U16 pathMaxSize, const char *jingleFilename);
void GetVoicePath(char *outPath, U16 pathMaxSize, const char *voiceFilename,
                  bool fromCD = false);
void GetMoviePath(char *outPath, U16 pathMaxSize, const char *movieFilename);
void GetResPath(char *outPath, U16 pathMaxSize, const char *resFilename);
void GetLogPath(char *outPath, U16 pathMaxSize, const char *logFilename);
/// Like GetLogPath but takes the user dir explicitly, so it works before
/// InitDirectories (the boot log starts before game-data discovery resolves).
void GetLogPathInDir(char *outPath, U16 pathMaxSize, const char *userDir,
                     const char *logFilename);

/// Make \p path a directory, creating any missing parent, and report whether one
/// is there when this returns. False for a path that exists and is not a
/// directory, so a caller can tell a name it cannot have from one it now owns.
///
/// Lives here rather than with its callers so a host test can reach it: the
/// walk this replaced was wrong on Windows for two years without a test that
/// could fail, because the only thing linking it was the engine.
U8 AddDirIfNot(const char *path);

// =============================================================================
#ifdef __cplusplus
}
#endif
