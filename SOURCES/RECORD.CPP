/* Session recording. Usage and limits in docs/RECORDING.md; the design work and what
 * it measured, in docs/plan/RECORDING_RESEARCH.md.
 *
 * File layout: a text header of key=value lines, a blank line, the savegame the session
 * started from, then a binary record stream, and at the end the savegame it finished
 * at. The header is text so `rec info` can report what a recording was made under and
 * diff it against the live run without a parser.
 *
 * One file, because a stream with two savegames beside it is a recording only while
 * nothing separates them, and nothing keeps a set of files together: copy or move one
 * and a replay silently starts from somewhere else. The snapshots are 4 to 17 KB
 * against a stream of megabytes, so carrying them costs nothing worth that. Their frame
 * is in RECORD_FORMAT.H, and it is shaped so a run that dies mid-write leaves a file
 * that still reads up to the last thing it finished writing.
 *
 * Record stream, one flags byte per record:
 *   bit7  this is a tick record: u32 tick, u64 hash
 *   bit0  key table changed:     u8 n, then n * (u16 index, u8 value)
 *   bit1  Key changed:           s32
 *   bit2  analog block present:  s16 rsx, s16 rsy, u32 padFirst, s32 mdx, s32 mdy, s32 click
 *   bit3  clock delta changed:   u32
 *   bit4  UI sample changed:     u8 directions and console-isolation bit (format 17+)
 * A poll where nothing changed is one byte.
 *
 * Records that stand outside that encoding are told apart by the flags byte being
 * above 0x1F. 0x60 is a sync marker (see below), 0x50 is a keyframe: u32 tick, u16
 * count, then count * s32, 0x52 is the input device: u8, the new value of
 * LastInputWasKeyboard, and 0x54 is what is connected: u8, bit0 a pad, bit1 a mouse
 * (format 18+).
 *
 * What a new record type costs, because its length is not carried outside its payload.
 *
 * A record is [flags][payload] and nothing says how long the payload is. The poll's
 * length is in its own flag bits, a tick record's payload is a fixed 16 bytes or 12, a
 * marker's 12, and a keyframe, a telemetry block and a command each carry their count or
 * length *inside* the payload, where only a reader that already knows the layout can
 * find it.
 * So a reader meeting a type it does not know cannot step past it: it does not know
 * where the record ends. Unrecognised means lost, not skippable, and the only recovery
 * is hunting for the next sync marker up to REC_SYNC_EVERY polls away. That is why the
 * dispatch in replay_poll is a whitelist rather than a default-skip.
 *
 * The consequence is that adding a type means registering it in four places, and missing
 * one fails a different way. The whitelist and the step-over chain in replay_poll are one
 * reader split into recognise-then-skip: they must agree, nothing enforces it, and a type
 * in the whitelist alone falls out of the chain and is decoded as a poll. The other two
 * are in scripts/dev/dump_recording.py, a second implementation with its own copy of the
 * table and no compiler to notice it is stale.
 *
 * A type in the chain alone is the one to watch, because it is not simply broken. The
 * whitelist is tested before replay_take_sync runs and REC_SYNC is on it, so a marker
 * passes and take_sync hands the chain the flags of the record *behind* it -- which never
 * meets the whitelist at all. Such a type therefore works whenever it happens to follow a
 * marker and loses the stream when it does not, at a rate set by REC_SYNC_EVERY. A test
 * that writes one record has a one-in-64 chance of pinning the wrong answer, so a fixture
 * for a new type wants records on both sides of a marker by construction. The two paths
 * through this reader are chosen by byte position, not by content.
 *
 * The keyframe and telemetry probes on the tick path look like a fifth and sixth and are
 * not: each reads one byte, matches its own type, and seeks back on anything else, so an
 * unknown record makes both rewind and the next replay_poll steps over it.
 *
 * The snapshot chunks are the exception, and they are framed the way everything here
 * could have been: [op][u32 len][payload][u32 len][magic], length on the outside, so a
 * reader steps over one without knowing anything about it. Giving every record that
 * frame is a strong break -- every recording that exists is in the old shape -- so it
 * belongs to a version bump made for it rather than to one made for something else.
 *
 * The count is what keeps that record readable across builds, and it is not decoration.
 * A reader that sizes a keyframe by asking the *live* build how many fields it names is
 * reading one number out of the file and another out of itself, so the day the field
 * list grows, every recording written before it reads past the end of its first keyframe
 * and takes the rest of the stream from the wrong place. That surfaces as a consistency
 * failure at an enormous tick with hundreds of thousands of seconds of clock drift: the
 * plausible garbage the version check exists to prevent, arriving with no version change
 * to catch it. Nothing else in the stream may be sized this way either.
 *
 * The keyframe exists because the per-tick hash says *when* a replay stopped matching
 * and nothing about *what*. For a fixture that is enough, since the run can be recorded
 * again and the two dumps diffed; for a session a person played it is not, because
 * there is no second run to diff against. So a recording carries a little named state
 * of its own, and a divergence can name the field that moved.
 */

#include "RECORD.H"

#include "BUILD_INFO.h"
#include "CONTROL.H"
#include "CONSOLE/CONSOLE.H"
#include "DIRECTORIES.H"
#include "DISTRIB.H"
#include "INPUT.H" /* GameKeys */
#include "INPUT_BINDINGS.H"
#include "MENU_INPUT.H"
#include "RECORD_FORMAT.H"

/* Narrow on purpose. This module reads no game state: it asks CONTROL.H for the digest,
   the keyframe and the state description, so it does not pull C_EXTERN.H and with it
   the DEFINES.H aggregation (scripts/ci/check-build-graph.py rule 2). */
#include <SVGA/SCREEN.H>   /* ModeDesiredX / ModeDesiredY for the mode header */
#include <SYSTEM/FILES.H>  /* ExistsFileOrDir, for resolving a bare recording name */
#include <SYSTEM/LIMITS.H> /* ADELINE_MAX_PATH */
#include "LZSS.H"
#include "JOYSTICK.H"
#include "SAVEGAME.H"
#include "MESSAGE.H"

#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/MOUSE.H>
#include <GPU/GPURENDERER.H> /* GpuRenderer_Shutdown, before exit() */
#include <SYSTEM/PLATFORM.H> /* Sys_PlatformName, so this file carries no #ifdef chain */
#include <SYSTEM/RANDOM.H>   /* Rnd_StreamName for the numeric contract in the header */
#include <SYSTEM/STRING.H>   /* ade_strcasestr for the .rec suffix test, ade_strncasecmp for `rec` */
#include <SYSTEM/TIMER.H>

/* Named here rather than taken from C_EXTERN.H, which this file does not include and
   which would bring the DEFINES.H aggregation with it. Defined in
   LIB386/SYSTEM/KEYBOARD.CPP; MOUSE.CPP and TOUCH_INPUT.CPP declare it the same way. */
extern S32 LastInputWasKeyboard;

#include <dirent.h>     /* the recordings folder, for `rec play` with no argument */
#include <3D/X87REAL.H> /* X87_REAL_MANT_DIG, one half of the numeric contract */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h> /* the stamp in an auto-named recording */

extern "C" {

/* ---- live state ---------------------------------------------------------- */

#define REC_MAGIC "LBA2REC"
#define REC_VERSION 18

/* The oldest format this build still reads. Optional poll fields and additional record
   types leave older recordings readable, so an older recording reads the same as
   it always did -- and a recording of a session someone played once is worth more than
   the tidiness of a single supported version. A change that alters what an existing
   record *means* moves this up to REC_VERSION; a change that only adds one does not.

   That is a claim about a new reader meeting an old file, and only that one. It reads
   like forward compatibility and is not: the dispatch in replay_poll is a whitelist, so
   an older build meeting a record type added after it was written does not step over it,
   it loses its place and resyncs. What protects that build is the version refusal below,
   which declines the file outright rather than replaying most of it.

   A change to what the engine *computes* is a third case, and it does not belong here
   either way: the format still means what it meant, and whether an old recording still
   reproduces is a question about the engine, not about the reader. Moving Rnd off libc
   is the worked example. It changed every draw on Windows and none on Linux, because
   the replacement reproduces glibc, so the recordings that exist still replay and there
   was nothing for a version gate to protect. The header's `numeric.` lines are what
   report that class of difference, per recording, rather than a version refusing the
   whole file.

   12 changes a meaning and still leaves the floor at 9, which is the case the rule does
   not cover: a reader that can tell the versions apart can read both. The analog block's
   mouse pair went from the motion the last ManageMouse delivered to the motion the next
   one will, a frame apart, and nothing in the bytes tells the two readings apart. Only a
   session recorded with a mouse camera reads differently, and no such session can have
   replayed, because both ends of an earlier pair read the stale value and diverge on the
   tick the orbit starts. Every recording that replays clean is keyboard-only, where the
   pair is 0 under either reading and the file is bit-identical. Refusing them would give
   up sessions that work to protect sessions that never did. */
#define REC_VERSION_MIN 9

/* The header declares CONTROL_DIGEST_VERSION (SOURCES/CONTROL.H), which is the set of
   fields Control_StateDigest hashes, and it is deliberately not REC_VERSION: the rule
   above puts a change to what the engine computes in a third case the format version does
   not cover, because the bytes still mean what they meant and the reader can still read
   them. What such a change does break is the comparison, and silently -- a recording whose
   digests were computed over fewer fields mismatches on tick 0 and reads as a session that
   diverged immediately. Declaring it puts that in the mode diff beside the `numeric.`
   lines, where a replay names what it disagrees about instead of failing as though the run
   came apart. */

/* Every buffer the text header passes through, named once so growing it is one decision
   rather than five. A real header runs about 2.3 KB: the mode block, the settings, and
   two binding tables that scale with how much the player has rebound. It grows by about
   30 bytes with every settings row that is recorded, and the failure at the far end is
   quiet in both directions -- the writer drops the lines at the end of it, and the
   reader truncates mid-binding-table and installs a partial one -- so the margin is
   deliberate rather than a round number that happened to fit. */
#define REC_HEADER_MAX 4096

/* Versions 9 to 11 wrote the keyframe with no count and exactly this many fields. */
#define REC_KF_LEGACY_FIELDS 23

/* Sync markers, on the same idea as the socket protocol's <<END>>: a reader that has
 * lost its place needs something it can find again. Without them a stream that goes out
 * of step reads on into whatever the bytes happen to say, and reports a consistency
 * failure at a nonsense tick, which looks like the simulation diverging rather than the
 * reader being lost. One every REC_SYNC_EVERY polls carries the poll and tick the
 * recording was on, so a replay can say where it drifted and pick the stream back up.
 * 13 bytes per marker against a poll that costs about one, so roughly 0.2 bytes a poll. */
#define REC_SYNC 0x60
#define REC_SYNC_MAGIC 0x53594E43u /* "SYNC" */
#define REC_SYNC_EVERY 64

/* Keyframe: named state beside the digest, so a mismatch can say which field moved.
   Every 32 ticks rather than every tick because it is diagnosis rather than detection
   -- the hash already catches the tick -- and one every 32 costs about 8 KB over a
   3700-tick session. */
#define REC_KEY 0x50
#define REC_KEY_EVERY 32
/* Upper bound for the stack keyframe buffers. The harness owns the real count, so this
   only has to be no smaller -- and record_keyframe_fit() checks that rather than
   trusting it, because the failure would be a silent write past a stack array. */
#define REC_KF_MAX 64

/* Verbose telemetry: every value the digest mixes, stored raw beside it.
 *
 * The digest is lossy by construction -- it answers "did this tick match" and nothing
 * else -- so a divergence in a session nobody can re-record leaves ~1300 candidate
 * fields and no way to choose between them. The keyframe narrowed that to 23 named
 * fields every 32 ticks, which covers the hero and the open modal and misses the other
 * actors and all 336 script variables entirely. This carries the lot, every tick, so
 * the first mismatching tick names the field that moved.
 *
 * About 2.8 KB a tick, so it is opt-in (--record-telemetry, or `rec start verbose`)
 * rather than the default: a diagnostic recording, made once, to answer a question a
 * normal one cannot. The bytes are the cost and the time is not -- measured, 0.10 ms of
 * CPU a tick, which is the loop that marshals the values rather than the write.
 */
#define REC_TELE 0x51

/* Which device the player last used, as one byte behind the flags: 1 after a real
 * key-down, 0 after the mouse, the pad or the touch overlay.
 *
 * The type is named for the dimension; the payload answers one question of it, which is
 * whether that device was a keyboard. The header says the same thing in the same words,
 * `input.keyboard=`, and between them that is the whole of what is stored. "Not
 * keyboard" is not a device: it is three of them, and nothing here tells them apart.
 *
 * The payload carries no count, so it cannot grow. A reader has no way to tell the one
 * byte written today from the first byte of a wider record written later, which is the
 * failure the keyframe's count exists to prevent and the reason nothing in this stream
 * may be sized from the live build. So a later need to distinguish the mouse from the
 * pad from the touch overlay wants a type of its own rather than more bytes here.
 *
 * It has to be carried rather than derived, and the stream looks for a moment as though
 * it already holds it. It does not. Touch pokes TabKeys directly, so a tap and a
 * keystroke are the same bytes here and the flag is the only thing that tells them
 * apart -- which is the case it exists for. The mouse wheel and the left stick move it
 * and appear nowhere in a poll. And a poll taken while the console is open records
 * zeroes, though the keys that were typed still counted as keyboard. Reconstructing it
 * would get the accessibility case exactly backwards.
 *
 * Written when it changes, on top of a start value in the header, because both halves
 * are load-bearing: the header alone freezes a session that flipped mid-way, and change
 * records alone leave a session that never flipped -- a player who used the keyboard
 * from boot to quit, which is most of them -- carrying nothing at all and replaying as
 * the default. A session that never flips costs one header line and no stream bytes.
 *
 * What reads it is ChoosePlayerName (SOURCES/GAMEMENU.CPP), which offers a text field to
 * a keyboard and an "<island> - <datetime>" stem to everything else. Without this a
 * replay of a session that typed a save name takes the other branch and writes a
 * different file, and nothing reports it: a save slot is in none of the categories the
 * digest hashes, so the run diverges silently and still exits clean. */
#define REC_DEVICE 0x52

/* The digest split in two, written right behind every tick record: u32 tick, u64 world
 * hash, u64 view hash (Control_StateDigestWorld / View). The tick record's own hash is
 * still the verdict and is unchanged; this says which side of it moved.
 *
 * The combined digest mixes the camera's fields with the world's, so a replay under
 * different camera settings fails it on tick 0 whether or not the game ran differently.
 * The world hash is the one that can answer that: the same inputs giving the same world
 * hash is the same game, however it was shown.
 *
 * Always 64-bit, also under LBA2_REC_HASH32, because a fold of the two would be a third
 * format for one record. 21 bytes a tick, written only on the ticks that carry a hash.
 * Added in format 15, which is why that version exists: an older build's dispatch is a
 * whitelist and would lose its place at this type rather than step over it.
 *
 * Format 16 moved the hero's WAS_DRAWN and DRAW_SHADOW bits from the world side to the
 * view side (the combined hash is unchanged). A format 15 file's split was hashed the old
 * way, so it is read and stepped over but not compared: every tick would differ in a field
 * that did not move. REC_SPLIT_COMPARED_FROM says which formats a replay compares. */
#define REC_SPLIT 0x53
#define REC_SPLIT_COMPARED_FROM 16

/* What is connected, as one byte: bit0 a pad (JoystickIsPresent), bit1 a mouse
 * (Mouse_IsPresent). In two halves as REC_DEVICE is, and for the same reasons: the start
 * in the header's `input.present=`, and a record for each change.
 *
 * The menu's rows read it. Controls and camera dims the stick's rows without a pad and has
 * none for a mouse that is not there, so a replay on a machine with other hardware would
 * step past a row the session changed, or put the cursor on another. Added in format 18;
 * an older recording leaves both to the live run, but for a pad behind a moved stick
 * (replay_inject). */
#define REC_PRESENT 0x54
#define REC_PRESENT_PAD 0x01
#define REC_PRESENT_MOUSE 0x02

/* The savegames the file carries: the state the session started from, written once
 * between the header and the first record, and the state it finished at, appended when
 * it stops. Framed by RECORD_FORMAT.H, which is also where the reasoning about a torn
 * write lives.
 *
 * The end chunk is a trailer, and its absence is load-bearing rather than untidy:
 * Record_Stop only writes it for a session that stopped while a scene was live, so a
 * run that died leaves a recording with no end state, and that is what says the session
 * did not finish. A crash repro wants exactly that recorded.
 *
 * A recording in an older format carries neither, and names its snapshot beside itself
 * in `setup.snapshot=` instead; both readers below take that path too, which is why
 * REC_VERSION_MIN is lower than REC_VERSION. */
#define REC_SNAP_START 0x70
#define REC_SNAP_END 0x71
/* An upper bound on a snapshot, so a length read out of a damaged file is refused
   rather than passed to malloc. A savegame runs to some tens of kilobytes; this is
   three orders of magnitude above that and still nowhere near a plausible allocation. */
#define REC_SNAP_MAX (16u * 1024u * 1024u)

static int s_teleWrite = 0;    /* this session records telemetry */
static int s_teleReported = 0; /* divergences named so far */
static int s_teleSaid = 0;     /* the one-off "telemetry on" line */
/* Asked for by this start rather than by the run. A mid-session start writes a snapshot
   and reloads, so the session begins a couple of ticks after the command that asked for
   it and the intent has to cross that gap; Record_Start sets it and record_begin is the
   only reader. */
static int s_teleAsked = 0;

static FILE *s_f = NULL;
static int s_recording = 0;
static int s_replaying = 0;

static U8 s_prevKeys[TABKEYS_NUM_KEYS];
/* The analog block's last WRITTEN value, so a poll whose analog state did not move can
   be skipped. Compared against, never against zero: a held button and a held stick are
   levels rather than edges, so the poll that RELEASES one differs from the last written
   block and must be written, where comparing against zero would drop it and leave the
   button down for the rest of the replay. */
static S32 s_prevAnalog[6];
static S32 s_prevKey = 0;
static S32 s_menuSample = -1;
static U32 s_prevSrcDelta = 0xFFFFFFFFu;
static U32 s_prevSrc = 0;
static U32 s_replaySrc = 0;
/* Reported apart from the state hash on purpose: "did the clock reproduce" and "did
   the simulation reproduce" are different questions and conflating them hides which
   one failed. */
static long s_refDriftMax = 0;
static long s_refDriftFirstTick = -1;
static long s_syncDriftPoll = -1;

/* Polls that took no input from the file, because the next record belongs to the tick
   path and the reader hands back the previous poll's input rather than read it here.
   Ordinary in principle: the engine's poll count for a tick need not match the
   recording's. Unbounded is a deadlock, and one thing produces it -- the engine is
   inside a modal it can only leave on input, the input it needs is behind a tick it
   cannot reach, and neither end can move. The run then holds a core and prints nothing
   until something outside kills it.

   Measured, the run is not merely bounded on a healthy replay, it is zero: nine of them
   -- five contributed sessions plus pinned, contested, loose-clock and mismatched-step
   arms -- produced no stale poll at all, because two runs of one file poll alike and
   the reader takes one record per poll. So the limit below is not a line drawn through
   a distribution. It is headroom over a measurement of zero, set high enough that any
   legitimate case yet to be found has room, and low enough that a deadlocked run says
   so in under a second instead of after a timeout.

   Counted rather than timed on purpose: the count means the same thing on a slow
   machine and a fast one, and a timeout does not. */
#define REC_STALE_LIMIT 5000
static long s_stalePolls = 0;
static long s_stalePeak = 0;
static int s_staleReported = 0;

static long s_polls = 0;
static long s_ticks = 0;
static long s_bytes = 0;
static long s_quietPolls = 0;
static long s_bytesTicks = 0;
static long s_maxPollsInTick = 0;
static long s_pollsThisTick = 0;

/* Replay-side current sample, re-applied by the mouse hook. */
static S16 s_rsx = 0, s_rsy = 0;
static U32 s_padFirst = 0;
static S32 s_mdx = 0, s_mdy = 0, s_click = 0;
/* The device the recording says the player was last on, and what the writer last wrote.
   The replay side holds between records the way the key table does: nothing in a replay
   generates the SDL events that maintain the live flag, so a value applied once would be
   overwritten by whatever the operator did at the keyboard during playback.

   -1 is a recording that does not say, which is every recording written before the
   format carried it. Those are left to the live flag rather than driven to a default:
   the file has nothing to recover the value from, and a replay that forced one would
   silently change what the existing corpus does at the save-name screen, including the
   recordings that reached it by setting the cvar from the console. */
static S32 s_device = -1;
static S32 s_prevDevice = 0;
/* What is connected, as the recording says (-1: it does not) and as the writer last wrote. */
static S32 s_present = -1;
static S32 s_prevPresent = 0;

static S32 present_now(void) {
    return (JoystickIsPresent() ? REC_PRESENT_PAD : 0) | (Mouse_IsPresent() ? REC_PRESENT_MOUSE : 0);
}
/* The live value from before a replay installed the recording's, and whether there is
   one to put back. Same reasoning as the binding tables: a replay installs the file's
   and the player gets theirs back when it stops. -1 is "nothing installed", so a stop
   without a start puts nothing anywhere. */
static S32 s_deviceSaved = -1;

/* Replay verification. */
static long s_clockMismatchPoll = -1;
static long s_hashMismatchTick = -1;
static long s_ticksChecked = 0;
/* The split's side of the same comparison, from REC_SPLIT. Counted apart from
   s_ticksChecked because a recording before REC_SPLIT_COMPARED_FROM has none this
   build compares, and "no world mismatch" over zero ticks checked is not a match. */
static long s_worldMismatchTick = -1;
static long s_viewMismatchTick = -1;
static long s_splitChecked = 0;
/* What report_extent found, kept rather than printed and dropped. -1 is "not known": the
   scan finds no marker in a file cut inside its start snapshot, and a run with no
   denominator has to be judged on the numerator alone rather than on a divide. */
static long s_extentTicks = -1;
static int s_eof = 0;

static char s_headerBuf[REC_HEADER_MAX];

/* Console commands issued during the session. A recording that carries only input
   cannot reproduce a harness-driven fixture: the walkthrough drives with `teleport`,
   which is a command, not a key. */
#define REC_CMD_MAX 512
/* A whole console line (CONSOLE.CPP keeps 255 characters), so no command is
   recorded cut. The file stores each command's length, so a reader with a smaller
   buffer still steps over a longer one. */
typedef struct {
    U32 tick;
    char line[256];
} T_RecCmd;
static T_RecCmd s_cmds[REC_CMD_MAX];
static int s_nCmds = 0;
static int s_cmdRead = 0;
/* Non-zero while a staged command is running. One of them can open a modal, whose inner
   loop polls, and that poll drains the queue again. */
static int s_cmdDepth = 0;
/* The replay's verdict has been said, so the next path out does not repeat it. */
static int s_endSaid = 0;
/* The version the file being replayed was written at, for the records whose shape it
   decides. Set before the range check, so a refused file never reaches a reader. */
static int s_recVersion = REC_VERSION;
static long s_cmdsRecorded = 0;
static long s_cmdsReplayed = 0;
static U32 s_prevMt = 0;
static long s_mtCalls = 0;
static U32 s_frameClock = 0;
static U32 s_baseline = 0;
static U32 s_baselineCarry = 0;
static char s_snapshot[ADELINE_MAX_PATH] = "-";
/* Whether the snapshot named above is going into the file rather than beside it. The
   header says which, so a reader that finds no chunk knows whether to look for a
   sibling or to accept that the recording carries no starting state at all. */
static int s_snapInline = 0;
/* Replay side: where the recording's own snapshot was staged, empty when it carries
   none. Held rather than rebuilt because the reload happens a tick after the file is
   read, and the path is what says the reload has a staged file to clean up. */
static char s_inlineSnap[ADELINE_MAX_PATH] = "";
/* The same snapshot again, staged before MainLoop so a --replay run can boot into the
   state the recording started from. Kept apart from s_inlineSnap because the two have
   different lifetimes: this one has to outlive Control_Begin's load, and the reload path
   drops its own as soon as the load has read it. */
static char s_bootSnap[ADELINE_MAX_PATH] = "";
/* Whether the path above is this run's to delete. A recording from before the format
   carried its savegame names a sibling instead, and that file belongs to the recording:
   removing it at exit would consume the very thing that makes those files replayable, and
   they are the ones with no second run to replace them. */
static int s_bootSnapOwned = 0;
/* The file this session is on, after a bare name has been resolved to the recordings
   folder. Reported rather than the string the player typed: with a default home, the
   two are usually not the same and only one of them says where to look. */
static char s_recPath[ADELINE_MAX_PATH] = "";
/* The last recording this run wrote, which is not s_recPath: that one moves to whatever
   was replayed last. Empty in a session that has only replayed. */
static char s_lastRecorded[ADELINE_MAX_PATH] = "";
/* The player's own session, saved where a playback takes it over, empty when there is
   nothing to go back to (a replay from the flag, which owns the whole run, or one started
   with no scene live). */
static char s_returnPoint[ADELINE_MAX_PATH] = "";
/* Set once the run is on its way out, so the teardown does not ask for work that needs a
   tick to happen in. */
static int s_atExit = 0;
/* Whether this session reloaded the snapshot before its first recorded or replayed
   frame, and the header line that says so. A mid-session recording does, because a
   save restores actor kinematics by re-deriving them and only a run that took the same
   load path lands in the same state; a from-boot recording does not, and must not be
   made to. The flag is what keeps those two apart on the replay side: reloading a
   from-boot recording would break a path that reproduces exactly as it is. */
static int s_reloaded = 0;
/* The game clock the reload was performed at. The load stamps state from it that the
   state hash does not cover, so the two ends have to take the load at the same reading
   or they part company later, long after the load looks identical. Measured: one step
   apart, and worth an actor's heading 300 ticks on. */
static unsigned s_reloadClock = 0;
/* The step the recorded session ran on, for a replay to pin the same one. 0 until a
   replay reads it out of the header. Carried rather than assumed, because a session
   recorded under `--fixed-dt 20` reproduces on 20 and on nothing else, and the default
   below would silently replay it at a different rate. */
static S32 s_reloadDt = 0;
/* Whether the step in force is one the recorder armed. Only then is it the recorder's to
   put back: a run given --fixed-dt is pinned for its whole length by something that is
   not this. */
static int s_recArmedDt = 0;
static int s_pendingBaseline = 0;
static int s_frameClockValid = 0;
/* This recorder's nominal frame, in two places: the step a recording pins when the run did
   not ask for one, and the step a wait loop mints under a clock this file is holding. 16 ms
   is what the harness and every fixture use, and what docs/RECORDING.md tells a player to
   pass. The two want the same number, so they read the same one. */
#define REC_DEFAULT_DT 16
/* Wait steps minted since the last poll, and the wall clock the run of them began at. */
static U32 s_waitSteps = 0;
static U32 s_waitAnchor = 0;
static int s_hash32 = 0;    /* LBA2_REC_HASH32: store a 32-bit digest */
static int s_hashEvery = 1; /* LBA2_REC_HASH_EVERY: hash one tick in N */

/* Hold ManageTime at `src` until the next poll. A poll ends whatever run of wait steps
   preceded it, so the two are set together. */
static void record_hold_clock(U32 src) {
    s_frameClock = src;
    s_frameClockValid = 1;
    s_waitSteps = 0;
}

/* ---- the binding table the recording was resolved through ----------------- */

/* A replay injects the key table, and `GetInput` rebuilds `Input` from that table *and*
   the bindings, so the bindings are half of the function that turns a recording into
   actions rather than context to note beside it: rebinding one key breaks a replay at
   the tick of the first recorded press. The digest below detects that and cannot repair
   it, so the recording carries the table itself and a replay borrows it for its own
   duration, returning the player's own on the way out, on the same borrow-and-return
   the snapshot reload uses for the save context.

   It is also what keeps this file convertible. The frame intent is a pure function of
   the polled state plus the bindings, so a recording that carries them can be
   re-expressed as a stream of actions later, without being recorded again, on the day
   the reverse lookup exists. A recording that does not carry them cannot. */
/* Sized to MAX_INPUT_SLOTS, which is every slot the header carries and every slot
   InitInput and RestoreInput touch. Not to the live tables: DefKeys is declared with a
   spare entry and GamepadKeys is not, so a copy sized off one of them overruns the
   other by exactly one T_DEF_KEY. */
static T_DEF_KEY s_savedDefKeys[MAX_INPUT_SLOTS];
static T_DEF_KEY s_savedGamepadKeys[MAX_INPUT_SLOTS];
static T_DEF_KEY s_recDefKeys[MAX_INPUT_SLOTS];
static T_DEF_KEY s_recGamepadKeys[MAX_INPUT_SLOTS];
static int s_haveRecBindings = 0;
static U32 s_recBindingContext = 0;
static U32 s_savedBindingContext = 0;
static int s_haveRecBindingContext = 0;
static U32 s_recMenuSuppression = 0;
static U32 s_savedMenuSuppression = 0;
static int s_bindingsInstalled = 0;
static int s_kfReported = 0; /* keyframes reported since the mismatch, capped */

static void bindings_install(void) {
    if (s_bindingsInstalled)
        return;
    memcpy(s_savedDefKeys, DefKeys, MAX_INPUT_SLOTS * sizeof DefKeys[0]);
    memcpy(s_savedGamepadKeys, GamepadKeys, MAX_INPUT_SLOTS * sizeof GamepadKeys[0]);
    s_savedBindingContext = Bindings_GetContext();
    s_savedMenuSuppression = MenuInput_Suppressed();
    if (s_haveRecBindings) {
        memcpy(DefKeys, s_recDefKeys, MAX_INPUT_SLOTS * sizeof DefKeys[0]);
        memcpy(GamepadKeys, s_recGamepadKeys, MAX_INPUT_SLOTS * sizeof GamepadKeys[0]);
        MenuInput_Reset(s_recMenuSuppression);
    }
    /* The combined (key, mask) table is what CheckKey scans; changing the two source
       tables without rebuilding it changes nothing. */
    if (s_haveRecBindingContext)
        Bindings_SetContext(s_recBindingContext);
    else // as old as that, it was made before the pad's fixed menu buttons too
        Bindings_SetContext(s_savedBindingContext & ~BINDINGS_CONTEXT_MENU_BUTTONS);
    s_bindingsInstalled = 1;
}

static void bindings_restore(void) {
    if (!s_bindingsInstalled)
        return;
    memcpy(DefKeys, s_savedDefKeys, MAX_INPUT_SLOTS * sizeof DefKeys[0]);
    memcpy(GamepadKeys, s_savedGamepadKeys, MAX_INPUT_SLOTS * sizeof GamepadKeys[0]);
    MenuInput_Reset(s_savedMenuSuppression);
    Bindings_SetContext(s_savedBindingContext);
    s_bindingsInstalled = 0;
}

/* Digest of the binding table, so a recording knows which bindings resolved it.
   Its own FNV rather than the harness's state digest: this hashes the tables the file
   carries, not the game, and the two must be able to change without disturbing each
   other. */
static void bindings_mix(unsigned long long *h, S32 v) {
    const unsigned char *b = (const unsigned char *)&v;
    unsigned i;
    for (i = 0; i < sizeof v; i++) {
        *h ^= b[i];
        *h *= 1099511628211ULL;
    }
}

static unsigned long long bindings_digest(void) {
    unsigned long long h = 14695981039346656037ULL;
    S32 i;
    for (i = 0; i < MAX_INPUT_SLOTS; i++) {
        bindings_mix(&h, (S32)DefKeys[i].Key1);
        bindings_mix(&h, (S32)DefKeys[i].Key2);
        bindings_mix(&h, (S32)GamepadKeys[i].Key1);
        bindings_mix(&h, (S32)GamepadKeys[i].Key2);
    }
    return h;
}

/* ---- little-endian scalars ----------------------------------------------- */

static void put8(U8 v) {
    fputc(v, s_f);
    s_bytes++;
}
static void put16(U16 v) {
    put8((U8)(v & 0xFF));
    put8((U8)(v >> 8));
}
static void put32(U32 v) {
    put16((U16)(v & 0xFFFF));
    put16((U16)(v >> 16));
}
static void put64(unsigned long long v) {
    put32((U32)(v & 0xFFFFFFFFu));
    put32((U32)(v >> 32));
}

static int get8(U8 *v) {
    int c = fgetc(s_f);
    if (c == EOF)
        return 0;
    *v = (U8)c;
    return 1;
}
static int get16(U16 *v) {
    U8 a, b;
    if (!get8(&a) || !get8(&b))
        return 0;
    *v = (U16)(a | (b << 8));
    return 1;
}
static int get32(U32 *v) {
    U16 a, b;
    if (!get16(&a) || !get16(&b))
        return 0;
    *v = (U32)a | ((U32)b << 16);
    return 1;
}
static int get64(unsigned long long *v) {
    U32 a, b;
    if (!get32(&a) || !get32(&b))
        return 0;
    *v = (unsigned long long)a | ((unsigned long long)b << 32);
    return 1;
}

/* ---- the mode header ------------------------------------------------------ */

/* The "what am I running under" report. Everything a replay could trip over. */
/* The file part of a path, for the header. The snapshot is written beside the
   recording, so naming it by path would put the recorder's home directory into a file
   meant to be handed to someone else, and the path would be wrong on their machine
   anyway. */
static const char *path_leaf(const char *path) {
    const char *slash = strrchr(path, '/');
    const char *back = strrchr(path, '\\');
    /* Nested rather than one condition: `AND (` reformats to `AND(`, the macro reading
       as a call as soon as a parenthesised group follows it. */
    if (back != NULL) {
        if (slash == NULL OR back > slash)
            slash = back;
    }
    return (slash != NULL) ? slash + 1 : path;
}

/* The other direction, at replay: put the header's name back beside the recording it
   came with. A name that already carries a separator is left alone, which is what lets
   a recording written before the header held a leaf still find its snapshot. */
static void snapshot_beside(const char *recPath, const char *name, char *out, size_t n) {
    const char *leaf;

    if (strchr(name, '/') != NULL OR strchr(name, '\\') != NULL) {
        snprintf(out, n, "%s", name);
        return;
    }

    leaf = path_leaf(recPath);
    if (leaf == recPath) {
        snprintf(out, n, "%s", name); /* the recording is in the working directory too */
        return;
    }
    snprintf(out, n, "%.*s%s", (int)(leaf - recPath), recPath, name);
}

/* The mode a recording was made under, and the settings that decide whether it can be
   reproduced. Written into the header and rebuilt live for comparison, so the two can
   never be assembled from different lists.

   The `numeric.` lines are the arithmetic a replay has to agree with, and they are
   named traits rather than a platform because the platform is not what decides it.
   Two of them so far:

   `numeric.rng` is the generator behind Rnd. Two builds drawing from different ones
   cannot reproduce each other, and libc's rand() is a different sequence with a
   different RAND_MAX per platform, which on its own is enough to make a recording
   unreplayable anywhere but the machine that made it.

   `numeric.long_double_bits` is the mantissa the float projection and rotation
   routines (LIB386/3D) compute in, X87_REAL_MANT_DIG from 3D/X87REAL.H; the name is
   older than that header. 64 where long double is the x87's 80-bit type, which is both
   x86-64 hosts, so Linux and Windows agree; 53 everywhere else (ARM, PowerPC), where
   the routines compute in double. The two differ only at exact half-pixel ties in
   the projection, but a replay can still diverge on one, so recording the trait
   means such a replay opens by naming the arithmetic it disagrees about, instead of
   diverging somewhere in the middle and reading like a bug in the simulation.

   The settings block is the Auto camera's, and it is there because it was measured:
   replaying a session against a config missing FollowCamera diverges at tick 0, and one
   missing FollowCamGroundClearance at tick 2 -- the camera rests at a different
   distance, and the digest covers the camera. Removing AllCameras, the mouse settings,
   Shadow or DetailLevel from the same config changed nothing. So the boundary is the
   Auto camera's own block rather than the whole of the config, and a setting joins it
   when a replay is shown to turn on it.

   `mode.audio` is there because whether audio came up decides what the simulation
   computes, in two places. SOURCES/AMBIANCE.CPP draws its random pan only
   `if (!IsSamplePlaying(...))`, from the one stream actor behaviour draws from, so one
   draw either way and the next actor to reach TM_ANGLE_RND turns to a different angle.
   And a dialogue with the text off spins on `TestSpeak()` until the voice sample ends
   (SOURCES/MESSAGE.CPP), which is worth hundreds of ticks rather than one draw. With no
   sample driver both answers are an unconditional no, which is a different branch and
   not a quieter one.

   `mode.verbose` is the same kind of answer for telemetry: whether this recording
   carries it, rather than whether the command line asked for it, since `rec start
   verbose` arms one session and the flag arms the run. Read outside a session -- `rec
   info` with no path -- there is no recording carrying anything, and it reports what one
   started now would carry.

   It records what the run got rather than what was asked for, because three routes
   reach the same place: `--no-audio`, `--headless` (which implies it), and a host where
   InitSampleDriver fails and the run continues silently. A recording made with sound
   cannot be reproduced by a replay without it, and since `--fixed-dt` requires
   `--headless` today, that is every replay. Naming the line is what turns that into a
   sentence at the top of the run instead of a divergence to be diagnosed.

   One line per key rather than a digest: `rec info` diffs the header line by line, so a
   named line reports the key that differs, and a digest could only report that
   something did.

   Returns 0 if the buffer was too small, because a truncated header silently drops the
   lines at the end of it, and the reader would report the setting as absent rather than
   as unread. */
static S32 write_mode_lines(char *out, size_t n) {
    int wrote = snprintf(out, n,
                         "engine=%s\n"
                         "mode.headless=%d\n"
                         "mode.audio=%d\n"
                         "mode.fixed_dt=%d\n"
                         "mode.step_armed_tick=%ld\n"
                         "mode.verbose=%d\n"
                         "build.flags=%s\n"
                         "build.platform=%s\n"
                         "numeric.rng=%s\n"
                         "numeric.digest=%d\n"
                         "numeric.long_double_bits=%d\n"
                         "mode.resolution=%ux%u\n"
                         "mode.language=%d\n"
                         "input.keyboard=%d\n"
                         "input.present=%d\n"
                         "input.menu_suppressed=%u\n"
                         "bindings.context=%u\n"
                         "setup.snapshot=%s\n"
                         "setup.reloaded=%d\n"
                         "setup.reload_clock=%u\n"
                         "clock.timer_ref_hr=%u\n"
                         "clock.sim_carry=%u\n"
                         "clock.rng_seed=%u\n"
                         "data.master=%s\n"
                         "bindings.digest=%016llx\n",
                         LBA2_VERSION_STRING,
                         Control_IsHeadless(),
                         Control_AudioActive(),
                         (int)Timer_FixedDtValue(),
                         Control_StepArmedTick(),
                         s_teleWrite || Control_RecordTelemetry(),
                         BUILD_FLAGS_STR,
                         Sys_PlatformName(),
                         Rnd_StreamName(),
                         CONTROL_DIGEST_VERSION,
                         (int)X87_REAL_MANT_DIG,
                         (unsigned)ModeDesiredX, (unsigned)ModeDesiredY,
                         (int)Language,
                         LastInputWasKeyboard ? 1 : 0,
                         (int)present_now(),
                         (unsigned)MenuInput_Suppressed(),
                         (unsigned)Bindings_GetContext(),
                         s_snapInline ? "(inline)" : path_leaf(s_snapshot),
                         s_reloaded, s_reloadClock,
                         (unsigned)TimerRefHR,
                         (unsigned)LastSimRefHR,
                         (unsigned)Rnd_LastSeed(),
                         Distrib_MasterName(Distrib_GetMaster()),
                         bindings_digest());
    if (wrote <= 0 || (size_t)wrote >= n)
        return 0;
    /* The rest comes from the engine, which this module deliberately cannot see. */
    if (!Control_DescribeState(out + wrote, n - (size_t)wrote))
        return 0;
    /* The globals no savegame carries, which the replay installs rather than compares.
       Written last because they are payload rather than description, and appended to
       whatever the two calls above have already put in the buffer. */
    {
        size_t at = strlen(out);
        return Control_WriteUncarried(out + at, n - at);
    }
}

/* ---- record --------------------------------------------------------------- */

static char s_armRecord[ADELINE_MAX_PATH];
static char s_armReplay[ADELINE_MAX_PATH];
/* Which of the two the flag asked for, rather than which of the two strings is not
   empty. The strings cannot answer it: an empty name is a name the recorder now picks
   for itself, so dispatching on `s_armRecord[0]` made `--record ""` arm the recorder and
   then match neither branch -- the run recorded nothing, said nothing, and exited 0.
   `--replay ""` was the worse half of the same bug, because a clean replay also exits 0,
   so a harness could not tell the two apart. 0 = nothing armed, 1 = record, 2 = replay. */
static int s_armed = 0;

/* The console tokenizer hands paths through verbatim and fopen has never known what
   `~` means, so a player typing the obvious path gets a failure with no clue in it. */
static const char *expand_home(const char *path, char *buf, size_t n) {
    const char *home;
    if (!path || path[0] != '~' || (path[1] != '/' && path[1] != 0))
        return path;
    home = getenv("HOME");
    if (!home || !home[0])
        return path;
    snprintf(buf, n, "%s%s", home, path + 1);
    return buf;
}

/* Where a recording lives when the player did not say.
 *
 * A name with no directory in it is a name in the recordings folder, which sits beside
 * the saves. That is the whole rule, and it runs the same way for reading and for
 * writing: a recording made as `session.rec` is replayed as `session.rec`, from
 * wherever the run happens to be started. Anything with a separator in it is a path and
 * is left alone, so `./session.rec` still means the one here.
 *
 * The exception is for reading only, and it is there because the alternative is a
 * "cannot open" for a file the player is looking straight at: a bare name the folder
 * does not have, but the working directory does, is taken from the working directory.
 * It cannot pick the wrong one, because it only applies where the folder has nothing.
 *
 * `n` is the size of `buf`, and is passed on rather than assumed: every caller here
 * hands over all that GetRecordingsPath will write, and the first one that does not
 * should get a short path rather than a smashed stack. */
static const char *rec_resolve(const char *path, char *buf, size_t n, int forWrite) {
    char home[ADELINE_MAX_PATH];
    char here[ADELINE_MAX_PATH];

    path = expand_home(path, home, sizeof home);
    if (path == NULL OR path[0] == 0) {
        /* Through `buf` rather than straight back out. `path` may be pointing at `home`
           by now, and handing a caller the address of a local that is about to go is a
           different kind of wrong from the empty name it was asked to resolve. */
        buf[0] = 0;
        return buf;
    }
    if (strchr(path, '/') != NULL OR strchr(path, '\\') != NULL) {
        snprintf(buf, n, "%s", path);
        return buf;
    }

    snprintf(here, sizeof here, "%s", path);
    GetRecordingsPath(buf, (U16)((n < ADELINE_MAX_PATH) ? n : ADELINE_MAX_PATH), here);
    if (!forWrite && !ExistsFileOrDir(buf) && ExistsFileOrDir(here))
        snprintf(buf, n, "%s", here);
    return buf;
}

/* A name for a recording nobody named.
 *
 * Pressing record must not require thinking of a filename first. That is true of the
 * console with no argument and it is the whole shape of the in-game button this is
 * groundwork for, which has nowhere to type one at all.
 *
 * Local time rather than a counter, so what accumulates in the folder reads as sessions
 * and sorts as they were played. Repeats inside one second are numbered rather than
 * left to collide: a driver on the control socket can ask twice faster than the stamp
 * moves, and the second recording would otherwise replace the first while both reported
 * success -- the same failure `unique_shoot_path` exists to prevent for screenshots.
 * Falling out of the loop leaves the last candidate, which is a hundred recordings in
 * one second and not a case worth a failure path. */
static void rec_auto_name(char *out, size_t n) {
    char stamp[32];
    char name[64];
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    int spare;

    if (lt == NULL || strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", lt) == 0)
        snprintf(stamp, sizeof stamp, "%lu", (unsigned long)now);

    for (spare = 0; spare < 100; spare++) {
        if (spare == 0)
            snprintf(name, sizeof name, "session-%s.rec", stamp);
        else
            snprintf(name, sizeof name, "session-%s-%d.rec", stamp, spare + 1);
        GetRecordingsPath(out, (U16)((n < ADELINE_MAX_PATH) ? n : ADELINE_MAX_PATH), name);
        if (!ExistsFileOrDir(out))
            return;
    }
}

/* The most recently written recording in the folder, for `rec play` with no argument.
 *
 * Modification time rather than the name. The auto-named ones happen to sort by time,
 * but a recording someone named sorts wherever its name puts it, and "play the one I
 * just made" has to mean the one just made or the no-argument form is a trap.
 *
 * Only names ending `.rec`, which is what the auto-name writes and what the docs use.
 * The staging savegame beside a live recording is `<leaf>.staging.lba` and does not
 * match, which is the point: it is in this folder precisely so the load menu cannot
 * see it, and it must not become something a player can replay either. */
static S32 rec_newest(char *out, size_t n) {
    char dir[ADELINE_MAX_PATH];
    char path[ADELINE_MAX_PATH];
    struct dirent *ent;
    DIR *d;
    time_t best = 0;
    S32 found = 0;

    GetRecordingsPath(dir, ADELINE_MAX_PATH, NULL);
    d = opendir(dir);
    if (d == NULL)
        return 0;
    while ((ent = readdir(d)) != NULL) {
        struct stat st;
        size_t len = strlen(ent->d_name);

        /* Searched in the last four characters alone, so this is a suffix test rather
           than a contains test: `notes.recovered.lba` holds `.rec` and is not one. */
        if (len < 4 || ade_strcasestr(ent->d_name + len - 4, ".rec") == NULL)
            continue;
        GetRecordingsPath(path, ADELINE_MAX_PATH, ent->d_name);
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        /* A modification time is accurate to the second, so two recordings can share
           one. Break that by name, which does not identify the later of the two and
           does give the same answer every time this is asked: a folder that picked a
           different recording on each run would be the worse failure. Within one
           session the tie does not arise, because a recording this run made is
           preferred by name in Record_Play. */
        if (found && (st.st_mtime < best ||
                      (st.st_mtime == best && strcmp(path, out) <= 0)))
            continue;
        best = st.st_mtime;
        found = 1;
        snprintf(out, n, "%s", path);
    }
    closedir(d);
    return found;
}

static int s_recordFromCli = 0;

void Record_ArmRecord(const char *path) {
    snprintf(s_armRecord, sizeof s_armRecord, "%s", path ? path : "");
    s_armReplay[0] = 0;
    s_armed = 1;
    /* The flag records from the first poll of a run whose whole setup is on the command
       line, so the setup reproduces by being typed again. Nothing to reload, and a
       reload here would land the recording somewhere the replay's boot never reaches. */
    s_recordFromCli = 1;
}

static int s_replayFromCli = 0;
/* The boot scene load's seed, read out of the header at arm time; see replay_peek_seed. */
static U32 s_peekSeed = 0;
static int s_havePeekSeed = 0;

/* Read one field out of the header before the replay itself starts.
 *
 * ChangeCube seeds the shared RNG from TimerRefHR (SOURCES/OBJECT.CPP), and on the
 * --load path it does so about two hundred lines before LoadGame installs the savegame's
 * clock -- so the seed is how many milliseconds this process took to boot. Measured on
 * one byte-identical recording replayed fourteen times on an idle machine: seed 40
 * eleven times and seed 41 three times, and the one-millisecond difference decided the
 * verdict every time, clean at 40 and diverging at tick 225 at 41.
 *
 * A replay cannot ask the file for that seed through the usual path. The recorder starts
 * on the first input poll, which is after the boot scene load, and by then the stream has
 * been seeded and drawn from and no later correction can reach it. So this runs from
 * Record_SeedHook, at the load itself: late enough that the recordings folder resolves,
 * early enough that the seed is still the one being asked for. Everything else in the
 * header still waits for Record_Play.
 *
 * Not from Record_ArmReplay, which is where the flag is parsed. rec_resolve reads the
 * recordings folder, and calling it that early does not merely fail to find a bare name
 * -- it leaves Record_Play unable to open the same name later. */
static void replay_peek_seed(const char *path) {
    char resolved[ADELINE_MAX_PATH];
    char buf[2048];
    size_t got;
    FILE *f;
    U32 v;

    s_havePeekSeed = 0;
    if (!path || !path[0])
        return;
    /* Through the same resolver Record_Play uses, because a bare name is a recording in the
       recordings folder rather than one in the working directory, and opening the raw string
       finds nothing. Measured before this went through it: the same file replayed clean when
       named by its path and diverged at tick 223 when named `bare.rec`, which is the whole
       fix silently not applying to the shorter of the two ways of asking. */
    path = rec_resolve(path, resolved, sizeof resolved, 0);
    if (!path[0])
        return;
    f = fopen(path, "rb");
    if (!f)
        return; /* Record_Play reports a file it cannot open; this one stays quiet. */
    got = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[got] = 0;
    if (RecFmt_ReadU32(buf, "clock.rng_seed=", &v)) {
        s_peekSeed = v;
        s_havePeekSeed = 1;
    }
}

void Record_ArmReplay(const char *path) {
    snprintf(s_armReplay, sizeof s_armReplay, "%s", path ? path : "");
    s_armRecord[0] = 0;
    s_armed = 2;
    s_replayFromCli = 1;
}

/* A recording that starts mid-session has no setup: replaying it would need the whole
   run before it reproduced first. A savegame beside the recording is that setup, and
   the engine's own serialiser already writes one. Measured, a save restores everything
   the state hash covers except the position and heading of actors that were moving,
   which are re-derived from their scripts on load, so a replay from the snapshot is
   faithful for the hero, the scene, quest state and every static actor, and the hash
   reports where the moving ones part company.

   The player's own save context is put back afterwards, because recording must not
   disturb the run it observes. */
static void record_save_to(const char *out) { Control_WriteSnapshot(out); }

/* Where a snapshot rests on its way into or out of the recording.
 *
 * The engine's save layer works in paths at both ends -- SaveGame writes GamePathname,
 * LoadGameNumCube reads it -- so a snapshot that lives inside the file still has to
 * touch the filesystem once on the way past. Teaching those two a buffer would be the
 * tidier answer and a far larger change, in the one part of the tree where the wire
 * format is pinned bit for bit.
 *
 * The recordings folder rather than the save folder, which is the obvious place and the
 * wrong one: the load menu lists every .LBA it finds there (SOURCES/GAMEMENU.CPP), so a
 * staging file would appear to the player as a save nobody made.
 *
 * Named for the recording it belongs to, which is the property the sibling savegames
 * had and the one thing keeping two engines on one user directory out of each other's
 * way. A single shared name lets a second engine overwrite the savegame the first is
 * about to reload, and a savegame from somebody else's session is a far quieter failure
 * than a missing file. Two runs recording to the same name are already contending for
 * the recording itself, so there is nothing left for this to protect. */
/* Staging under a name of the recording's, with `suffix` separating the two kinds: the
   snapshot a session is loaded from, and the player's own game held while a playback runs
   over it. Two names because a playback needs both at once and one file cannot be both. */
static void record_scratch_path_as(char *out, size_t n, const char *suffix) {
    char p[ADELINE_MAX_PATH];
    char name[ADELINE_MAX_PATH];
    snprintf(name, sizeof name, "%s.%s.lba",
             s_recPath[0] ? path_leaf(s_recPath) : "rec", suffix);
    GetRecordingsPath(p, ADELINE_MAX_PATH, name);
    snprintf(out, n, "%s", p);
}

/* Stage a snapshot, and report whether one is actually there.
 *
 * The check is the point. Control_WriteSnapshot returns 1 whatever SaveGame did with
 * it, so a save that failed is indistinguishable from one that worked -- and the caller
 * goes on to reload the path it was given. Removing any earlier file first is what turns
 * that into a failure rather than a surprise: without it a run whose save failed reloads
 * whatever a previous run left behind, which is a live session replaced by an unrelated
 * one. */
static S32 record_write_snapshot_as(char *out, size_t n, const char *suffix) {
    record_scratch_path_as(out, n, suffix);
    remove(out);
    record_save_to(out);
    if (ExistsFileOrDir(out))
        return 1;
    fprintf(stderr, "[rec] could not write the snapshot at %s\n", out);
    out[0] = 0;
    return 0;
}

static S32 record_write_snapshot(char *out, size_t n) {
    return record_write_snapshot_as(out, n, "staging");
}

/* Copy a staged snapshot into the stream as a chunk, and drop the staging file.
 *
 * Deliberately outside the s_bytes accounting, which measures the record stream: a
 * report that folded a savegame into "bytes input" would say the input cost twenty
 * times what it does.
 *
 * Written whole and flushed, so the window in which this can tear is one write. What
 * survives a tear is the point of the frame rather than a hope about it: the length
 * goes down before the payload and is never revisited, so a file that stops in here
 * stops short of its tail and the reader below refuses it by name. */
static S32 record_write_chunk(U8 op, const char *file) {
    U8 head[REC_CHUNK_HEAD], tail[REC_CHUNK_TAIL];
    FILE *in;
    char *buf;
    long len = 0; /* named in the failure line below, which a short-circuiting fseek reaches */
    size_t got;
    S32 ok;

    if (!s_f)
        return 0;
    in = fopen(file, "rb");
    if (!in) {
        fprintf(stderr, "[rec] cannot read the snapshot at %s; it is not in the recording\n", file);
        return 0;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (len = ftell(in)) <= 0 || (U32)len > REC_SNAP_MAX) {
        fclose(in);
        fprintf(stderr, "[rec] snapshot at %s is %ld bytes; not carrying it\n", file, len);
        return 0;
    }
    rewind(in);
    buf = (char *)malloc((size_t)len);
    if (!buf) {
        fclose(in);
        return 0;
    }
    got = fread(buf, 1, (size_t)len, in);
    fclose(in);
    if (got != (size_t)len) {
        free(buf);
        fprintf(stderr, "[rec] snapshot at %s read short; not carrying it\n", file);
        return 0;
    }

    RecFmt_PutChunkHead(head, sizeof head, op, (U32)len);
    RecFmt_PutChunkTail(tail, sizeof tail, (U32)len);
    ok = fwrite(head, 1, sizeof head, s_f) == sizeof head &&
         fwrite(buf, 1, (size_t)len, s_f) == (size_t)len &&
         fwrite(tail, 1, sizeof tail, s_f) == sizeof tail && fflush(s_f) == 0;
    free(buf);
    if (!ok) {
        /* The staged copy stays. A chunk the disk refused leaves a torn frame the
           reader will reject, and deleting the only other copy of that state would
           turn a recording missing its snapshot into one that never had it. */
        fprintf(stderr, "[rec] could not write the snapshot into the recording; "
                        "the staged copy is at %s\n",
                file);
        return 0;
    }
    remove(file);
    return 1;
}

/* The other end: lift a chunk out of the stream and stage it where the save loader can
   be pointed at it. The caller has already positioned the file at the chunk's head.

   `outPath` NULL reads the chunk without staging it, which is what a replay that is not
   going to reload wants: the stream still has to be stepped over, and writing a file
   nothing will open would leave it behind for somebody to find later and wonder about.

   A chunk whose tail does not close it is refused rather than staged. This is the case
   the frame exists for: a recording cut off mid-snapshot would otherwise hand the save
   loader a file that is a valid savegame right up to where it stops, and a replay would
   begin from a state the session never had. */
static S32 replay_read_chunk(U8 want, char *outPath, size_t n, const char *suffix) {
    U8 head[REC_CHUNK_HEAD], tail[REC_CHUNK_TAIL];
    U8 op = 0;
    U32 len = 0;
    char *buf;
    FILE *out;
    S32 ok;

    if (fread(head, 1, sizeof head, s_f) != sizeof head)
        return 0;
    if (!RecFmt_GetChunkHead(head, sizeof head, &op, &len) || op != want)
        return 0;
    if (len == 0 || len > REC_SNAP_MAX) {
        fprintf(stderr, "[rec] snapshot in this recording claims %u bytes; refusing it\n",
                (unsigned)len);
        return 0;
    }
    buf = (char *)malloc((size_t)len);
    if (!buf)
        return 0;
    if (fread(buf, 1, (size_t)len, s_f) != (size_t)len ||
        fread(tail, 1, sizeof tail, s_f) != sizeof tail ||
        !RecFmt_ChunkTailOk(tail, sizeof tail, len)) {
        free(buf);
        fprintf(stderr, "[rec] the snapshot in this recording is incomplete; "
                        "the session it was made from did not finish writing it\n");
        return 0;
    }

    if (outPath == NULL) {
        free(buf);
        return 1;
    }

    record_scratch_path_as(outPath, n, suffix);
    out = fopen(outPath, "wb");
    if (!out) {
        free(buf);
        fprintf(stderr, "[rec] cannot stage the snapshot at %s\n", outPath);
        outPath[0] = 0;
        return 0;
    }
    ok = (fwrite(buf, 1, (size_t)len, out) == (size_t)len);
    if (fclose(out) != 0)
        ok = 0;
    free(buf);
    if (!ok) {
        fprintf(stderr, "[rec] could not write the staged snapshot at %s\n", outPath);
        remove(outPath);
        outPath[0] = 0;
    }
    return ok;
}

/* Registered by both a recording and a replay, and it does two things rather than one.
 *
 * Record_Stop flushes the stream, which is why a recording wants it: a crash runs no
 * atexit handler but a menu quit does, and one tick of loss beats a whole session.
 *
 * The binding restore is why a *replay* needs it, and that one is not housekeeping. A
 * replay installs the recording's key tables so the file resolves against the bindings
 * it was made under. If the run ends before the stream does -- `--tick N --exit`, the
 * window closed, anything -- Record_Stop never runs, and the normal exit path writes
 * lba2.cfg from whatever DefKeys holds. That is the recording's bindings, written
 * permanently over the player's own. Restored here unconditionally, because Record_Stop
 * returns early once the stream is closed and would skip it. */
static void record_flush_at_exit(void) {
    /* No ticks left, so nothing can issue a reload and there is no game to return to.
       Without this the exit path asks for one anyway and says so, which is a line
       promising something that will not happen. The return point is removed below
       instead. */
    s_atExit = 1;
    Record_Stop();
    bindings_restore();
    Control_RestoreUncarried();
    Control_RestoreSettings();
    /* A replay that ended before its reload landed still has the snapshot staged. The
       reload path drops it as soon as the load has read it; this is the other way out,
       and it is here for the same reason the binding restore is: the run can stop at
       any point, and what it leaves on disk should not depend on where. */
    if (s_inlineSnap[0]) {
        remove(s_inlineSnap);
        s_inlineSnap[0] = 0;
    }
    if (s_bootSnap[0]) {
        if (s_bootSnapOwned)
            remove(s_bootSnap);
        s_bootSnap[0] = 0;
        s_bootSnapOwned = 0;
    }
    /* The player's session, if the run ends before it could be put back. Removing it is
       all that is left to do here: there are no more ticks, so the reload Record_Stop
       asked for is never going to be issued. */
    if (s_returnPoint[0]) {
        remove(s_returnPoint);
        s_returnPoint[0] = 0;
    }
}

/* atexit once per run, whichever end armed it first. */
/* Refuse to write or compare a keyframe the local buffers cannot hold. Says so once:
   the alternative is either a stack overrun or a silent stop, and a keyframe is
   diagnosis, so losing it costs nothing else. */
static int record_keyframe_fit(void) {
    static int said = 0;
    if (Control_KeyframeCount() <= REC_KF_MAX)
        return 1;
    if (!said) {
        said = 1;
        fprintf(stderr, "[rec] keyframe has %d fields, this build holds %d; not recording it\n",
                (int)Control_KeyframeCount(), (int)REC_KF_MAX);
    }
    return 0;
}

static void record_arm_atexit(void) {
    static int armed = 0;
    if (!armed) {
        armed = 1;
        atexit(record_flush_at_exit);
    }
}

/* ---- the reload, which both ends of a mid-session recording go through ------ */

/* A mid-session load is not the load `--load` performs, and the difference is not
   cosmetic: measured, the same file loaded at boot and loaded mid-session part company
   on the position and heading of every actor that was moving, while the same file
   loaded mid-session at two different ticks parts company on nothing. So the load is a
   reproducible starting point only if both ends take this path, which is why the setup
   belongs to the recording rather than to the command line.
 *
 * Deferred rather than done here. `LoadGameNumCube` only names the cube; the load lands
 * at the next `ChangeCube` in MainLoop's body, and the tick hook is the one place that
 * runs after it. */
static char s_reloadSave[ADELINE_MAX_PATH];
static char s_reloadThen[ADELINE_MAX_PATH];
/* 0 = begin recording after it lands, 1 = begin replay, 2 = restore and begin nothing.
   The third is the way back out of a playback: a replay loads the recording's world over
   the player's, and the player's has to be put back afterwards or watching a recording
   costs them their session. */
#define REC_RELOAD_RECORD 0
#define REC_RELOAD_PLAY 1
#define REC_RELOAD_RESTORE 2
static int s_reloadForPlay = REC_RELOAD_RECORD;
static int s_reloadState = 0; /* 1 = asked for, 2 = issued and waiting for the cube */
/* The tick hook sees the load land; the poll hook is where the session begins. Keeping
   that split matters for one measured reason: the header's clock baseline is sampled
   where recording starts and re-applied where replay starts, so the two have to be the
   same point in the frame. Beginning at the hook instead cost 16 ms of clock drift --
   exactly one step -- and a state mismatch at tick 1. */
static int s_beginAtPoll = 0; /* 0 = nothing pending, 1 = record, 2 = replay */
/* Stopped after the load was issued. It cannot be taken back -- the engine is going to
   change cube either way -- and dropping the state machine there would strand
   FlagLoadGame set, which is the one thing about this path that must not be got wrong.
   So the reload still lands and still cleans up; only the session is called off. */
static int s_reloadAbort = 0;

static void record_reload_request(const char *save, const char *then, int forPlay) {
    snprintf(s_reloadSave, sizeof s_reloadSave, "%s", save);
    snprintf(s_reloadThen, sizeof s_reloadThen, "%s", then);
    s_reloadForPlay = forPlay;
    /* Cleared here so the step belongs to the request rather than to the run: a session
       that replays a recording and then starts one of its own would otherwise still be
       holding the replayed recording's step. Nothing reads it on this path today --
       Timer_FixedDtActive() is true by then and the arming is skipped -- so this is
       keeping the invariant local rather than resting it on a guard somewhere else.
       Record_Play sets it from the header immediately after calling this. */
    s_reloadDt = 0;
    s_reloadState = 1;
}

static void record_reload_issue(void) {
    /* Pin the step here, which is the one place a mid-session recording can.
     *
     * Timer_EnableFixedDt zeroes TimerRefHR, and that is only safe where a load follows
     * to put the clock back -- which is exactly what this function is about to do. It is
     * the same order Control_Begin uses on the --load path (arm, then load), and it is
     * why arming here works where the two points that were tried before did not: the
     * first input poll and the end of argument parsing have no load behind them, so the
     * zeroed clock is what the session then runs on.
     *
     * Both ends, so a recording and its replay reach the load the same way. Only when the
     * run did not already ask for a step: re-arming an active one would reset the clock
     * of a session that is already pinned and reproducing.
     *
     * The replay takes the step out of the recording's header rather than the default,
     * so a session played at some other step replays at that one. */
    if (s_reloadForPlay != REC_RELOAD_RESTORE && !Timer_FixedDtActive()) {
        Timer_EnableFixedDt((U32)(s_reloadDt > 0 ? s_reloadDt : REC_DEFAULT_DT));
        s_recArmedDt = 1;
        /* The other place a run can arm one. A session started from the console reaches
           here part-way through its own run, and a replay of that session reaches it
           before the first tick, so the two arm the same step at different moments and
           the header has to carry which. */
        Control_NoteStepArmed();
    }

    /* Before the load, because the load is what reads it. A savegame restores the
       fields the hash covers and re-derives the rest, and some of what it re-derives is
       stamped from the game clock; the two ends do not arrive here with the same
       reading, since writing the snapshot costs the recording a frame the replay never
       spends. Same state at tick 0 either way, and one actor's heading apart 300 ticks
       later, which is what this closes. */
    /* A restore is going back to ordinary play, where the clock is the host's again and
       nothing is being reproduced, so it neither carries a reading nor stamps one. */
    if (s_reloadForPlay == REC_RELOAD_PLAY)
        SetTimerHR((U32)s_reloadClock);
    else if (s_reloadForPlay == REC_RELOAD_RECORD)
        s_reloadClock = (unsigned)TimerRefHR;

    /* The recording's settings too, because the load places the camera under them: with the
       Auto camera's own clearance the obstruction search is left out, without it the search
       writes a pitch of its own over the savegame's. */
    if (s_reloadForPlay == REC_RELOAD_PLAY && !Control_ReplayOwnSettings())
        Control_InstallSettings(s_headerBuf);

    Control_BorrowSaveContext();
    Control_RequestLoad(s_reloadSave);
}

/* The file asked for a tick ago cannot be loaded (a full disk, say), so nothing is, and
   the session it was for does not begin. The player's own is kept where it is. */
static void record_reload_refused(void) {
    Console_Print("rec: %s cannot be loaded", s_reloadSave);
    if (s_reloadForPlay == REC_RELOAD_RESTORE) {
        s_returnPoint[0] = 0; /* not removed: it is all there is of that game */
        return;
    }
    if (s_f) {
        fclose(s_f);
        s_f = NULL;
    }
    s_recPath[0] = 0;
    s_teleAsked = 0;
    Control_RestoreSettings(); /* a replay from the command line had them since boot */
}

static void record_reload_landed(void) {
    Control_ClearLoadFlag();

    /* Deliberately no reseed here. ChangeCube is the engine's only Rnd_Seed and outside
       the demo reel it seeds from TimerRefHR (SOURCES/OBJECT.CPP), so two ends that
       reach the cube change at different readings draw different streams. Pinning the
       clock before the load settles that at its cause: both ends reach the cube change
       at the same TimerRefHR, so the seed follows without being carried. That also holds
       for cube changes later in a session, which a seed named in the header could not
       reach. */

    /* The recorder does not get to change which save the session is on. */
    Control_ReturnSaveContext();

    /* The staged copy has served its purpose: LoadGameNumCube read the whole file when
       the load was requested, and the state came out of the buffer it left behind. Only
       ever the staging path, never a save somebody named. */
    if (s_inlineSnap[0] && !strcmp(s_reloadSave, s_inlineSnap)) {
        remove(s_inlineSnap);
        s_inlineSnap[0] = 0;
    }
    /* Same for the player's own session once it has been put back. */
    if (s_returnPoint[0] && !strcmp(s_reloadSave, s_returnPoint)) {
        remove(s_returnPoint);
        s_returnPoint[0] = 0;
    }
}

/* `haveSnapshot` for the reload path, which wrote and then loaded the snapshot before
   getting here: re-saving it now would name a file the replay never loads, and the
   state a replay has to reach is the one this run reached from the file it took. */
static int record_begin(const char *path, int haveSnapshot) {
    char buf[ADELINE_MAX_PATH];
    if (s_recording || s_replaying)
        return 0;
    path = rec_resolve(path, buf, sizeof buf, 1);
    s_f = fopen(path, "wb");
    if (!s_f) {
        Console_Print("rec: cannot write %s", path);
        /* With the ask that came in, for the same reason the refusal in Record_Start
           clears it: a start that did not happen must not leave `verbose` behind for the
           next one, which would then record telemetry nobody asked it for. */
        s_teleAsked = 0;
        return 0;
    }
    /* Behind the open, so Record_Path never names a session that does not exist. On the
       mid-session path Record_Start has already set this to the same string, which is
       where the staging savegame took its name from. */
    snprintf(s_recPath, sizeof s_recPath, "%s", path);
    /* What `rec play` with no argument means, when this session made one: the recording
       this run recorded, exactly, rather than the newest file that happens to be in the
       folder. Both answer the same in the ordinary case; this one cannot be wrong about
       it, and the scan can, because a modification time is only accurate to the second
       and two short recordings can share one. */
    snprintf(s_lastRecorded, sizeof s_lastRecorded, "%s", path);

    char mode[REC_HEADER_MAX];
    /* Nothing to snapshot without a scene, and what came out of trying was worse than
       nothing. SaveGame writes NumCube and the load reads it straight back into NewCube
       (SOURCES/SAVEGAME.CPP), so a save written with no cube live is one whose scene is
       -1 -- and the loader does not refuse that, it walks ChangeCube off the end of the
       scene arrays honouring it. Recording from the flag arms after InitGame, which sets
       NumCube = -1 to force the first cube change, so that was every from-boot recording:
       2.7 KB of husk that could only ever crash the run that loaded it.

       `-` rather than a snapshot that cannot be loaded, because the header is what a
       replay decides on, and it already reads `-` as "this session began where a fresh
       boot begins" -- which is what a session with no scene did. The same predicate
       Record_Start uses to route here, so the two cannot disagree about which start
       this is. */
    if (haveSnapshot) {
        s_snapInline = 1;
    } else if (Control_HasLiveScene()) {
        record_write_snapshot(s_snapshot, sizeof s_snapshot);
        s_snapInline = 1;
    } else {
        snprintf(s_snapshot, sizeof s_snapshot, "-");
        s_snapInline = 0;
    }
    /* Not fatal here, unlike the mid-session path above: a from-boot recording reloads
       nothing, so a snapshot it could not write costs it the state it started from and
       not the session. record_write_chunk says so and the header still records that the
       recording claims to carry one, which is what the reader reports finding absent. */
    /* A player quits through the menu, a crash does not quit at all: flush on any exit
       rather than only on `rec stop`. */
    record_arm_atexit();
    /* The header's clock baseline has to be the clock the first recorded frame runs on,
       not the one the frame arrived with. A replay applies it through SetTimerHR, whose
       LockTimer banks the frame's pending delta a line before the assignment throws it
       away, so a baseline sampled ahead of that bank leaves the replay one frame of
       clock behind the recording. Arm the frame clock and let ManageTime settle it.
       On the flag path the pending delta is zero, since the first recorded poll is the
       run's first poll, and this changes nothing. After a mid-session reload it is one
       step, and that step was the whole of a 16 ms drift and a state mismatch at
       tick 1. */
    record_hold_clock(Timer_ClockSource());
    ManageTime();
    /* Telemetry is a diagnostic recording, several megabytes larger, made deliberately
       when a plain one has already said a tick and cannot say a field. Either way of
       asking arms it: --record-telemetry for the whole run, `rec start verbose` for this
       session. Before the header, because the header reports it. */
    s_teleWrite = s_teleAsked || Control_RecordTelemetry();
    s_teleAsked = 0;
    s_teleSaid = 0;
    if (!write_mode_lines(mode, sizeof mode))
        fprintf(stderr, "[rec] header did not fit; the mode lines at the end of it are missing\n");
    fprintf(s_f, "%s %d\n%s", REC_MAGIC, REC_VERSION, mode);
    /* Beside the line that wrote it, not with the other resets below. The header holds
       the device the session started on and this holds what the writer last wrote, so
       the first change record is the first change *after* the header -- and the two are
       the same number only for as long as nothing between them can move the flag.
       Nothing can today; keeping them adjacent is what makes that not need checking. */
    s_prevDevice = LastInputWasKeyboard ? 1 : 0;
    s_prevPresent = present_now();
    {
        /* Their own lines rather than part of the mode block: they are payload a replay
           installs, not a mode a reader compares, and bindings.digest above is the
           comparison. */
        char tab[512];
        /* A refused write means the table did not fit, and a short one parses as a
           different set of bindings rather than as an error, so drop the line
           instead: a replay without it says so and borrows the live tables. */
        if (RecFmt_WriteBindings(tab, sizeof tab, DefKeys, MAX_INPUT_SLOTS,
                                 "bindings.keyboard="))
            fputs(tab, s_f);
        if (RecFmt_WriteBindings(tab, sizeof tab, GamepadKeys, MAX_INPUT_SLOTS,
                                 "bindings.gamepad="))
            fputs(tab, s_f);
    }
    fputc('\n', s_f);

    /* The snapshot goes in before the first record, so a reader meets it where the
       stream would otherwise begin and never has to hunt for it. It is also the only
       order a forward-only writer can produce: a session's opening state is the one
       thing about it that is known before it starts.

       Only when the header said one is coming. A session with no cube has none, and the
       chunk must not be attempted from `-`: the reader takes the header at its word, and
       a failed write here would report a snapshot missing that was never promised. */
    if (s_snapInline)
        record_write_chunk(REC_SNAP_START, s_snapshot);

    memset(s_prevKeys, 0, sizeof s_prevKeys);
    memset(s_prevAnalog, 0, sizeof s_prevAnalog);
    s_prevKey = 0;
    s_menuSample = -1;
    s_prevSrcDelta = 0xFFFFFFFFu;
    s_prevSrc = Timer_ClockSource();
    /* Say so at the moment of recording rather than leaving it to be discovered on
       replay. The step is pinned at the top of Control_Begin, so a run that did not ask
       for it there cannot have it now, and a session simulated on a loose step will not
       replay exactly however faithfully its input was captured. */
    if (!Timer_FixedDtActive())
        Console_Print("rec: warning, the simulation step is not pinned, so this "
                      "recording will not replay exactly. Relaunch with --fixed-dt 16.");

    /* Hold the game to real time for as long as this recording lasts. Asked of the timer
       rather than done here per tick: the clock hands out a step from three places and
       only one of them is the tick, so pacing from this hook left every modal loop --
       fades, menus, dialogue -- taking virtual time for free. */
    Timer_SetFixedDtPaced(1);
    s_polls = s_ticks = s_bytes = s_quietPolls = 0;
    s_bytesTicks = s_maxPollsInTick = s_pollsThisTick = 0;
    s_nCmds = s_cmdRead = 0;
    s_endSaid = 0;
    s_cmdsRecorded = 0;
    s_cmdsReplayed = 0;
    s_prevMt = Timer_ClockSource();
    s_mtCalls = 0;
    s_frameClock = 0;
    s_frameClockValid = 0;
    s_hash32 = getenv("LBA2_REC_HASH32") != NULL;
    {
        const char *e = getenv("LBA2_REC_HASH_EVERY");
        s_hashEvery = e ? atoi(e) : 1;
        if (s_hashEvery < 1)
            s_hashEvery = 1;
    }
    /* Answer the simulation's sample-playing question from the game clock for the whole
       session. Without it a voice's lifetime is the audio device's, which no replay
       reproduces, and AMBIANCE.CPP's `if (!IsSamplePlaying(...))` pan draw comes off the
       one random stream actor behaviour uses. Armed for a host-sampled session too, not
       just a pinned one: a loose recording needs it more, having nothing else holding the
       two ends together. */
    Timer_SetSimAudioClock(1);
    /* Back to this build's field set. A replay lowers it to whatever the file it opened
       declared, and a session that played an old recording and then started a new one
       would otherwise write numeric.digest=2 in the header over hashes computed the old
       way -- a file that lies about itself, and mismatches on tick 0 of its own replay
       forever. */
    Control_SetDigestVersion(CONTROL_DIGEST_VERSION);
    s_recording = 1;
    return 1;
}

int Record_Start(const char *path, int verbose) {
    char buf[ADELINE_MAX_PATH];
    char snap[ADELINE_MAX_PATH];
    char named[ADELINE_MAX_PATH];

    if (s_recording || s_replaying || s_reloadState)
        return 0;

    /* After the refusal above, so a start that was turned away does not leave the ask
       behind for the next one to pick up. */
    s_teleAsked = verbose;

    /* No name means one of ours. Here rather than in the console, because every way of
       asking for a recording arrives through this function and they should all land in
       the same place: the command with no argument, the flag with no value, and the
       button that has no argument to give. */
    if (path == NULL || path[0] == 0) {
        rec_auto_name(named, sizeof named);
        path = named;
    }

    /* From the flag, and from anywhere there is no live scene to snapshot, record where
       we stand. Everything else is a mid-session start, which has no setup unless it
       makes one: write the snapshot, reload it, and let the first recorded frame be the
       first post-load one, so a replay reading this file lands where this run did.
       The marker describes this start, not the run: a session that recorded from the
       flag and then stopped can still start a second, mid-session recording by hand. */
    if (s_recordFromCli || !Control_HasLiveScene()) {
        s_recordFromCli = 0;
        s_reloaded = 0;
        return record_begin(path, 0);
    }

    path = rec_resolve(path, buf, sizeof buf, 1);
    /* Before the snapshot, which is named after it, and before the reload: record_begin
       runs a tick later and the caller reports where it is recording as soon as this
       returns. */
    snprintf(s_recPath, sizeof s_recPath, "%s", path);
    if (!record_write_snapshot(snap, sizeof snap)) {
        /* No reload without a snapshot to reload. Handing the load path a name nothing
           wrote is how a failed save becomes a scene change nobody asked for. */
        Console_Print("rec: cannot write the starting snapshot; not recording");
        s_recPath[0] = 0;
        s_teleAsked = 0;
        return 0;
    }
    snprintf(s_snapshot, sizeof s_snapshot, "%s", snap);
    record_reload_request(snap, path, REC_RELOAD_RECORD);
    Console_Print("rec: reloading %s; recording starts from the post-load state", snap);
    return 1;
}

/* Give the simulation step back, if it was the recorder that took it.
 *
 * A pinned step advances game time by dt per rendered frame rather than by wall clock,
 * and the recorder paces frames to match only while it is recording. So a session that
 * kept the step after `rec stop` ran at whatever rate it rendered at: measured headless,
 * 1.00x real time before a recording and 3.12x after one. On a vsynced 60 Hz window it
 * would read as roughly right and on a 144 Hz one as more than twice too fast, which is
 * the worse failure of the two -- it looks like the game, only wrong.
 *
 * Not for a run given --fixed-dt: there the step belongs to the whole run and to whoever
 * asked for it, and this is only ever putting back what a mid-session `rec start` took. */
static void record_release_step(void) {
    /* The frame clock belongs to the session rather than to the step, and it has to go
       first. While fixed-dt is armed Record_ClockHook returns before ever reading it, so
       a stale one is invisible -- until the step is handed back, and then it pins
       ManageTime at whatever reading the session ended on and game time stops dead.
       Measured on the way to this: 3.12x real time before clearing it, 0.00x after
       handing back the step without. Cleared for every session, armed or not, so the
       two cannot come apart again. */
    s_frameClock = 0;
    s_frameClockValid = 0;
    Timer_SetSimAudioClock(0);
    /* Unconditionally, like the two above and for the same reason: a run given --fixed-dt
       keeps the step after `rec stop` but has no reason to keep being held to real time,
       and leaving it armed would slow a harness run to a crawl with nothing saying why. */
    Timer_SetFixedDtPaced(0);

    if (!s_recArmedDt)
        return;
    s_recArmedDt = 0;
    Timer_DisableFixedDt();
}

/* Put the player back where the playback found them.
 *
 * The same pair `rec start` uses, in the other direction: a snapshot, then a reload. It
 * runs from Record_Stop, so it covers both ways a playback ends -- the replay reaching
 * the end of its stream, and the player stopping it.
 *
 * Not while another reload is in flight. The state machine holds one request, and a
 * playback stopped before its own reload landed is already committed to that load; a
 * second request would replace the first and strand FlagLoadGame, which is the one thing
 * about this path that must not be got wrong. The file is left for the exit cleanup. */
static void record_restore_player(void) {
    if (!s_returnPoint[0] || s_reloadState || s_atExit)
        return;
    record_reload_request(s_returnPoint, "", REC_RELOAD_RESTORE);
    Console_Print("rec: returning to your game");
}

/* The replay's verdict. Said once, from wherever the replay stops rather than from the
   one path that runs out of stream: a recording whose session ended at the console ends
   the replay there too, and a run that reported nothing reads exactly like a run that
   matched. */
/* Every way a replay stops reporting comes through here, and the outcome is an argument
 * with no default so a new one cannot be added without answering which it is.
 *
 * Only REPLAY_END_STREAM prints the verdict. `replay ended ... first hash mismatch -1` is
 * the string a caller greps to mean the replay reproduced, and a run that stopped short can
 * carry a -1 honestly -- it matched every tick it reached -- while not having replayed the
 * session. So the other outcomes print the same figures under a prefix that cannot be read
 * as a verdict: ticks checked, both clock drift figures and the stream drift poll, which are
 * worth having either way because a stop is usually a symptom of a divergence that happened
 * earlier and the drift pair says where to start looking.
 *
 * An enum rather than the prefix string it used to take, on the pattern #650 used for digest
 * membership: make the question a required argument at the point the decision is made, and
 * the compiler asks it instead of a comment asking the next author to remember. Before this
 * the rule lived only in the paragraph above, and any new exit path calling the end reporter
 * got the pass-shaped line for free. */
typedef enum {
    REPLAY_END_STREAM,   /* the recording ran out: the run did what it was asked */
    REPLAY_END_STALL,    /* waiting on input the recording does not contain */
    REPLAY_END_MENU,     /* the recording opened a menu; MainLoop returned under the harness */
    REPLAY_END_UNCOVERED /* the stream ended over too little of the file to answer from */
} T_ReplayEnd;

/* A switch rather than the ternary this replaced. `how == REPLAY_END_STALL ? "stall" : "menu"`
   is correct for two outcomes and silently mislabels every one added after -- the fourth
   value printed "at the menu:" with nothing from the compiler to say so. */
static const char *replay_end_name(T_ReplayEnd how) {
    switch (how) {
    case REPLAY_END_STALL:
        return "stall";
    case REPLAY_END_MENU:
        return "menu";
    case REPLAY_END_UNCOVERED:
        return "short stream";
    case REPLAY_END_STREAM:
        break;
    }
    return "end";
}

/* Did the run get through enough of the recording to be entitled to the verdict?
 *
 * Two limbs, one rule: do not print the success string without evidence that the session
 * was replayed.
 *
 * Nothing checked is never a verdict, whatever the extent says. That is the mistyped
 * --replay path, which boots, replays nothing and exits 0, and the torn recording whose
 * start snapshot is refused: measured, `replay ended at poll 0: 0 ticks checked, first
 * hash mismatch -1` -- the success string over no evidence at all.
 *
 * Otherwise compare against what the file holds. `s_extentTicks` is a structural
 * UNDERCOUNT, not a noisy estimate: it is the tick stamped on the last sync marker in the
 * trailing 64KB, so the ticks after that marker are uncounted and a healthy replay always
 * checks MORE than the file "holds". Measured over seven clean runs across two formats,
 * the ratio runs 1.006 to 1.472 -- the wide end is a legacy-format file whose markers are
 * sparser. So 1.0 is a floor for healthy runs rather than the middle of a spread, and half
 * is a wide margin below a floor rather than a tolerance around a mean: it clears the
 * tightest healthy run by 2x and the one observed real failure (877 held, 51 checked) by
 * 8.6x. Deliberately loose. Too tight turns green fixtures red, which gets the check
 * reverted; too loose misses some short runs, which is where the tree already is.
 *
 * A missing extent with ticks checked is not judged. The scan can come back empty on a
 * file this has no quarrel with, and inventing a failure from a denominator that was never
 * read would be the same error in the other direction. */
static int replay_covered_the_file(void) {
    if (s_ticksChecked <= 0)
        return 0;
    if (s_extentTicks < 0)
        return 1;
    return s_ticksChecked >= s_extentTicks / 2;
}

/* The split's verdict, beside the combined one rather than inside it: the `replay ended`
   line is parsed by the fixtures, and the combined hash is still what passes or fails a
   replay. Worded so it never says "ticks checked": the torn-recording arms take that
   count from whichever line carries it, nor "is format", which is how they spot a
   refused file. A file before REC_SPLIT_COMPARED_FROM says so instead of reporting -1
   over nothing. */
static void replay_report_split(void) {
    if (s_recVersion < REC_SPLIT_COMPARED_FROM) {
        fprintf(stderr, "[rec] world/view: none in this recording (format %d, they start at %d)\n",
                s_recVersion, REC_SPLIT_COMPARED_FROM);
        return;
    }
    fprintf(stderr,
            "[rec] world/view: compared on %ld ticks, first world mismatch %ld, first view "
            "mismatch %ld\n",
            s_splitChecked, s_worldMismatchTick, s_viewMismatchTick);
}

static void replay_report(T_ReplayEnd how) {
    /* The stream running out is how a healthy replay ends and how a truncated one ends, so
       the call site cannot tell them apart -- it knows the stream stopped, not whether the
       run got through the session. Coverage is what separates them, and it is asked here,
       once, so both paths that report a stream end are covered by it. */
    if (how == REPLAY_END_STREAM && !replay_covered_the_file())
        how = REPLAY_END_UNCOVERED;

    if (how == REPLAY_END_UNCOVERED) {
        if (s_endSaid)
            return;
        s_endSaid = 1;
        /* Both figures, so the reader sees why the verdict was withheld rather than being
           told that it was. "%ld ticks checked" is kept verbatim: the torn-recording arms
           parse the count out of whatever line carries it. */
        if (s_extentTicks >= 0)
            fprintf(stderr,
                    "[rec] replay covered only part of the recording: %ld ticks checked of about "
                    "%ld held, clock drift max %ld ms first at tick %ld, stream drift first at "
                    "poll %ld\n",
                    s_ticksChecked, s_extentTicks, s_refDriftMax, s_refDriftFirstTick,
                    s_syncDriftPoll);
        else
            fprintf(stderr,
                    "[rec] replay has nothing to be judged on: %ld ticks checked, and the file "
                    "holds no extent to compare against, clock drift max %ld ms first at tick "
                    "%ld, stream drift first at poll %ld\n",
                    s_ticksChecked, s_refDriftMax, s_refDriftFirstTick, s_syncDriftPoll);
        return;
    }

    if (how != REPLAY_END_STREAM) {
        fprintf(stderr,
                "[rec] at the %s: %ld ticks checked, clock drift max %ld ms first at tick %ld, "
                "stream drift first at poll %ld\n",
                replay_end_name(how), s_ticksChecked, s_refDriftMax,
                s_refDriftFirstTick, s_syncDriftPoll);
        replay_report_split();
        return;
    }
    if (s_endSaid)
        return;
    s_endSaid = 1;
    fprintf(stderr,
            "[rec] replay ended at poll %ld: %ld ticks checked, first hash mismatch %ld, "
            "clock drift max %ld ms first at tick %ld, stream drift first at poll %ld, "
            "longest stale run %ld\n",
            s_polls, s_ticksChecked, s_hashMismatchTick, s_refDriftMax, s_refDriftFirstTick,
            s_syncDriftPoll, s_stalePeak);
    replay_report_split();
}

int Record_Stop(void) {
    int wasRecording = s_recording;
    char endPath[ADELINE_MAX_PATH];

    /* Stopped between asking for the reload and the session beginning. Nothing is
       recording yet, and the file for the record half is not even open, so the early
       return below would leave the request armed to start a session nobody wants. */
    if (s_reloadState || s_beginAtPoll) {
        if (s_reloadState == 2)
            s_reloadAbort = 1; /* already issued: let it land, then drop it */
        else
            s_reloadState = 0;
        s_beginAtPoll = 0;
        if (!s_f) {
            record_release_step();
            return 1;
        }
    }

    if (!s_f) {
        record_release_step();
        return 0;
    }

    /* The verdict, before the flags below drop it. Every way out of a replay comes
       through here -- the stream running out, a `rec stop`, a command in the recording
       that ends the run, and the atexit handler for the tick budget -- and the one that
       reports is the one the run happened to take.

       Except behind a stall. The line below reads `first hash mismatch -1` on a run that
       never diverged, and that is what a caller greps for to mean the replay reproduced:
       printing it after a stall would put a pass-shaped line on a run that ended by giving
       up. The figures it carries beyond the stall's own four are still worth having, so
       they go out under a prefix that cannot be read as a verdict. */
    if (s_replaying) {
        /* Two ways to end without having replayed the recording, and neither may print the
           verdict. `replay ended ... first hash mismatch -1` is what a caller greps to mean
           the replay reproduced, and a run that stopped short can carry a -1 honestly -- it
           matched every tick it got to -- while not having replayed the session. The stall
           taught this once; the menu is the second instance and the same answer applies. */
        if (s_staleReported)
            replay_report(REPLAY_END_STALL);
        else if (Control_ReplayCutShort())
            replay_report(REPLAY_END_MENU);
        else
            replay_report(REPLAY_END_STREAM);
    }

    /* A second snapshot where the recording ends, on the same mechanics as the one at
       the start. The per-tick hash says which tick a replay stopped matching; this says
       what it ended up with, in fields rather than in a digest, and it is the thing a
       replay's final state can be diffed against directly.
     *
     * Only while a scene is live, and only for a recording: a run that ended in a crash
     * leaves no end snapshot, which is the correct outcome rather than a gap to paper
     * over. Its absence says the session did not finish, which is exactly what a crash
     * repro wants to record.
     *
     * Ahead of the close, because the snapshot goes into the file the close is closing.
     * Writing the save is ordinary engine work -- SaveGame opens its own handle -- so it
     * does not touch the stream that is still open here. The stream is flushed first all the same: this runs from
     * atexit as well as from `rec stop`, and it puts a scene serialisation between the
     * last poll written and the close that would otherwise have committed it. */
    if (wasRecording && Control_HasLiveScene()) {
        fflush(s_f);
        if (record_write_snapshot(endPath, sizeof endPath))
            record_write_chunk(REC_SNAP_END, endPath);
    }

    fclose(s_f);
    s_f = NULL;
    s_recording = 0;
    s_replaying = 0;
    MenuInput_SetReplaySample(-1);
    /* With the session, not with the run: the next `rec start` decides for itself, and a
       header written from outside a session should not still be reporting this one's. */
    s_teleWrite = 0;
    s_snapInline = 0;
    s_recPath[0] = 0;
    bindings_restore();
    /* The device the player was on before the replay borrowed the slot. Without this a
       replay leaves the recording's answer behind and the save menu offers whichever
       branch the file ended on -- measured: a recording ending on a keyboard leaves the
       flag set 139 ticks after the stream ran out. Self-correcting on the next real
       key or click, which is why it is untidiness rather than a defect, but `rec play`
       says it puts your game back. */
    if (s_deviceSaved >= 0) {
        LastInputWasKeyboard = s_deviceSaved;
        s_deviceSaved = -1;
    }
    Joystick_SetReplayPresence(-1);
    Mouse_SetReplayPresence(-1);
    Control_RestoreUncarried();
    Control_RestoreSettings();
    record_release_step();
    record_restore_player();
    return 1;
}

static void record_poll(void) {
    U8 flags = 0;
    U16 changed[TABKEYS_NUM_KEYS];
    U8 keys[TABKEYS_NUM_KEYS];
    U16 nchg = 0;
    U16 i;
    U32 src = Timer_ClockSource();
    U32 delta = src - s_prevSrc;
    S32 mute;
    S32 key;
    U32 menuSample = MenuInput_Capture(Console_InputIsolated(),
                                       (U32)Console_GetToggleScancode());
    record_hold_clock(src);

    /* Record what gameplay is about to be given, which is nothing while the console is
       open: SOURCES/INPUT.CPP clears keys, pad and mouse so typing cannot drive the hero.
       This hook samples upstream of that, so without the mute a recording carries the
       keystrokes of whatever was typed at the console, and a replay -- which has no
       console open to swallow them -- presses them into the game. Measured on a real
       session: typing `exit` and Return went into the file as scancodes 8, 12, 23, 27 and
       40, two of them bound to actions in that player's own config. The Return outlives the
       console, held a moment after the command it ran closed it, and is left out too. */
    mute = Console_IsOpen();
    key = GameKeys(keys);

    for (i = 0; i < TABKEYS_NUM_KEYS; i++) {
        if (keys[i] != s_prevKeys[i]) {
            changed[nchg++] = i;
        }
    }
    if (nchg)
        flags |= 0x01;
    if (key != s_prevKey)
        flags |= 0x02;

    S16 rsx = 0, rsy = 0;
    JoystickGetRightStick(&rsx, &rsy);
    U32 padFirst = JoystickFirstPressedScancode();
    S32 mdx, mdy, click = Click;
    /* The motion ManageMouse has yet to deliver, not the motion it delivered last time.
       This hook runs after ManageEvents has pumped the frame's events and before the
       camera's ManageMouse drains them, so MouseXDep here is still the previous frame's:
       capturing it records every mouse movement one poll late, and a replay orbits a
       frame behind the session it is reproducing. */
    PeekMouseMotion(&mdx, &mdy);
    if (mute) {
        rsx = rsy = 0;
        padFirst = 0;
        mdx = mdy = click = 0;
    }
    {
        /* Written when the block CHANGES, not when it is non-zero. A value that is merely
           constant then costs one block instead of one per poll: a contributed 30 minute
           session carried an unchanging mouse delta on 4,472,955 of its 4,473,043 polls,
           89.5 MB of a 96.7 MB file, which this takes to 20 bytes. Input that actually
           varies still writes every poll, because a varying tuple differs every time.

           It is also the rule the rest of this record already follows: the key table
           writes the keys that changed and `key` is written only when it differs. The
           analog block was the last group keyed on content rather than on change. */
        const S32 now[6] = {rsx, rsy, (S32)padFirst, mdx, mdy, click};
        if (memcmp(now, s_prevAnalog, sizeof now) != 0) {
            flags |= 0x04;
            memcpy(s_prevAnalog, now, sizeof now);
        }
    }
    if (delta != s_prevSrcDelta)
        flags |= 0x08;
    if ((S32)menuSample != s_menuSample)
        flags |= 0x10;

    /* Ahead of the poll's own flags byte, so the reader steps over it and has it in
       hand for the poll it belongs to.

       Not muted with the rest of the sample, unlike every value above. The mute exists
       so a replay does not press what was typed at the console into the game; this
       reaches no gameplay at all, and "the player is at a keyboard" is as true of a line
       typed at the console as of one typed at the save menu. Muting it would drop the
       flip on the session most likely to have one. */
    {
        S32 dev = LastInputWasKeyboard ? 1 : 0;
        if (dev != s_prevDevice) {
            s_prevDevice = dev;
            put8(REC_DEVICE);
            put8((U8)dev);
        }
        /* And what is connected, unmuted for the same reason. */
        dev = present_now();
        if (dev != s_prevPresent) {
            s_prevPresent = dev;
            put8(REC_PRESENT);
            put8((U8)dev);
        }
    }

    put8(flags);
    if (flags & 0x01) {
        put8((U8)(nchg > 255 ? 255 : nchg));
        /* The prototype never sees more than 255 changes in one poll; a real format
           would need an escape. Reported rather than silently truncated. */
        if (nchg > 255)
            fprintf(stderr, "[rec] warning: %u key changes in one poll, truncated\n", nchg);
        for (i = 0; i < nchg && i < 255; i++) {
            put16(changed[i]);
            put8(keys[changed[i]]);
        }
    }
    if (flags & 0x02)
        put32((U32)key);
    if (flags & 0x04) {
        put16((U16)rsx);
        put16((U16)rsy);
        put32(padFirst);
        put32((U32)mdx);
        put32((U32)mdy);
        put32((U32)click);
    }
    if (flags & 0x08)
        put32(delta);
    if (flags & 0x10)
        put8((U8)menuSample);
    s_menuSample = (S32)menuSample;

    if (flags == 0)
        s_quietPolls++;

    memcpy(s_prevKeys, keys, sizeof s_prevKeys);
    s_prevKey = key;
    s_prevSrcDelta = delta;
    s_prevSrc = src;
    s_polls++;
    s_pollsThisTick++;

    if ((s_polls % REC_SYNC_EVERY) == 0) {
        put8(REC_SYNC);
        put32(REC_SYNC_MAGIC);
        put32((U32)s_polls);
        put32((U32)s_ticks);
    }
}

/* ---- replay --------------------------------------------------------------- */

/* Scan forward for the next sync marker and pick the stream up there. Only reached
   when the reader has already lost its place, so losing whatever lies between is the
   point rather than a cost. */
/* How much the file holds, read off the last sync marker rather than by scanning the
   whole stream. Printed when a replay starts, because otherwise the only way to size
   `--tick` is to guess: guess low and the run ends before the stream does, which prints
   no summary and reads exactly like a pass, and guess high and it is minutes of waiting
   to find that out. */
/* Is `line` present in `hay` as a whole line? `strstr` alone says yes for
   `setup.cube=1` inside `setup.cube=12`, and reports a genuine mode difference as
   matching -- exactly the wrong way round for a check whose job is to warn. */
static int line_present(const char *hay, const char *line) {
    size_t len = strlen(line);
    const char *p = hay;

    if (len == 0)
        return 1;
    while ((p = strstr(p, line)) != NULL) {
        int startsLine = (p == hay) || (p[-1] == '\n');
        char after = p[len];
        if (startsLine && (after == 0 || after == '\n'))
            return 1;
        p += len;
    }
    return 0;
}

/* Lines whose difference is not a warning. Everything else in the header describes
   something a replay depends on, so the default is to report it. */
static int mode_line_ignored(const char *line) {
    static const char *const skip[] = {
        "clock.timer_ref_hr=", /* the recorded baseline: restored, not matched */
        "clock.sim_carry=",    /* the sub-step carry: restored with it */
        "clock.rng_seed=",     /* the boot scene load's seed: installed, not matched */
        /* When the step was armed, which is provenance and not a contract. Measured: a
           session that armed part-way through its own run replays clean against one that
           armed before its first tick, same 598 ticks, first hash mismatch -1, no drift.
           So a difference here predicts nothing on its own and reporting it would spend
           "this replay may not reproduce" on runs that do. What it is for is the reader:
           it says a window exists between the load and the arming that the two runs spent
           in different clock regimes, which matters only to something that writes into
           that window, and it is what a replay would need to arm the way the recording
           did. */
        "mode.step_armed_tick=",
        "setup.snapshot=", /* the file it started from, named per recording */
        "setup.reloaded=", /* how it started, which the reader acts on rather than matches */
        "setup.reload_clock=",
        "bindings.keyboard=", /* payload a replay installs; bindings.digest is the comparison */
        "bindings.gamepad=",
        "bindings.context=", /* remapping mode, poll context and release latch are borrowed */
        /* The globals no savegame carries. Payload a replay installs, on the same
           footing as the binding tables: the digest is what compares them, and
           reporting the difference here would name as a mode mismatch the very thing
           the install exists to remove. */
        "state.dial_obj=",
        "state.choice=",
        "state.choices=",
        "state.fade=",
        "state.blackpal=",
        "state.camera=",
        "mode.verbose=", /* telemetry is diagnosis, and does not reach the simulation */
        /* Provenance, not contract. A cross-platform replay is the point, so this line
           differing is the expected case; the `numeric.` lines are what decide whether
           the two platforms compute the same game. */
        "build.platform=",
        /* The device the player was last on: installed like the seed above, and a live
           run differs from the recording here whenever the operator has touched
           anything -- which is every run that started its replay by typing at the
           console. */
        "input.keyboard=",
        "input.present=", /* installed too: what is connected here is the machine's */
        "input.menu_suppressed=",
    };
    S32 i;

    for (i = 0; i < (S32)(sizeof skip / sizeof skip[0]); i++) {
        if (!strncmp(line, skip[i], strlen(skip[i])))
            return 1;
    }
    return 0;
}

/* What this run does not match about the recording, said at the point the replay
   starts rather than left to be discovered as a divergence a thousand ticks later.
   `rec info` answers the same question on demand; this is the same comparison for
   somebody who never thought to ask it, which is the common case: the settings a
   session was played under are not part of the save, and a config edited between the
   recording and the replay reads as the simulation diverging. */
static void replay_report_mode(void) {
    char live[REC_HEADER_MAX];
    char hdr[REC_HEADER_MAX];
    char *p, *nl;
    S32 diffs = 0;
    S32 undeclared = 0;

    /* Said rather than returned quietly. This is the run's whole account of what it does
       not match, so skipping it looks exactly like a run with nothing to report. */
    if (!write_mode_lines(live, sizeof live)) {
        fprintf(stderr, "[rec] this run's header did not fit, so nothing was compared "
                        "against the recording's\n");
        return;
    }
    snprintf(hdr, sizeof hdr, "%s", s_headerBuf);

    for (p = hdr; (nl = strchr(p, '\n')) != NULL; p = nl + 1) {
        char key[64];
        char mine[128];
        const char *eq;
        size_t klen;

        *nl = 0;
        /* The magic line has no `=`, and neither would anything else that is not a
           field; there is nothing to compare it against. */
        eq = strchr(p, '=');
        if (eq == NULL || mode_line_ignored(p) || line_present(live, p))
            continue;

        /* Name what this run has instead, so the line is a comparison rather than an
           accusation the reader has to go and check. */
        klen = (size_t)(eq - p) + 1;
        if (klen >= sizeof key) {
            snprintf(mine, sizeof mine, "?");
        } else {
            memcpy(key, p, klen);
            key[klen] = 0;
            if (!RecFmt_ReadStr(live, key, mine, sizeof mine))
                snprintf(mine, sizeof mine, "absent");
        }
        fprintf(stderr, "[rec] mode differs: %s (this run: %s)\n", p, mine);
        diffs++;
    }

    /* And the same comparison the other way. The walk above reports lines the recording
       carries that this run does not match, which cannot report a key the recording does
       not have at all: an older file simply has no line to walk. That is the direction an
       old recording meets a new build in, and it is the one the versioning note at the top
       of this file leans on when it rules that a change to what the engine computes is
       reported by the header rather than refused by a version. Left one-directional, a
       recording made before a trait existed replays straight into the divergence with
       nothing said about why.

       Measured on the fixtures in tests/automation/recordings: legacy-v10 (format 10) and
       both combo files (format 12) carry no `numeric.digest`; legacy-v10 also predates
       `mode.audio` and many of the `settings.` lines, which are written from the settings
       tables (CONTROL.CPP) rather than from write_mode_lines below, so how many grows with
       the tables. Before this, replaying any of them announced only `engine`.

       The recorded header is rebuilt because the loop above consumed it: it terminates
       each line in place to compare it, so what is left is the first line and a run of
       trailing NULs. */
    snprintf(hdr, sizeof hdr, "%s", s_headerBuf);

    for (p = live; (nl = strchr(p, '\n')) != NULL; p = nl + 1) {
        char key[64];
        char theirs[128];
        const char *eq;
        size_t klen;

        *nl = 0;
        eq = strchr(p, '=');
        if (eq == NULL || mode_line_ignored(p))
            continue;

        klen = (size_t)(eq - p) + 1;
        if (klen >= sizeof key)
            continue;
        memcpy(key, p, klen);
        key[klen] = 0;

        /* Absence is the only thing this direction adds. A key the recording carries has
           already been compared above, whatever the two sides said about it. */
        if (RecFmt_ReadStr(hdr, key, theirs, sizeof theirs))
            continue;

        /* Its own prefix, deliberately not `mode differs`. The two are different claims:
           a mismatch says the recording declared something this run contradicts, and is
           evidence about reproduction. An absence says only that the recording predates
           the trait, so this run cannot check that dimension -- which predicts nothing.
           Folding them together would spend the warning below on files that reproduce
           perfectly well, and the arm at tests/automation/test_record_replay.sh:556
           exists because someone already met a mode warning that cried wolf on a clean
           replay. Keeping the prefixes apart also leaves that arm, and the three that
           match `mode differs:` positively, reading exactly what they read before. */
        /* Without the trailing `=`: the key is a name here, not half a comparison. */
        fprintf(stderr, "[rec] mode undeclared: %.*s (this run: %s)\n", (int)(klen - 1), key, p);
        undeclared++;
    }

    if (diffs)
        fprintf(stderr, "[rec] %d mode line(s) differ; this replay may not reproduce\n",
                (int)diffs);
    if (undeclared)
        fprintf(stderr, "[rec] %d header trait(s) this recording predates; those were not "
                        "checked\n",
                (int)undeclared);
}

static void report_extent(void) {
    long here = ftell(s_f);
    long end, from, n, i;
    unsigned char *buf;
    long bestPoll = -1, bestTick = -1;

    if (fseek(s_f, 0, SEEK_END) != 0)
        return;
    end = ftell(s_f);

    /* Stop short of the end snapshot, if there is one. A savegame is arbitrary bytes
       and the marker this scans for is five of them, so leaving it in range would
       eventually let a snapshot spell out a sync marker and report an extent from
       whatever numbers followed it. The trailer is what makes that avoidable: its
       length sits behind the payload, so the chunk can be found from the end of the
       file without parsing forward through the stream. */
    {
        U8 tail[REC_CHUNK_TAIL];
        U32 len = 0;
        /* REC_SNAP_MAX before the cast, because `long` is 32 bits on Windows and a
           length above 2^31 out of a damaged file would turn into a negative offset and
           push `end` past EOF. Every other chunk read here bounds the length the same
           way; this one is reached from the end of the file rather than from a head, so
           it has no opcode in front of it to disagree with first. */
        if (end > (long)sizeof tail && fseek(s_f, end - (long)sizeof tail, SEEK_SET) == 0 &&
            fread(tail, 1, sizeof tail, s_f) == sizeof tail &&
            RecFmt_ReadChunkTailLen(tail, sizeof tail, &len) && len <= REC_SNAP_MAX) {
            long at = end - (long)sizeof tail - (long)len - REC_CHUNK_HEAD;
            U8 op = 0;
            /* And the head has to be where the tail says it is, so a stream that
               happens to end in the magic does not move the scan. */
            if (at > 0 && fseek(s_f, at, SEEK_SET) == 0 && fread(&op, 1, 1, s_f) == 1 &&
                op == REC_SNAP_END)
                end = at;
        }
    }

    from = (end > 65536) ? end - 65536 : 0;
    n = end - from;
    if (n < 13) {
        fseek(s_f, here, SEEK_SET);
        return;
    }

    buf = (unsigned char *)malloc((size_t)n);
    if (buf == NULL) {
        fseek(s_f, here, SEEK_SET);
        return;
    }
    fseek(s_f, from, SEEK_SET);
    n = (long)fread(buf, 1, (size_t)n, s_f);

    /* Last marker wins, so walk forward and keep overwriting. */
    for (i = 0; i + 12 < n; i++) {
        U32 magic;
        if (buf[i] != REC_SYNC)
            continue;
        magic = (U32)buf[i + 1] | ((U32)buf[i + 2] << 8) | ((U32)buf[i + 3] << 16) |
                ((U32)buf[i + 4] << 24);
        if (magic != REC_SYNC_MAGIC)
            continue;
        bestPoll = (long)((U32)buf[i + 5] | ((U32)buf[i + 6] << 8) | ((U32)buf[i + 7] << 16) |
                          ((U32)buf[i + 8] << 24));
        bestTick = (long)((U32)buf[i + 9] | ((U32)buf[i + 10] << 8) | ((U32)buf[i + 11] << 16) |
                          ((U32)buf[i + 12] << 24));
    }
    free(buf);
    fseek(s_f, here, SEEK_SET);

    s_extentTicks = bestTick;
    if (bestTick >= 0)
        fprintf(stderr, "[rec] holds about %ld ticks over %ld polls; give --tick more than that\n",
                bestTick, bestPoll);
}

static int replay_resync(void) {
    U32 magic, poll, tick;
    U8 b;
    while (get8(&b)) {
        if (b != REC_SYNC)
            continue;
        {
            long pos = ftell(s_f);
            if (!get32(&magic))
                return 0;
            if (magic != REC_SYNC_MAGIC) {
                fseek(s_f, pos, SEEK_SET);
                continue;
            }
        }
        if (!get32(&poll) || !get32(&tick))
            return 0;
        fprintf(stderr, "[rec] resynced at the marker for poll %u, tick %u\n",
                (unsigned)poll, (unsigned)tick);
        s_polls = (long)poll;
        s_ticks = (long)tick;
        return 1;
    }
    return 0;
}

/* How many fields this file's keyframe carries. Versions 9 to 11 wrote no count and
   always 23; 12 writes one, so a field can be added to the keyframe from here on without
   changing what a reader has to know. Consumes the count when the file has one, so the
   caller is left positioned on the first field either way. */
static int replay_keyframe_count(S32 *out) {
    U16 n;
    if (s_recVersion < 12) {
        *out = REC_KF_LEGACY_FIELDS;
        return 1;
    }
    if (!get16(&n))
        return 0;
    /* Whatever it says, including more than this build has names or room for. A count is
       how many values follow, not how many are wanted, and a reader that takes fewer
       leaves the rest to be read as the next record. */
    *out = (S32)n;
    return 1;
}

/* Step over a sync marker and check what it says. Both readers need this: a marker
   lands between a poll and the tick record that follows it, so whichever reads next
   meets it first. */
static int replay_take_sync(U8 *flags) {
    U32 magic, poll, tick;
    while (*flags == REC_SYNC) {
        if (!get32(&magic) || magic != REC_SYNC_MAGIC)
            return 0;
        if (!get32(&poll) || !get32(&tick))
            return 0;
        if ((long)poll != s_polls || (long)tick != s_ticks) {
            if (s_syncDriftPoll < 0) {
                s_syncDriftPoll = s_polls;
                fprintf(stderr,
                        "[rec] stream drifted: this run is at poll %ld tick %ld, the "
                        "recording was at poll %u tick %u\n",
                        s_polls, s_ticks, (unsigned)poll, (unsigned)tick);
            }
            s_polls = (long)poll;
            s_ticks = (long)tick;
        }
        if (!get8(flags))
            return 0;
    }
    return 1;
}

/* Put the state the file last described back over whatever UpdateKeyboardState just
   read from the host. Every consumer downstream of the funnel reads these and cannot
   tell they were replayed.
 *
 * Called on the paths that return without decoding a poll record too. Those frames
 * still run: skipping the injection leaves the live keyboard in place, so a replay
 * silently takes the operator's input for a frame, which is the one thing a replay must
 * never do. They do not advance s_polls, because no poll was consumed from the file. */
static void replay_inject(void) {
    memcpy(TabKeys, s_prevKeys, sizeof s_prevKeys);
    MenuInput_SetReplaySample(s_menuSample);
    if (s_menuSample >= 0) // which button confirmed on this poll, before it is folded
        Bindings_SetEastConfirms(MenuInput_EastConfirms());
    Key = s_prevKey;
    Joystick_SetReplayState(s_padFirst, s_rsx, s_rsy);
    /* Restoring the axes is only half of it: the analog camera asks whether a pad is
       there before it reads them, so a pad session replayed on a machine with none puts
       the values back into a run that never looks. From format 18 the file says whether
       one was there, which the menu's rows ask too. An older one does not, and its pad is
       taken from the axes: the camera does nothing with a centred stick, so for it a poll
       that carries no deflection and a poll with no pad behind it are the same poll. */
    Joystick_SetVirtualPad(s_rsx != 0 || s_rsy != 0);
    if (s_present >= 0) {
        Joystick_SetReplayPresence(s_present & REC_PRESENT_PAD ? 1 : 0);
        Mouse_SetReplayPresence(s_present & REC_PRESENT_MOUSE ? 1 : 0);
    }
    /* Where a motion event would have put it, so ManageMouse drains it on this frame's
       own schedule. Overwrites rather than adds: a mouse moved over the window during a
       replay must not reach the game. */
    SetMouseMotion(s_mdx, s_mdy);
    Click = s_click;
    /* Re-applied every poll like the rest, and for the reason this function exists: a
       key pressed at the machine running the replay still reaches the SDL event loop and
       still sets this, so a value applied once at the header would be the operator's a
       frame later. It decides which branch the save menu takes, so that is a replay
       writing a differently named file depending on whether anyone touched the
       keyboard while it ran. */
    if (s_device >= 0)
        LastInputWasKeyboard = s_device;
}

/* One poll that handed back the previous poll's input instead of reading the file.
   Kept as a run rather than a total: what distinguishes a deadlock from a rate
   difference is that the run never ends. */
static void replay_note_stale(void) {
    s_stalePolls++;
    if (s_stalePolls > s_stalePeak)
        s_stalePeak = s_stalePolls;
}

/* Read every command sitting at this point in the stream and hold it, leaving the file
   on the first record that is not one -- so a caller that finds none has not moved.
   Reading and running are two different points in the frame: the writer put a command
   where it ran, and the reader meets it wherever the record before it left off, which
   is not the same place. The two drains below run what this stages, each from the point
   in the frame the recording ran it from. */
static void replay_stage_commands(void) {
    for (;;) {
        long back = ftell(s_f);
        U8 flags;
        U32 tick;
        U16 n, j;
        char line[sizeof s_cmds[0].line];

        if (!get8(&flags) || !replay_take_sync(&flags)) {
            fseek(s_f, back, SEEK_SET);
            return;
        }
        /* Whatever take_sync stopped on begins one byte back. Markers are stepped over
           for good rather than put back with the record: each carries the poll and tick
           the recording was on, and reading one twice is taking the same drift check
           twice. */
        back = ftell(s_f) - 1;
        if (flags != 0x40) {
            fseek(s_f, back, SEEK_SET);
            return;
        }
        if (!get32(&tick) || !get16(&n))
            return;
        for (j = 0; j < n; j++) {
            U8 c;
            if (!get8(&c))
                return;
            if ((size_t)(j + 1) < sizeof line)
                line[j] = (char)c;
        }
        line[((size_t)(n + 1) < sizeof line) ? n : sizeof line - 1] = 0;
        if (s_nCmds < REC_CMD_MAX) {
            s_cmds[s_nCmds].tick = tick;
            snprintf(s_cmds[s_nCmds].line, sizeof s_cmds[s_nCmds].line, "%s", line);
            s_nCmds++;
        }
    }
}

/* Run what is staged, in the order the session ran it. Taken one at a time off the read
   cursor rather than over a count read up front: a command can open a modal whose inner
   loop polls, and that poll stages and runs the next command before this call returns.
   Advancing the cursor before the call is what stops a nested drain running the same
   line twice, and the queue is only emptied by the outermost one. */
static void replay_run_staged(void) {
    s_cmdDepth++;
    /* `s_replaying` per line rather than once: a command can poll, that poll can find the
       replay stalled, and the stall tears the session down from under this loop. The rest
       of the queue belongs to a replay that is no longer running. */
    while (s_replaying && s_cmdRead < s_nCmds) {
        const char *line = s_cmds[s_cmdRead].line;
        s_cmdRead++;
        s_cmdsReplayed++;
        Console_Execute(line);
    }
    if (--s_cmdDepth == 0)
        s_nCmds = s_cmdRead = 0;
}

static int replay_poll(void) {
    U8 flags;
    long atFlags = ftell(s_f);
    long stepped = -1;

    if (!get8(&flags)) {
        s_eof = 1;
        return 0;
    }
    /* The end snapshot is the end of the stream. Reached here rather than at EOF for a
       session that stopped cleanly, and it means the same thing: the recording has run
       out of input. The chunk itself is not read -- nothing in a replay consumes the
       state the session finished at, and a reader that wants it works backwards from
       the end of the file. */
    if (flags == REC_SNAP_END) {
        s_eof = 1;
        return 0;
    }
    if (flags > 0x1F && flags != REC_SYNC && flags != REC_KEY && flags != REC_TELE &&
        flags != REC_DEVICE && flags != REC_PRESENT && flags != REC_SPLIT && flags != 0x40 && flags != REC_SNAP_START &&
        !(flags & 0x80)) {
        if (!replay_resync()) {
            s_eof = 1;
            return 0;
        }
        replay_inject();
        return 1;
    }
    if (!replay_take_sync(&flags)) {
        s_eof = 1;
        return 0;
    }

    /* Records that are not a poll can sit anywhere between two polls, so step over each
       and take the next record as this poll rather than reading one as input.
       A keyframe and its telemetry follow a tick record and the tick path reads them
       there; a command is written where it was issued, which for the harness is just
       after the tick record and for anything typed at the console is in the middle of a
       poll run, because the console executes from the input path. Treating that as the
       stream being out of step ended a replay on the first command the player typed. */
    for (;;) {
        if (flags == REC_KEY) {
            U32 kt, kv;
            S32 n, k;
            if (!get32(&kt) || !replay_keyframe_count(&n))
                return 0;
            for (k = 0; k < n; k++) {
                if (!get32(&kv))
                    return 0;
            }
        } else if (flags == REC_TELE) {
            U32 tt, tv;
            U16 tn, k;
            if (!get32(&tt) || !get16(&tn))
                return 0;
            for (k = 0; k < tn; k++) {
                if (!get32(&tv))
                    return 0;
            }
        } else if (flags == REC_DEVICE) {
            U8 d;
            if (!get8(&d))
                return 0;
            s_device = d ? 1 : 0;
        } else if (flags == REC_PRESENT) {
            U8 d;
            if (!get8(&d))
                return 0;
            s_present = d;
        } else if (flags == REC_SPLIT) {
            /* The tick path reads it behind its tick record; met here only after a
               resync or a stale poll, where its tick has gone by. */
            U32 st;
            unsigned long long sw, sv;
            if (!get32(&st) || !get64(&sw) || !get64(&sv))
                return 0;
        } else if (flags == REC_SNAP_START) {
            /* Not where one is written, and stepped over rather than resynced past all
               the same: the length is right there, so skipping it costs nothing and
               keeps a reader that meets an unexpected chunk on the stream instead of
               hunting for the next sync marker 64 polls later. */
            U32 len = 0;
            if (!get32(&len) || len > REC_SNAP_MAX ||
                fseek(s_f, (long)len + REC_CHUNK_TAIL, SEEK_CUR) != 0) {
                s_eof = 1;
                return 0;
            }
        } else if (flags == 0x40) {
            /* Held rather than run here: this reader is part-way through finding this
               poll's record, and executing a command from inside it re-enters it. The
               tail of the poll runs what this holds, which is the nearest point in the
               frame to where the session issued it. */
            U32 ct;
            U16 n, j;
            char line[sizeof s_cmds[0].line];
            if (!get32(&ct) || !get16(&n))
                return 0;
            for (j = 0; j < n; j++) {
                U8 c;
                if (!get8(&c))
                    return 0;
                if ((size_t)(j + 1) < sizeof line)
                    line[j] = (char)c;
            }
            line[((size_t)(n + 1) < sizeof line) ? n : sizeof line - 1] = 0;
            if (s_nCmds < REC_CMD_MAX) {
                s_cmds[s_nCmds].tick = ct;
                snprintf(s_cmds[s_nCmds].line, sizeof s_cmds[s_nCmds].line, "%s", line);
                s_nCmds++;
            }
        } else {
            break;
        }
        stepped = ftell(s_f);
        if (!get8(&flags)) {
            s_eof = 1;
            return 0;
        }
        /* The same end-of-stream test as the one above, because this is a second place
           the flags byte is read and the end chunk can land behind any record this loop
           steps over. Without it 0x71 falls out of the loop into the poll decoder, and
           `flags & 0x01` is true of 0x71: the chunk's length bytes would be read as a
           count of changed keys and the savegame behind them as the keys themselves,
           which is a replay pressing input the recording never held. */
        if (flags == REC_SNAP_END) {
            s_eof = 1;
            return 0;
        }
        if (!replay_take_sync(&flags)) {
            s_eof = 1;
            return 0;
        }
        /* Uncovered this tick's own record. It belongs to the tick path, so put it back
           and let this poll pass with the input unchanged. */
        if ((flags & 0x80) && stepped >= 0) {
            fseek(s_f, stepped, SEEK_SET);
            replay_inject();
            replay_note_stale();
            return 1;
        }
    }
    if (flags & 0x80) {
        /* A tick record where a poll was expected: the engine has polled fewer times
           than the recording did. Put it back rather than read it here -- it is the
           tick path's record, it is 16 bytes rather than the 12 this once consumed,
           and reading it 4 bytes short left the reader decoding hash bytes as input
           until the next sync marker. */
        fseek(s_f, atFlags, SEEK_SET);
        replay_inject();
        replay_note_stale();
        return 1;
    }

    if (flags & 0x01) {
        U8 n;
        U16 j;
        if (!get8(&n)) {
            s_eof = 1;
            return 0;
        }
        for (j = 0; j < n; j++) {
            U16 idx;
            U8 val;
            if (!get16(&idx) || !get8(&val)) {
                s_eof = 1;
                return 0;
            }
            if (idx < TABKEYS_NUM_KEYS)
                s_prevKeys[idx] = val;
        }
    }
    if (flags & 0x02) {
        U32 k;
        if (!get32(&k)) {
            s_eof = 1;
            return 0;
        }
        s_prevKey = (S32)k;
    }
    if (flags & 0x04) {
        U16 a, b;
        U32 pf, mx, my, cl;
        if (!get16(&a) || !get16(&b) || !get32(&pf) || !get32(&mx) || !get32(&my) || !get32(&cl)) {
            s_eof = 1;
            return 0;
        }
        s_rsx = (S16)a;
        s_rsy = (S16)b;
        s_padFirst = pf;
        s_mdx = (S32)mx;
        s_mdy = (S32)my;
        s_click = (S32)cl;
    } else if (s_recVersion < 13) {
        /* Before 13 the writer emitted a block whenever any field was non-zero, so an
           absent block meant every field was zero on this poll. From 13 it emits on
           change, so absent means unchanged and the previous values stand. Same bytes,
           opposite meaning, which is why the version moved: an old file read under the
           new rule would hold inputs that had ended, and a new file read under the old
           one would release inputs that were still held. Neither fails to parse. */
        s_rsx = s_rsy = 0;
        s_padFirst = 0;
        s_mdx = s_mdy = s_click = 0;
    }
    if (flags & 0x08) {
        U32 d;
        if (!get32(&d)) {
            s_eof = 1;
            return 0;
        }
        s_prevSrcDelta = d;
    }
    if (flags & 0x10) {
        U8 sample;
        if (!get8(&sample)) {
            s_eof = 1;
            return 0;
        }
        if (sample & ~MENU_INPUT_SAMPLE) {
            fprintf(stderr, "[rec] invalid UI input sample %u\n", (unsigned)sample);
            s_eof = 1;
            return 0;
        }
        s_menuSample = sample;
    }

    /* Before this frame's delta rather than after it, because the recording banks that
       delta and a replay installing the baseline on top of it does not. `record_begin`
       settles the clock on the reading it takes the baseline from, and the first
       `record_poll` then holds the next reading, so the interval between the two is one
       the recorded run spent and wrote down. Installed after the hold, `SetTimerHR`
       assigns straight over it, and the two ends part by exactly that interval.

       Measured on a failing file, each end at its own tick 1: `TimerRefHR` 4268111
       recorded against 4268110 replayed, with `sim.carry` and the first stamped actor's
       animation anchors carrying the same millisecond. Forced by holding the first poll
       three milliseconds back, it is not intermittent at all: fifteen recordings out of
       fifteen failed before this and one of fourteen after.

       Under `--fixed-dt` the two readings are the same and there is nothing to discard,
       which is the whole reason only a host-sampled run shows it. */
    if (s_pendingBaseline) {
        s_pendingBaseline = 0;
        record_hold_clock(s_replaySrc);
        SetTimerHR(s_baseline);
        LastSimRefHR = s_baselineCarry;
    }

    /* The clock this frame runs on, from the file. */
    s_replaySrc += s_prevSrcDelta;
    record_hold_clock(s_replaySrc);

    replay_inject();

    /* A poll that took input is progress, whatever else diverged. */
    s_stalePolls = 0;
    s_polls++;
    s_pollsThisTick++;
    return 1;
}

/* The counters, sampled where the replay actually starts rather than where it was
   asked for: a replay that reloads first takes a scene load between the two, and the
   clock it compares against has to be the one it begins on. */
static void replay_begin(void) {
    Timer_SetSimAudioClock(1);
    s_menuSample = -1;
    memset(s_prevKeys, 0, sizeof s_prevKeys);
    s_prevKey = 0;
    s_rsx = s_rsy = 0;
    s_padFirst = 0;
    s_mdx = s_mdy = s_click = 0;
    s_prevSrcDelta = 0;
    s_replaySrc = Timer_ClockSource();
    s_refDriftMax = 0;
    s_refDriftFirstTick = -1;
    s_teleReported = 0;
    s_syncDriftPoll = -1;
    s_polls = s_ticks = s_ticksChecked = 0;
    s_stalePolls = s_stalePeak = 0;
    s_staleReported = 0;
    s_bytesTicks = s_maxPollsInTick = s_pollsThisTick = 0;
    s_nCmds = s_cmdRead = 0;
    s_endSaid = 0;
    s_cmdsRecorded = 0;
    s_cmdsReplayed = 0;
    s_prevMt = Timer_ClockSource();
    s_mtCalls = 0;
    s_clockMismatchPoll = -1;
    s_hashMismatchTick = -1;
    s_worldMismatchTick = s_viewMismatchTick = -1;
    s_splitChecked = 0;
    s_eof = 0;
    record_arm_atexit();
    bindings_install();
    /* Taken here rather than where the header was read, so it pairs with the restore
       below whichever way the replay ends -- and after the reload, which does not touch
       the flag but is the last thing that could. */
    if (s_device >= 0 && s_deviceSaved < 0)
        s_deviceSaved = LastInputWasKeyboard ? 1 : 0;
    /* The globals no savegame carries, installed here for the same reason and at the
       same point as the binding tables: this is the first moment the live run is the one
       that will do the replaying, and the snapshot has already been staged. A recording
       written before the header carried them installs nothing and is said so once, so a
       tick-0 report on such a file reads as the known gap rather than as a divergence. */
    if (!Control_InstallUncarried(s_headerBuf)) {
        fprintf(stderr,
                "[rec] %s predates the `state.` header lines, so the five globals no "
                "savegame carries start at this run's values; expect a tick 0 "
                "difference in them that is the file's age and not a divergence\n",
                s_recPath);
    }
    /* The settings the recording was made under, borrowed where they differ from the
       player's. Before the mode report, so what it still names is what this run could
       not match rather than what it was about to put right. Again, because the load that
       led here had them already, and a console command may have changed one since. */
    if (!Control_ReplayOwnSettings())
        Control_InstallSettings(s_headerBuf);
    /* The recorded commands are executed through the console, and a run that never used
       --exec has never registered its table: every replayed command then dispatches to
       nothing, silently, and the replay diverges wherever the recording relied on one.
       The harness does this before its own --exec for the same reason. */
    Console_EnsureRegistered();
    /* Here rather than where the file was opened, because this is the first moment the
       live run is the run that will do the replaying. A recording that reloads pins its
       step and loads its scene between those two points, so comparing at open time
       reported the step and the cube of the session that asked for the replay -- three
       lines of difference, on the reader's own screen, about state the next few frames
       were about to put right. A warning that cries wolf on every mid-session replay is
       worse than no warning, because the one time it is real it reads the same. */
    replay_report_mode();
    s_replaying = 1;
}

int Record_Play(const char *path) {
    char line[RECFMT_LINE_MAX]; /* a binding table is one line and does not fit in 256 */
    char buf[ADELINE_MAX_PATH];
    char newest[ADELINE_MAX_PATH];

    if (s_recording || s_replaying)
        return 0;

    /* The extent belongs to the file, not to the replay's counters, so it is cleared here
       where one is opened rather than in replay_begin -- which runs after report_extent and
       would wipe the scan a hundred lines after it was taken. report_extent returns early on
       a file it cannot scan, so "not known" has to be written before it rather than by it. */
    s_extentTicks = -1;

    /* No name means the last one recorded, which is what closes the loop: record, stop,
       play, without a path being typed at either end.
     *
     * This run's own recording first, and the folder only when it has none -- a session
     * that starts by replaying something has nothing of its own to prefer. The existence
     * check is for the file being moved or deleted between the two commands, which is a
     * player tidying up rather than a fault, and the scan is a better answer than a
     * "cannot open" naming a file that is gone. */
    if (path == NULL || path[0] == 0) {
        if (s_lastRecorded[0] && ExistsFileOrDir(s_lastRecorded)) {
            path = s_lastRecorded;
        } else if (rec_newest(newest, sizeof newest)) {
            path = newest;
        } else {
            char dir[ADELINE_MAX_PATH];
            GetRecordingsPath(dir, ADELINE_MAX_PATH, NULL);
            /* Names what it looked for, not just where. The scan takes `.rec` only,
               so a session someone saved under another extension is sitting in that
               folder while this says there is nothing in it. */
            Console_Print("rec: no .rec recordings in %s", dir);
            fprintf(stderr, "[rec] no .rec recordings in %s\n", dir);
            return 0;
        }
    }

    path = rec_resolve(path, buf, sizeof buf, 0);
    s_f = fopen(path, "rb");
    if (!s_f) {
        Console_Print("rec: cannot open %s", path);
        return 0;
    }
    snprintf(s_recPath, sizeof s_recPath, "%s", path);

    /* Refuse a file this build cannot read. Growing the tick record without bumping
       this turns an old recording into plausible garbage, which reads as a consistency
       failure at tick 0 rather than as the format mismatch it is. */
    {
        int ver = 0;
        char magic[16] = {0};
        if (fscanf(s_f, "%15s %d", magic, &ver) != 2 || strcmp(magic, REC_MAGIC) != 0) {
            Console_Print("rec: %s is not a recording", path);
            fprintf(stderr, "[rec] %s is not a recording\n", path);
            fclose(s_f);
            s_f = NULL;
            return 0;
        }
        s_recVersion = ver;
        if (ver < REC_VERSION_MIN || ver > REC_VERSION) {
            /* To stderr as well as the console: a run driven from the command line has
               no console to read, and the caller's fallback line is "cannot open",
               which sends the reader looking for a missing file rather than an old
               recording. */
            Console_Print("rec: %s is format %d, this build reads %d..%d", path, ver,
                          REC_VERSION_MIN, REC_VERSION);
            fprintf(stderr, "[rec] %s is format %d, this build reads %d..%d; re-record it\n",
                    path, ver, REC_VERSION_MIN, REC_VERSION);
            fclose(s_f);
            s_f = NULL;
            return 0;
        }
        rewind(s_f);
    }

    /* Skip the text header: read to the blank line. */
    s_headerBuf[0] = 0;
    while (fgets(line, sizeof line, s_f)) {
        if (line[0] == '\n' || line[0] == '\r')
            break;
        strncat(s_headerBuf, line, sizeof s_headerBuf - strlen(s_headerBuf) - 1);
    }

    s_haveRecBindingContext = RecFmt_ReadBindingContext(s_headerBuf, &s_recBindingContext);
    s_haveRecBindings =
        RecFmt_ParseBindings(s_headerBuf, "bindings.keyboard=", s_recDefKeys,
                             MAX_INPUT_SLOTS) &&
        RecFmt_ParseBindings(s_headerBuf, "bindings.gamepad=", s_recGamepadKeys,
                             MAX_INPUT_SLOTS);
    if (s_haveRecBindingContext < 0 || (s_haveRecBindingContext && !s_haveRecBindings)) {
        Console_Print("rec: %s has invalid or unsupported binding context metadata", path);
        fprintf(stderr, "[rec] %s has invalid or unsupported binding context metadata\n", path);
        fclose(s_f);
        s_f = NULL;
        return 0;
    }
    if (!s_haveRecBindings)
        Console_Print("rec: %s carries no binding table; replaying through this run's own", path);
    if (!s_haveRecBindingContext) {
        Console_Print("rec: %s carries no binding context; keeping this run's controller mode", path);
        fprintf(stderr, "[rec] %s carries no binding context; keeping this run's controller mode\n", path);
    }
    s_recMenuSuppression = 0;
    RecFmt_ReadU32(s_headerBuf, "input.menu_suppressed=", &s_recMenuSuppression);

    /* The snapshot the session started from, if this recording carries one. It sits
       between the header and the first record, so it is read here rather than probed
       for in the stream: a reader that reached it through the record dispatcher would
       have to tell a savegame's bytes apart from input, and a savegame contains every
       byte a poll record can. A file without one -- made before the format carried it,
       or by a session that could not stage it -- leaves the position untouched and
       falls through to the sibling below. */
    {
        long at = ftell(s_f);
        S32 reloads = 0;
        RecFmt_ReadInt(s_headerBuf, "setup.reloaded=", &reloads);
        s_inlineSnap[0] = 0;
        if (!replay_read_chunk(REC_SNAP_START, reloads ? s_inlineSnap : NULL,
                               sizeof s_inlineSnap, "staging"))
            fseek(s_f, at, SEEK_SET);
    }

    /* Everything before the first poll (boot, the save load) ran on the host clock in
       both runs, so the recorded baseline has to be restored. Not here though:
       SetTimerHR unlocks through ManageTime, which banks a delta, and with the frame
       clock not yet armed that delta comes off the host clock. One millisecond of it
       is enough for actors to reach an animation change a tick apart a few hundred
       ticks later. Applied on the first poll instead, where the frame clock already
       holds the recording's value and the banked delta is zero. */
    {
        U32 v = 0;
        /* Absent means a recording written before the digest declared itself, which is
           the one field set that predates the line: version 1. Selected before the first
           tick is checked, so the very first comparison is against the set the file was
           written with rather than against this build's.

           A version this build does not have the fields for is refused rather than
           approximated, on the same argument as the format version above: hashing the
           set this build knows under a number that means a different set makes every
           tick mismatch, and that reads as a session that came apart on its first tick
           rather than as a file from a newer engine. */
        S32 want = RecFmt_ReadU32(s_headerBuf, "numeric.digest=", &v) ? (S32)v : 1;
        if (!Control_SetDigestVersion(want)) {
            Console_Print("rec: %s hashes digest set %d, this build knows up to %d", path,
                          (int)want, CONTROL_DIGEST_VERSION);
            fprintf(stderr,
                    "[rec] %s hashes digest set %d, this build knows up to %d; "
                    "nothing to compare against\n",
                    path, (int)want, CONTROL_DIGEST_VERSION);
            fclose(s_f);
            s_f = NULL;
            return 0;
        }
        v = 0;
        s_pendingBaseline = 0;
        if (RecFmt_ReadU32(s_headerBuf, "clock.timer_ref_hr=", &v)) {
            s_baseline = v;
            s_pendingBaseline = 1;
        }
        /* The sub-step carry goes back with the clock it is measured against, and for
           the same reason: TimerRefHR says what time it is, this says where inside the
           step the simulation last stopped. Restoring one without the other lands the
           replay's sub-step boundaries a millisecond off the recording's, which is
           invisible for a couple of hundred ticks and then is an actor on a different
           animation. Absent in a recording written before this line existed, which
           leaves the carry as the replay's own -- the behaviour those files were
           recorded under. */
        if (RecFmt_ReadU32(s_headerBuf, "clock.sim_carry=", &v))
            s_baselineCarry = v;
        else
            s_baselineCarry = LastSimRefHR;
        /* The device the session started on, before any record moves it. Absent in a
           recording written before the line existed, and 0 is then a default rather than
           a measurement: such a recording of a typed save name replays down the
           auto-name branch and writes a differently named file. There is nothing in
           those files to recover it from, so the replay leaves the flag to the live run
           exactly as it did before the line existed, and docs/RECORDING.md names that as
           their limit rather than this inventing a value for them. */
        s_device = -1;
        if (RecFmt_ReadInt(s_headerBuf, "input.keyboard=", &s_device))
            s_device = s_device ? 1 : 0;
        /* What was connected, and a recording from before format 18 does not say. */
        if (!RecFmt_ReadInt(s_headerBuf, "input.present=", &s_present))
            s_present = -1;
    }

    report_extent();

    /* The one header line that decides whether this replay reloads. A recording that
       reloaded its own snapshot begins from the post-load state, so a replay reaches
       that state the same way or it is comparing against a run it never made; a
       recording that did not reload begins wherever its command line put it, and
       reloading here would break a path that reproduces exactly as it stands. */
    {
        S32 v = 0;
        if (RecFmt_ReadInt(s_headerBuf, "setup.reloaded=", &v) && v) {
            char named[ADELINE_MAX_PATH];
            char snap[ADELINE_MAX_PATH];
            const char *from = NULL;

            /* The file's own copy first, and a sibling only for a recording made before
               the file carried one. Both, rather than the new path alone, because the
               recordings already made are sessions somebody played and there is no
               second run of those to replace them with. */
            if (s_inlineSnap[0]) {
                from = s_inlineSnap;
            } else if (RecFmt_ReadStr(s_headerBuf, "setup.snapshot=", named, sizeof named) &&
                       strcmp(named, "-") != 0 && strcmp(named, "(inline)") != 0) {
                snapshot_beside(path, named, snap, sizeof snap);
                from = snap;
            }

            /* A recording that reloads needs a game to reload into, and the reload is
               issued from MainLoop's tick hook. The menu runs its own loop and never
               reaches that hook, so a playback asked for from the main menu sat armed
               forever while the two lines below reported it had started, and left the
               staged snapshot behind. Measured: `rec info` still said idle six seconds
               later and the scene was still Cube -1, Obj 0.

               Refused here rather than made to work. Playing into the menu means starting
               a game from the recording's snapshot and putting the menu back afterwards,
               which is the demo reel's shape and a larger piece than a guard. */
            if (from != NULL && !Control_HasLiveScene()) {
                Console_Print("rec: %s replays into a game, and none is in progress", path);
                fprintf(stderr, "[rec] %s replays into a game, and none is in progress\n", path);
                if (s_inlineSnap[0]) {
                    remove(s_inlineSnap);
                    s_inlineSnap[0] = 0;
                }
                fclose(s_f);
                s_f = NULL;
                s_recPath[0] = 0;
                return 0;
            }

            /* Nor from a snapshot that cannot be loaded: its input would play into the
               game in progress. */
            if (from != NULL && !Control_CheckSave(from)) {
                Console_Print("rec: the starting state of %s is damaged; not playing it", path);
                fprintf(stderr, "[rec] the starting state of %s is damaged; not playing it\n", path);
                if (s_inlineSnap[0]) {
                    remove(s_inlineSnap);
                    s_inlineSnap[0] = 0;
                }
                fclose(s_f);
                s_f = NULL;
                s_recPath[0] = 0;
                return 0;
            }

            if (from != NULL) {
                U32 clk = 0;
                if (RecFmt_ReadU32(s_headerBuf, "setup.reload_clock=", &clk))
                    s_reloadClock = clk;
                /* Save the player's own session before the recording's world is loaded
                   over it. Without this a playback is one-way: the replay ends and the
                   player is left standing wherever the recording finished, in its world
                   rather than theirs. Measured before it existed -- a player who walked
                   away from the recording's end point and then watched it back was put
                   at the recording's end, 1585 units from where they had been.

                   Not for a replay armed from the flag: that run has no player session
                   to protect, it exists to replay and exit. And not where no scene is
                   live, since there is nothing to save. A failure here is reported and
                   the playback still runs, because refusing to play a recording is a
                   worse answer than playing it and saying the way back is missing. */
                s_returnPoint[0] = 0;
                /* s_replayFromCli stays set for the life of the run, unlike its
                   recording counterpart, which clears on use: the replay's exit code is
                   decided from it when the stream ends. So a run given --replay that
                   later plays something from the console takes no return point either.
                   That run is a harness run with no player session in it, and clearing
                   the flag here to change that would take the exit code with it. */
                if (!s_replayFromCli && Control_HasLiveScene()) {
                    char ret[ADELINE_MAX_PATH];
                    if (record_write_snapshot_as(ret, sizeof ret, "return"))
                        snprintf(s_returnPoint, sizeof s_returnPoint, "%s", ret);
                    else
                        Console_Print("rec: could not save your session; "
                                      "playback will not return to it");
                }
                record_reload_request(from, "", REC_RELOAD_PLAY);
                /* After the request, which clears it: the step this replay pins comes
                   from the recording's header, and a session played at some other
                   --fixed-dt reproduces on that one and on nothing else. */
                RecFmt_ReadInt(s_headerBuf, "mode.fixed_dt=", &s_reloadDt);
                Console_Print("rec: reloading %s; replay starts from the post-load state", from);
                return 1;
            }
            Console_Print("rec: %s reloaded a snapshot it does not carry; replaying without it",
                          path);
        }
    }

    replay_begin();
    return 1;
}

/* Open the recording this run was armed to replay and read its text header, up to and
 * including the blank line, so the first chunk is what comes next. Returns its path, with
 * s_f open on it, or NULL with s_f NULL. Record_Play reports a file it cannot open, by
 * name, so this does not. */
static const char *armed_replay_header(char *header, size_t n) {
    static char resolved[ADELINE_MAX_PATH];
    char line[RECFMT_LINE_MAX]; /* as Record_Play's: a longer line would be taken for two */
    const char *path;

    header[0] = 0;
    if (s_armed != 2 || !s_armReplay[0])
        return NULL;
    path = rec_resolve(s_armReplay, resolved, sizeof resolved, 0);
    if (!path[0])
        return NULL;
    s_f = fopen(path, "rb");
    if (!s_f)
        return NULL;
    while (fgets(line, sizeof line, s_f)) {
        if (line[0] == '\n' || line[0] == '\r')
            break;
        strncat(header, line, n - strlen(header) - 1);
    }
    return path;
}

/* The boot is about to load the game an armed replay starts from, and the load places the
 * camera under the settings (record_reload_issue), so the recording's come first. Whichever
 * save that is: a `--load` says which game to boot, not whose settings to replay under. */
void Record_ArmedReplaySettings(void) {
    char header[REC_HEADER_MAX];

    if (Control_ReplayOwnSettings() || !armed_replay_header(header, sizeof header))
        return;
    fclose(s_f);
    s_f = NULL;
    Control_InstallSettings(header);
}

/* The starting state of the recording this run was armed to replay, as a savegame the
 * boot path can load. Returns 1 with *out set, 0 when this is none of our business, and
 * -1 when a replay is armed and its starting state cannot be obtained at all.
 *
 * Every recording made from inside a game carries that state. Until now only a replay
 * already inside a game read it back, so the state had to be reproduced on the command
 * line with --load, and getting it wrong is silent: the run replays the recording's input
 * into whatever it did boot and reports the divergence it caused itself, while exiting 0.
 *
 * A session recorded with no cube live is the other case, and it is a 0: it began where a
 * fresh boot begins, so booting fresh is what reproduces it. `setup.cube` says which, and
 * it is read before the sources below rather than after -- see the comment on that check.
 *
 * Two sources, the same pair and the same order Record_Play uses: the file's own copy, and
 * a sibling named by `setup.snapshot=` for a recording made before the format carried one.
 * Both, because those older files are sessions somebody played and there is no second run
 * of them to replace them with -- and they are the likeliest to be replayed by someone who
 * no longer has the save, which is the case this whole function exists to serve.
 *
 * The -1 is the point of the tri-state. Reporting "there is no snapshot" with the same
 * NULL as "no replay is armed" would boot fresh and replay into it, which is the failure
 * above wearing the fix's clothes. A file that will not open is NOT -1: that is
 * Record_Play's to report by name, and it does.
 *
 * Called from Control_Begin: late enough that GetRecordingsPath resolves -- the constraint
 * that keeps replay_peek_seed out of Record_ArmReplay -- and early enough to still be the
 * run's first load. Record_Play opens the file again for itself afterwards; this only
 * borrows s_f, which is NULL until then and NULL again on every path out. */
int Record_ArmedReplayLoad(const char **out) {
    char header[REC_HEADER_MAX];
    char named[ADELINE_MAX_PATH];
    const char *path;
    S32 cube = 0;

    if (out)
        *out = NULL;
    if (s_armed != 2 || !s_armReplay[0])
        return 0;
    if (s_bootSnap[0]) { /* resolved already; one load per run */
        if (out)
            *out = s_bootSnap;
        return 1;
    }

    /* The snapshot chunk begins where the header ends, and `setup.snapshot=` is read out
       of the header. The chunk cannot be found by probing, because a savegame contains
       every byte a record header can. */
    path = armed_replay_header(header, sizeof header);
    if (!path)
        return 0;

    /* A session recorded with no cube live began where a fresh boot begins, so a fresh
       boot is what reproduces it: nothing to hand back, and nothing missing either. The
       0 rather than the -1 is that distinction -- the refusal is for a recording that
       started somewhere this run cannot reach, and this one did not.

       Read before the chunk, because recordings made before the writer above stopped
       carry a snapshot of a game that never started: a savegame whose cube is -1, which
       the loader does not refuse but walks off the end of the scene arrays trying to
       honour. Those files are already on disk and this is what keeps them replayable. */
    if (RecFmt_ReadInt(header, "setup.cube=", &cube) && cube < 0) {
        fclose(s_f);
        s_f = NULL;
        return 0;
    }

    if (replay_read_chunk(REC_SNAP_START, s_bootSnap, sizeof s_bootSnap, "boot")) {
        s_bootSnapOwned = 1; /* staged out of the file: ours to remove */
    } else if (RecFmt_ReadStr(header, "setup.snapshot=", named, sizeof named) &&
               strcmp(named, "-") != 0 && strcmp(named, "(inline)") != 0) {
        char beside[ADELINE_MAX_PATH];
        snapshot_beside(path, named, beside, sizeof beside);
        if (ExistsFileOrDir(beside)) {
            snprintf(s_bootSnap, sizeof s_bootSnap, "%s", beside);
            s_bootSnapOwned = 0; /* the recording's, not ours: never removed */
        }
    }
    fclose(s_f);
    s_f = NULL;

    if (!s_bootSnap[0])
        return -1;
    if (out)
        *out = s_bootSnap;
    return 1;
}

/* ---- hooks ---------------------------------------------------------------- */

void Record_PollHook(void) {
    if (s_armed) {
        int kind = s_armed;
        s_armed = 0;
        /* The resolved path on success, the string the player typed on failure: one
           says where the file went, the other is the only thing left to report when
           there is no file -- and where the flag was given no name at all, saying so is
           the only thing left. */
        if (kind == 1) {
            int ok = Record_Start(s_armRecord, 0);
            fprintf(stderr, "[rec] %s %s\n", ok ? "recording to" : "cannot record to",
                    ok ? Record_Path() : (s_armRecord[0] ? s_armRecord : "(no name given)"));
        } else {
            int ok = Record_Play(s_armReplay);
            if (!ok)
                Control_RestoreSettings(); /* borrowed at boot, for this */
            fprintf(stderr, "[rec] %s %s\n", ok ? "replaying" : "cannot open",
                    ok ? Record_Path() : (s_armReplay[0] ? s_armReplay : "(no name given)"));
        }
    }
    /* A reload has landed and this is the first poll after it. Beginning here rather
       than at the tick hook that saw it puts the mid-session start on the same point in
       the frame as the flag's, which is where the clock baseline is sampled. */
    if (s_beginAtPoll) {
        int forPlay = (s_beginAtPoll == 2);
        s_beginAtPoll = 0;
        s_reloaded = 1;
        if (forPlay) {
            replay_begin();
        } else if (!record_begin(s_reloadThen, 1)) {
            s_reloaded = 0;
            fprintf(stderr, "[rec] cannot record to %s\n", s_reloadThen);
        }
    }
    if (s_recording)
        record_poll();
    else if (s_replaying) {
        if (replay_poll()) {
            /* The tail of the poll, which is where the console issues from: it runs
               from the input path, so a line typed during this poll was written just
               after this poll's record. Run it here rather than at the next tick
               boundary -- that is simply the next place the reader is called from, and
               it put a line typed during a tick a whole tick after the session ran it.
               It is also the answer to a line issued while no tick is advancing at all,
               which is the whole of menu time: polls carry on, so there is a point in
               the frame for it either way.

               Ahead of the stall check below, and not only because that check closes the
               file this one reads from. A run with nothing left to take from the stream
               is exactly the run a staged command might still move: a command held
               through menu time is held precisely because no tick came to drain it. It
               gets its chance before the run is called stuck. */
            replay_stage_commands();
            replay_run_staged();
            /* Still replaying, because the drain above can have ended it: a recording
               whose session finished at the console carries the command that finished
               it, and a run that stopped deliberately is not a run that stalled. */
            if (s_replaying && s_stalePolls >= REC_STALE_LIMIT && !s_staleReported) {
                /* Ends the run the same way the stream running out does, and for the
                   same reason: there is nothing left that can drive it. Saying so is the
                   whole of the fix -- the deadlock is a symptom of a divergence that
                   happened earlier, and the tick named here is where to start looking,
                   not where the fault is. */
                s_staleReported = 1;
                fprintf(stderr,
                        "[rec] replay stalled at poll %ld, tick %ld: %ld polls in a row took no "
                        "input from the recording. The run is waiting on input the recording "
                        "does not contain -- it has diverged into a screen it can only leave on "
                        "a key. First hash mismatch %ld.\n",
                        s_polls, s_ticks, s_stalePolls, s_hashMismatchTick);
                Record_Stop();
                /* Unlike the stream running out, this leaves regardless of the harness.
                   The reason the end-of-stream path defers to it -- a tick budget still
                   to spend and artifacts still to write -- cannot apply here: no tick
                   will retire again, so the budget is unreachable and every later
                   --exec-at is too. A run that cannot advance has nothing left to defer
                   to, and deferring is what makes this a report about a hang rather than
                   the end of one. Measured: without this the detector printed and the run
                   went on holding a core until an outside timeout, which is the behaviour
                   it exists to fix. */
                if (s_replayFromCli) {
                    GpuRenderer_Shutdown(); /* before exit(): see TheEnd */
                    exit(2);
                }
            }
        } else {
            /* The engine is mid-session with nothing left to drive it, and whatever it
               was waiting for will never arrive. Say what happened and leave. */
            replay_report(REPLAY_END_STREAM);
            /* Before Record_Stop, which clears s_replaying and would leave the harness
               unable to tell a replay that finished from a run that never had one. The
               harness ends its budget here rather than running the game on past the
               recording with nothing driving it; see Control_NoteReplayStreamEnded. The
               exit below still only fires where nothing else is driving the run, so the
               two paths do not both try to end it.

               Only for a replay armed from the flag, on the same distinction the return
               point is drawn on a few lines up: that run exists to replay and exit and has
               no player session to protect, so the stream running out is the end of what
               it was asked to do. A playback started from inside a session is not finished
               when its stream ends -- the reload that puts the player back is still to be
               issued, and it is issued from a later tick. Ending the run here takes those
               ticks away and leaves the player standing at the recording's end, which is
               the defect the return point exists to prevent. Measured: without this test,
               the playback-return arm left the hero at the recording's end (11522 25964)
               instead of where the playback found him (11324 27282). */
            if (s_replayFromCli)
                Control_NoteReplayStreamEnded();
            Record_Stop();
            /* Only when nothing else is driving the run. With the harness armed it has
               a tick budget and artifacts to write, and exiting from here would skip
               the --dump-state the caller asked for. */
            if (s_replayFromCli && !Control_IsActive()) {
                GpuRenderer_Shutdown(); /* before exit(): see TheEnd */
                exit(s_hashMismatchTick < 0 ? 0 : 2);
            }
        }
        /* Progress, so a long replay is not a silent one. */
        if ((s_polls % 20000) == 0)
            fprintf(stderr, "[rec] ... poll %ld, tick %ld, mismatch %ld\n",
                    s_polls, s_ticks, s_hashMismatchTick);
    }
}

/* Quantise game time to one sample per input poll, so every ManageTime call inside a
   frame reads what that frame's poll sampled and the two ends agree by construction
   rather than by happening to call ManageTime the same number of times. It touches no
   mode flag, so nothing else in the engine behaves differently.

   Not under a generated clock, and that exception is the whole of it. `--fixed-dt`
   already produces one value per tick, and the engine steps it deliberately in the
   places that wait without polling: `FadeToPalAndSamples`
   (SOURCES/AMBIANCE.CPP) loops on `Timer_FixedDtPump` plus `ManageTime` until the
   fade reaches FADE_DELAY, and never polls input. Holding the clock at the last poll
   there means the fade never completes and the loop never ends, which is why a
   recording could not cross a scene load and why recording from boot hung on the first
   fade after the menus. Under a clock sampled from the host there is no such pump and
   the quantisation is what makes a replay possible at all, so it stays. */
void Record_ClockHook(U32 *now) {
    s_mtCalls++;
    if (Timer_FixedDtActive())
        return;
    if (s_frameClockValid)
        *now = s_frameClock;
}

/* The hold above lasts until the next input poll, and a loop that waits on the clock
   without polling therefore reads one value for as long as it runs. `FadeToPalAndSamples`
   (SOURCES/AMBIANCE.CPP) ends when that value has moved FADE_DELAY, so under the hold it
   never ends: the run spins at a full core, presenting a frame an iteration, until
   something kills it. Mint a step here and the loop ends, one iteration per step, exactly
   as it does under `--fixed-dt` -- which is where the shape comes from, and why the
   pinned clock has never had this problem.

   A FIXED step rather than the real time that has passed, and that is the whole of why
   this reproduces. Real elapsed time makes the iteration count a property of the machine,
   and although the fade itself is transparent -- these loops sit inside SaveTimer /
   RestoreTimer, so TimerRefHR is rewound whatever the loop did to it -- the last reading
   the loop leaves behind is not. ManageTime banks the next delta against it, so a fade
   that ran 3 ms longer on one end than the other puts 3 ms into the game clock afterwards,
   which is enough to plan one more simulation sub-step. Measured before the step was
   fixed: `sim.carry` 16 ms apart and `obj[2].X` 32 units apart at the first tick after a
   scene change, seven replays in ten. With a fixed step both ends run the same number of
   iterations and leave the same reading, and the difference is not there to bank.

   Paid for in real time, because a step minted is a step the run has not spent. Without
   that a recorded fade would end in the time it takes to render thirteen frames rather
   than in FADE_DELAY, which is the too-fast transitions the pinned clock is paced to
   avoid, arriving by the other road. Recording and replay alike: a wait costs what it
   represents either way, and the few hundred milliseconds a replay spends on a fade buy
   the same fade a player saw.

   What it does cost is frames. A recorded fade ramps in ceil(FADE_DELAY / step) steps
   whatever the display can draw, thirteen at 16 ms, where the same fade unrecorded ramps
   in as many as the frame rate allows -- measured at 47 under the dummy video driver. The
   duration is unchanged either way, measured at 1.22s against a 1.21s unrecorded control,
   and the coarser ramp is the price of both ends running the same number of iterations. It
   is the trade --fixed-dt already makes for the same loops. */
void Record_WaitHook(void) {
    /* Under a generated clock the engine mints the step itself, which is the whole of
       why these loops terminate there today. */
    if (Timer_FixedDtActive())
        return;
    if (!s_frameClockValid)
        return;

    /* Anchored on the first step of the run rather than on the poll before it: the frame's
       own work sits in between, and charging the wait for that would make it sleep less
       than the time it is minting. */
    if (!s_waitSteps)
        s_waitAnchor = Timer_ClockSource();
    s_waitSteps++;
    s_frameClock += REC_DEFAULT_DT;
    Timer_SleepUntil(s_waitAnchor + s_waitSteps * REC_DEFAULT_DT);
}

/* The first scene load of a replay runs on the seed the recording ran on, because on the
   --load path that seed is this process's boot time in milliseconds and the two ends do
   not boot in the same number of them. See replay_peek_seed for the measurement.

   Once, for the first load only. Every later ChangeCube seeds from the clock the savegame
   restored, which both ends agree on, and overriding those would replace a reproducible
   seed with a stale one. A recording made without the field -- any file written before it
   existed -- leaves the seed alone and replays exactly as it did before. */
void Record_SeedHook(U32 *seed) {
    static int peeked = 0;

    if (!peeked && s_armed == 2) {
        peeked = 1;
        replay_peek_seed(s_armReplay);
    }
    if (!s_havePeekSeed)
        return;
    s_havePeekSeed = 0;
    *seed = s_peekSeed;
}

void Record_TickHook(void) {
    unsigned long long h;

    /* Ahead of everything else, including the idle check: while a reload is in flight
       the session is neither recording nor replaying, and this hook is what carries it
       through. Issue the load on one tick, let MainLoop's own `NewCube != -1` block run
       ChangeCube at the top of the next, then begin on the tick after that -- so the
       first recorded or replayed frame is the first post-load one at both ends. */
    if (s_reloadState) {
        if (s_reloadState == 1) {
            if (!Control_CheckSave(s_reloadSave)) {
                s_reloadState = 0;
                record_reload_refused();
                return;
            }
            record_reload_issue();
            s_reloadState = 2;
            return;
        }
        if (!Control_LoadSettled())
            return; /* ChangeCube has not consumed it yet */
        record_reload_landed();
        s_reloadState = 0;
        if (s_reloadAbort) {
            s_reloadAbort = 0;
            /* A playback stopped between `rec play` and its reload landing. The load
               cannot be taken back -- the engine changes cube either way -- so the player
               is standing in the recording's world with the session called off, and
               Record_Stop could not ask for the way back because this reload was still in
               flight when it ran. Measured: stopping in that window left the hero at the
               recording's start rather than where the playback found him. Ask here
               instead, where the state machine is free again. */
            record_restore_player();
        } else
            s_beginAtPoll = (s_reloadForPlay == REC_RELOAD_RESTORE)
                                ? 0
                                : (s_reloadForPlay == REC_RELOAD_PLAY ? 2 : 1);
        return;
    }

    if (!s_recording && !s_replaying)
        return;
    h = Control_StateDigest();

    if (s_recording) {
        long before = s_bytes;
        if (s_hashEvery > 1 && (s_ticks % s_hashEvery) != 0) {
            s_ticks++;
            s_pollsThisTick = 0;
            return;
        }
        put8(s_hash32 ? 0xC0 : 0x80);
        put32((U32)s_ticks);
        put32(TimerRefHR);
        if (s_hash32)
            put32((U32)(h ^ (h >> 32)));
        else
            put64(h);
        put8(REC_SPLIT);
        put32((U32)s_ticks);
        put64(Control_StateDigestWorld());
        put64(Control_StateDigestView());
        if ((s_ticks % REC_KEY_EVERY) == 0 && record_keyframe_fit()) {
            S32 kf[REC_KF_MAX];
            S32 nkf = Control_KeyframeCount();
            S32 k;
            Control_KeyframeFill(kf);
            put8(REC_KEY);
            put32((U32)s_ticks);
            put16((U16)nkf);
            for (k = 0; k < nkf; k++)
                put32((U32)kf[k]);
        }
        if (s_teleWrite) {
            /* Filled by the Control_StateDigest call above, so this is the state the
               digest just committed to rather than a second read of it. */
            S32 k, n = Control_StateValueCount();
            put8(REC_TELE);
            put32((U32)s_ticks);
            put16((U16)n);
            for (k = 0; k < n; k++)
                put32((U32)Control_StateValue(k));
            if (!s_teleSaid) {
                s_teleSaid = 1;
                fprintf(stderr, "[rec] verbose telemetry: %d values a tick\n",
                        (int)Control_StateValueCount());
            }
        }
        s_bytesTicks += s_bytes - before;
        /* Flush every tick. A recording is most wanted when the run ended badly, and a
           crash runs no atexit handler. One tick of loss beats a whole session of it. */
        fflush(s_f);
        if (s_pollsThisTick > s_maxPollsInTick)
            s_maxPollsInTick = s_pollsThisTick;
        s_pollsThisTick = 0;
        s_ticks++;
        return;
    }

    /* Replay: the next record should be this tick's hash. */
    {
        long pos;
        U8 flags;
        U32 t;
        unsigned long long rh;
        /* A command written before this tick's record was issued from a poll that has
           already gone by -- the console runs from the input path, so a line typed
           during a tick lands after that tick's last poll. Take it here rather than give
           up on the tick: giving up left the tick unchecked and the record was then read
           as a poll, which lost the stream on the first command a player typed. */
        replay_stage_commands();
        pos = ftell(s_f);
        if (!get8(&flags))
            return;
        if (!replay_take_sync(&flags))
            return;
        if (!(flags & 0x80)) {
            fseek(s_f, pos, SEEK_SET);
            return;
        }
        if (!get32(&t))
            return;
        {
            U32 rref;
            if (!get32(&rref))
                return;
            {
                long drift = (long)TimerRefHR - (long)rref;
                if (drift < 0)
                    drift = -drift;
                if (drift > s_refDriftMax)
                    s_refDriftMax = drift;
                if (drift != 0 && s_refDriftFirstTick < 0)
                    s_refDriftFirstTick = (long)t;
            }
        }
        if (flags == 0xC0) {
            U32 r32;
            if (!get32(&r32))
                return;
            rh = r32;
            h = h ^ (h >> 32);
            h &= 0xFFFFFFFFu;
        } else if (!get64(&rh)) {
            return;
        }
        s_ticksChecked++;
        if (s_pollsThisTick > s_maxPollsInTick)
            s_maxPollsInTick = s_pollsThisTick;
        s_pollsThisTick = 0;
        if (s_hashMismatchTick < 0 && rh != h) {
            s_hashMismatchTick = (long)t;
            fprintf(stderr, "[rec] consistency failure at tick %u: recorded %016llx, replayed %016llx\n",
                    (unsigned)t, rh, h);
        }
        s_ticks++;

        /* The split, if this file carries it: which side of the hash just compared moved.
           Probed rather than expected, because a file before format 15 has none, and
           compared only from REC_SPLIT_COMPARED_FROM, whose sides this build hashes. */
        {
            long ps = ftell(s_f);
            U8 fs;
            if (get8(&fs)) {
                if (fs == REC_SPLIT) {
                    U32 st;
                    unsigned long long rw, rv;
                    if (get32(&st) && get64(&rw) && get64(&rv) &&
                        s_recVersion >= REC_SPLIT_COMPARED_FROM) {
                        s_splitChecked++;
                        if (s_worldMismatchTick < 0 && rw != Control_StateDigestWorld()) {
                            s_worldMismatchTick = (long)st;
                            fprintf(stderr, "[rec] world hash first differs at tick %u\n",
                                    (unsigned)st);
                        }
                        if (s_viewMismatchTick < 0 && rv != Control_StateDigestView()) {
                            s_viewMismatchTick = (long)st;
                            fprintf(stderr, "[rec] view hash first differs at tick %u\n",
                                    (unsigned)st);
                        }
                    }
                } else {
                    fseek(s_f, ps, SEEK_SET);
                }
            }
        }

        /* A keyframe, if this tick carries one: compare it field by field and name what
           moved. The hash has already said whether this tick matches; this says why,
           which is the part a session nobody can re-record otherwise cannot answer. */
        {
            long pk = ftell(s_f);
            U8 fk;
            if (get8(&fk)) {
                if (fk == REC_KEY && record_keyframe_fit()) {
                    U32 kt;
                    S32 live[REC_KF_MAX];
                    S32 nkf = 0, shared;
                    S32 k, shown = 0;
                    char kloose[256];
                    S32 klooseN = 0;
                    kloose[0] = 0;
                    get32(&kt);
                    if (!replay_keyframe_count(&nkf))
                        nkf = 0;
                    /* Read every field the record says it holds and compare the ones both
                       ends have. Fields are appended, so the names line up from the front;
                       what must not happen is reading fewer than were written, which leaves
                       the tail of this record to be taken as the next one. */
                    shared = nkf < Control_KeyframeCount() ? nkf : Control_KeyframeCount();
                    Control_KeyframeFill(live);
                    for (k = 0; k < nkf; k++) {
                        U32 rv = 0;
                        if (!get32(&rv))
                            break;
                        if (k >= shared)
                            continue;
                        if ((S32)rv == live[k])
                            continue;
                        /* Only once the run has stopped matching. Before that a
                           difference here would be a keyframe bug, and after the first
                           report every later keyframe differs, so cap the noise. */
                        if (s_hashMismatchTick < 0 || s_kfReported >= 3)
                            continue;
                        /* Split on the same question the telemetry report asks: a field
                           the digest does not compare moved, which is worth saying and
                           is not what the run diverged on. */
                        if (!Control_KeyframeCompared(k)) {
                            size_t at = strlen(kloose);
                            if (at + 80 < sizeof kloose)
                                snprintf(kloose + at, sizeof kloose - at, " %s %d/%d",
                                         Control_KeyframeName(k), (int)rv, (int)live[k]);
                            klooseN++;
                            continue;
                        }
                        if (!shown) {
                            fprintf(stderr, "[rec] tick %u differs:", (unsigned)kt);
                            shown = 1;
                        }
                        fprintf(stderr, " %s %d/%d", Control_KeyframeName(k), (int)rv, (int)live[k]);
                    }
                    if (shown) {
                        fprintf(stderr, "  (recorded/replayed)\n");
                        s_kfReported++;
                    }
                    if (klooseN) {
                        fprintf(stderr,
                                "[rec] tick %u also differs in %d keyframe field(s) the digest "
                                "does not compare:%s  (recorded/replayed)\n",
                                (unsigned)kt, (int)klooseN, kloose);
                        s_kfReported++;
                    }
                } else {
                    fseek(s_f, pk, SEEK_SET);
                }
            }
        }

        /* Verbose telemetry, if the recording carries it: the same values the digest
           mixed, so the tick that failed can name the fields that moved instead of
           leaving ~1300 of them to choose between. Reported only on a tick the digest
           already rejected -- before that a difference here would be a telemetry bug,
           and after the first few every later tick differs. */
        {
            long pt = ftell(s_f);
            U8 ft;
            if (get8(&ft)) {
                if (ft == REC_TELE) {
                    U32 tt;
                    U16 tn, k;
                    S32 shown = 0;
                    S32 nlive = Control_StateValueCount();
                    /* The first rejected tick, and the two after it: one tick says
                       what moved, three say whether it is spreading. */
                    int say = (s_hashMismatchTick >= 0 && s_teleReported < 3);
                    if (get32(&tt) && get16(&tn)) {
                        if (say && (S32)tn != nlive) {
                            /* A different number of values is a different world: the
                               actor list is not the same length, and comparing them
                               position by position would report nonsense. */
                            fprintf(stderr,
                                    "[rec] tick %u holds %d values, this run has %d: "
                                    "the actor list differs\n",
                                    (unsigned)tt, (int)tn, (int)nlive);
                            s_teleReported++;
                            say = 0;
                        }
                        /* Two lists, because they mean different things. A compared
                           field that moved is the divergence; a field the digest
                           collects without comparing moved too, and saying so on the
                           same line would report it as part of a verdict it took no
                           part in -- which is the tick-0 false alarm the classes exist
                           to end, put back into the prose. Held in buffers rather than
                           printed as they are found because the stream is read once
                           and the two are interleaved in it. */
                        char loose[256];
                        S32 looseN = 0;
                        loose[0] = 0;
                        for (k = 0; k < tn; k++) {
                            U32 rv = 0;
                            if (!get32(&rv))
                                break;
                            if (!say || (S32)k >= nlive)
                                continue;
                            if ((S32)rv == Control_StateValue((S32)k))
                                continue;
                            {
                                char nm[64];
                                Control_StateValueName((S32)k, nm, sizeof nm);
                                if (!Control_StateValueCompared((S32)k)) {
                                    size_t at = strlen(loose);
                                    if (looseN < 8 && at + 80 < sizeof loose)
                                        snprintf(loose + at, sizeof loose - at, " %s %d/%d", nm,
                                                 (int)(S32)rv, (int)Control_StateValue((S32)k));
                                    looseN++;
                                    continue;
                                }
                                if (shown >= 8) {
                                    shown++;
                                    continue;
                                }
                                if (!shown)
                                    fprintf(stderr, "[rec] tick %u state differs:", (unsigned)tt);
                                fprintf(stderr, " %s %d/%d", nm, (int)(S32)rv,
                                        (int)Control_StateValue((S32)k));
                            }
                            shown++;
                        }
                        if (shown) {
                            /* The list stops at eight; the count does not. A report that
                               shows eight fields and says nothing about the rest reads
                               as "eight fields moved", which is the same shape of wrong
                               answer as a capped report reading as a clean one. */
                            if (shown > 8)
                                fprintf(stderr, " ... and %d more", (int)(shown - 8));
                            fprintf(stderr, "  (recorded/replayed)\n");
                            s_teleReported++;
                        }
                        /* Only reached once a compared field has already diverged, since
                           that is what opens the report at all. A clean replay that
                           started from a different fade still says so through the
                           keyframe, which carries these fields by name. */
                        if (looseN) {
                            fprintf(stderr,
                                    "[rec] tick %u also differs in %d field(s) the digest does "
                                    "not compare:%s  (recorded/replayed)\n",
                                    (unsigned)tt, (int)looseN, loose);
                            s_teleReported++;
                        }
                    }
                } else {
                    fseek(s_f, pt, SEEK_SET);
                }
            }
        }

        /* The commands the harness issued on this tick, which is where --exec-at
           writes them: straight after the tick record, because that is where it runs
           them. Read here and run from Record_ExecHook, which is the point in the frame
           the harness runs its own from -- after the tick's step has been minted.
           Running them here instead put them one minted step earlier than the session
           had them. */
        replay_stage_commands();
    }
}

/* Control_TickHook(), beside the harness's own --exec-at and after the tick's step:
   run the commands read off the stream, where the session ran them. */
void Record_ExecHook(void) {
    if (s_replaying)
        replay_run_staged();
}

/* Console_Execute: capture what the session was driven with, alongside what it was
   played with. `rec` itself is excluded so a replay does not re-enter the recorder. */
void Record_CommandHook(const char *line) {
    if (!s_recording || !line || !line[0])
        return;
    if (!ade_strncasecmp(line, "rec", 3) && (line[3] == 0 || line[3] == ' '))
        return;
    {
        /* Written where it happens, so the stream order is the execution order:
           the tick record for N, then every command issued during N. */
        U16 n = (U16)strlen(line);
        U16 j;
        if (n > sizeof s_cmds[0].line - 1)
            n = (U16)(sizeof s_cmds[0].line - 1);
        put8(0x40);
        put32((U32)(s_ticks > 0 ? s_ticks - 1 : 0));
        put16(n);
        for (j = 0; j < n; j++)
            put8((U8)line[j]);
        s_cmdsRecorded++;
    }
}

const char *Record_Path(void) { return s_recPath; }
int Record_IsReplaying(void) { return s_replaying; }
int Record_IsRecording(void) { return s_recording; }

/* ---- compression ---------------------------------------------------------- */

/* The engine already ships LZSS (SOURCES/LZSS.CPP), used for savegames and the HQR
   containers. Measures what it would give on a recording's payload rather than
   guessing, and leaves the file alone. */
unsigned long Record_Squeeze(const char *path) {
    char pbuf[ADELINE_MAX_PATH];
    FILE *f;
    path = rec_resolve(path, pbuf, sizeof pbuf, 0);
    f = fopen(path, "rb");
    long total, hdr = 0, payload;
    char *in, *out;
    unsigned long packed;
    int c, prev = 0;

    if (!f)
        return 0;
    /* Find the blank line that ends the text header. */
    while ((c = fgetc(f)) != EOF) {
        hdr++;
        if (c == '\n' && prev == '\n')
            break;
        prev = c;
    }
    fseek(f, 0, SEEK_END);
    total = ftell(f);

    /* The savegames at each end are not the record stream, and this measures how well
       the record stream packs. They are already compressed by the save layer, so
       leaving them in answers a question nobody asked with a number that looks like an
       answer to this one. */
    {
        U8 frame[REC_CHUNK_TAIL];
        U8 op = 0;
        U32 len = 0;
        if (fseek(f, hdr, SEEK_SET) == 0 &&
            fread(frame, 1, REC_CHUNK_HEAD, f) == REC_CHUNK_HEAD &&
            RecFmt_GetChunkHead(frame, REC_CHUNK_HEAD, &op, &len) && op == REC_SNAP_START &&
            len <= REC_SNAP_MAX)
            hdr += REC_CHUNK_HEAD + (long)len + REC_CHUNK_TAIL;
        if (total > (long)sizeof frame && fseek(f, total - (long)sizeof frame, SEEK_SET) == 0 &&
            fread(frame, 1, sizeof frame, f) == sizeof frame &&
            RecFmt_ReadChunkTailLen(frame, sizeof frame, &len) && len <= REC_SNAP_MAX) {
            long at = total - (long)sizeof frame - (long)len - REC_CHUNK_HEAD;
            if (at > hdr)
                total = at;
        }
    }

    payload = total - hdr;
    if (payload <= 0) {
        fclose(f);
        return 0;
    }
    in = (char *)malloc((size_t)payload);
    out = (char *)malloc((size_t)payload * 2 + 64);
    if (!in || !out) {
        free(in);
        free(out);
        fclose(f);
        return 0;
    }
    fseek(f, hdr, SEEK_SET);
    if (fread(in, 1, (size_t)payload, f) != (size_t)payload) {
        free(in);
        free(out);
        fclose(f);
        return 0;
    }
    fclose(f);
    packed = Compress_LZSS(in, out, (unsigned long)payload);
    Console_Print("rec: %s stream %ld, LZSS %lu (%.1f%% of it); the rest of the file is "
                  "the header and the savegames",
                  path, payload, packed, 100.0 * (double)packed / (double)payload);
    free(in);
    free(out);
    return packed;
}

/* ---- reporting ------------------------------------------------------------ */

void Record_Report(const char *path) {
    char live[REC_HEADER_MAX];
    write_mode_lines(live, sizeof live);

    if (!path || !path[0]) {
        Console_Print("rec: %s", s_recording ? "recording" : (s_replaying ? "replaying" : "idle"));
        if (s_recording || s_replaying)
            Console_Print("rec: %ld polls, %ld ticks, %ld quiet polls, %ld bytes",
                          s_polls, s_ticks, s_quietPolls, s_bytes);
        Console_Print("rec: bytes input %ld, bytes hash %ld, max polls in one tick %ld",
                      s_bytes - s_bytesTicks, s_bytesTicks, s_maxPollsInTick);
        Console_Print("rec: console commands recorded %ld, replayed %ld, ManageTime samples %ld",
                      s_cmdsRecorded, s_cmdsReplayed, s_mtCalls);
        if (s_replaying) {
            Console_Print("rec: ticks checked %ld, first hash mismatch %ld",
                          s_ticksChecked, s_hashMismatchTick);
            /* The denominator, which is the thing a reader watching a live replay lacks.
               Not a verdict and not a warning: this surface reports PROGRESS on a running
               replay, never a result on a finished one, because Record_Stop clears
               s_replaying before a completed run could be asked about. So there is nothing
               here to withhold, and a coverage predicate would have exactly the wrong
               polarity -- silent on the short run it was meant for, and alarming for the
               first half of every healthy one, which is measured: `rec` typed at tick 20 of
               a replay that went on to check 198 of 191 called it too little to have
               reproduced. Unconditional for the same reason: a line that appeared and
               vanished as a run crossed a threshold would be neither honest nor stable to
               parse. */
            if (s_extentTicks >= 0)
                Console_Print("rec: of about %ld ticks held", s_extentTicks);
            Console_Print("rec: game-clock drift max %ld ms, first at tick %ld",
                          s_refDriftMax, s_refDriftFirstTick);
        }
        Console_Print("rec: live mode --");
        {
            char *p = live, *nl;
            while ((nl = strchr(p, '\n')) != NULL) {
                *nl = 0;
                Console_Print("  %s", p);
                p = nl + 1;
            }
        }
        return;
    }

    /* Read the header of a recording and name every line that differs from this run. */
    {
        char pbuf[ADELINE_MAX_PATH];
        FILE *f;
        char line[RECFMT_LINE_MAX];
        /* Sized against the buffer the header is built in rather than a round number:
           the header grows whenever a setting joins it, and a `hdr` that silently
           dropped the tail would leave those lines out of the comparison and report a
           match for settings it never looked at. */
        char hdr[sizeof live];
        int diffs = 0;
        size_t used = 0;
        path = rec_resolve(path, pbuf, sizeof pbuf, 0);
        f = fopen(path, "rb");
        if (!f) {
            Console_Print("rec: cannot open %s", path);
            return;
        }
        hdr[0] = 0;
        if (!fgets(line, sizeof line, f)) { /* magic */
            Console_Print("rec: %s is empty", path);
            fclose(f);
            return;
        }
        Console_Print("rec: %s header --", path);
        while (fgets(line, sizeof line, f)) {
            char *nl;
            if (line[0] == '\n' || line[0] == '\r')
                break;
            nl = strchr(line, '\n');
            if (nl)
                *nl = 0;
            if (!strncmp(line, "bindings.keyboard=", 18) || !strncmp(line, "bindings.gamepad=", 17)) {
                /* Payload rather than mode: a few hundred characters of table that
                   bindings.digest above already answers for. */
                continue;
            }
            Console_Print("  %s", line);
            {
                size_t want = strlen(line) + 1;
                if (used + want + 1 > sizeof hdr) {
                    Console_Print("rec: header longer than this build can compare; "
                                  "the lines after `%s` are not checked",
                                  line);
                    break;
                }
                memcpy(hdr + used, line, want - 1);
                used += want - 1;
                hdr[used++] = '\n';
                hdr[used] = 0;
            }
        }
        fclose(f);

        /* Diff line by line against the live run. */
        {
            char *p = hdr, *nl;
            while ((nl = strchr(p, '\n')) != NULL) {
                *nl = 0;
                /* Shown with the rest of the header above, but not counted: a replay
                   installs the device the player was on rather than matching it, so a
                   live run differing here says nothing about whether the recording
                   reproduces -- and it differs on every run whose operator has touched
                   anything, which is most of them. This list is not the one
                   mode_line_ignored keeps; that one filters what a starting replay
                   warns about, and the two have never had the same contents. */
                if (p[0] && strncmp(p, "input.keyboard=", 15) != 0 &&
                    strncmp(p, "input.present=", 14) != 0 &&
                    !line_present(live, p)) {
                    Console_Print("rec: MISMATCH %s", p);
                    diffs++;
                }
                p = nl + 1;
            }
        }
        if (!diffs)
            Console_Print("rec: live run matches the recording's mode");
        else
            Console_Print("rec: %d mode line(s) differ; replay may not reproduce", diffs);
    }
}

} /* extern "C" */
