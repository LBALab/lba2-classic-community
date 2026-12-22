#pragma once

#include <PLATFORM/PLATFORM.H>

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/EVENTS.H> // For ManageEvents()

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// --- Public state ------------------------------------------------------------
extern volatile U32 TimerSystemHR;
extern volatile U32 TimerRefHR;
extern volatile S32 CmptFrame;        ///< Frame count
extern volatile S32 NbFramePerSecond; ///< FPS - Frames per second
extern volatile S32 CmptMemoTimerRef; ///< Timer save/restore reference count

// --- Initialization ----------------------------------------------------------
void InitTimer();
void EndTimer();

// --- Interface ---------------------------------------------------------------
void LockTimer();
void UnlockTimer();
// The end of a pause the player sees (the window in the background): UnlockTimer with the time
// spent locked dropped from the game clock instead of credited, as the original's locks did.
// A lock around work stays transparent: docs/TIMING.md "Lock vs Save".
void UnlockTimerDropping(void);
void SaveTimer();
void RestoreTimer();
void SetTimerHR(U32 time);

// --- Fixed-dt deterministic clock (harness-only) -----------------------------
// When enabled, ManageTime() advances from an internal virtual clock stepped by
// Timer_FixedDtAdvance() instead of SDL_GetTicks(), so the per-tick dt is constant
// and the simulation is independent of wall-clock. Off by default; the engine
// carries no default step (the caller supplies it). Default builds and any run that
// does not call Timer_EnableFixedDt() are byte-for-byte unaffected. See docs/CONTROL.md.
void Timer_EnableFixedDt(U32 dt_ms); // arm fixed-dt; seeds the virtual clock to now
// Hand the clock back to SDL_GetTicks(). For a step armed mid-session by something that
// ends -- a recording -- rather than by a flag that owns the whole run: without it the
// session keeps advancing game time by dt per frame with nothing pacing it, so the game
// runs at whatever rate it renders at for as long as it lasts. TimerRefHR is left where
// it has reached; only the source of new time changes. Inert if not armed.
void Timer_DisableFixedDt(void);
void Timer_FixedDtAdvance(); // advance the virtual clock by dt_ms (once per tick)
S32 Timer_FixedDtActive();
S32 Timer_FixedDtValue(void); // armed step in ms, 0 when not armed
U32 Timer_ClockSource(void);  // what ManageTime would read right now
// Called once per presented frame (BoxBlit). The first present after each
// Timer_FixedDtAdvance() is free (it is the main-loop render the tick already paid
// for); every additional present in the same tick steps the virtual clock by dt_ms.
// This is how modal inner loops (DoFoundObj, messages, menus) — which present frames
// without going through the main-loop tick hook — keep the clock moving instead of
// deadlocking on a TimerRefHR deadline. Inert until the first tick advance, so boot
// presents do not move the clock. Non-fixed-dt runs are byte-for-byte unaffected.
void Timer_FixedDtPresent();
// Mark the next present as an overlay refresh rather than a simulation frame, so it does
// not step the virtual clock. The console redraws every frame while it is open so typing
// is visible (SOURCES/INPUT.CPP); without this that redraw is an extra present and the
// game clock runs at twice the rate for as long as the console is up. Measured in a real
// recorded session: 16 ms a tick until the console opened, 32 ms a tick after it.
// Consumed by the next Timer_FixedDtPresent(). Inert outside fixed-dt.
void Timer_FixedDtOverlayPresent();
// Step the virtual clock by dt_ms for a non-presenting busy-wait that does NOT poll input.
// Some loops (the music volume fades in MUSIC.CPP) spin only on ManageTime() with no frame
// present, waiting for TimerRefHR to cross a deadline; under fixed-dt neither the tick hook
// nor a present fires inside them, so they would spin forever. Call this once per iteration
// of such a loop. Unlike Timer_FixedDtPresent() there is no free first step. Inert outside
// fixed-dt, except that it also drives the session recorder's wait hook, which is what ends
// the same loops under a host-sampled clock the recorder is holding.
void Timer_FixedDtPump();
// The same step for a wait loop that DOES poll input every iteration, which is most of the
// timed screens in GAMEMENU.CPP. Genuinely inert outside fixed-dt, and that is the whole
// difference: the recorder's wait hook exists for a loop that never polls, because nothing
// else hands it a new clock reading, and a loop that polls already gets one per iteration.
// Calling the hook there mints a second step the loop did not need and sleeps out the real
// time it stands for, in loops that run thousands of iterations a second on a host clock --
// measured as a recording that replayed in under a minute before and had not reached its
// first progress line after one.
void Timer_FixedDtPumpPolled();
// Hold the pinned clock to real time: every step the clock hands out costs a step of wall
// time, wherever it is handed out from. Off by default, which is what a batch run wants --
// the point of --fixed-dt for the harness is to finish sooner than real time. A player
// recording a session wants the opposite, because the recording has to be of the game as
// it plays, and a session that races is not one.
//
// Armed here rather than in the caller because pacing per tick, which is the only unit a
// caller outside the timer can see, covers the main loop and misses every modal: a fade,
// a menu or a dialogue runs its own loop that presents and pumps without reaching the
// main-loop tick, and takes as much virtual time as it wants for free. That is the
// too-fast transitions, the menus that scroll several entries a keypress and the dialogue
// that skips itself. Inert outside fixed-dt. Cleared when the clock is disarmed.
void Timer_SetFixedDtPaced(S32 on);

// Refuse the above for the rest of the run: Timer_SetFixedDtPaced(1) then leaves the clock
// unpaced. For a scripted run that records (--no-pace): nobody is playing, the input comes
// from the script, so holding it to real time only makes it slower. What is recorded does
// not change, because the pinned clock hands out the same steps either way.
void Timer_RefusePacing(S32 refuse);

/* Sleep until the wall clock reaches `target`; answers how far ahead of it the call was,
   negative when it was already past. For anything that mints a step of clock and has to
   spend the real time the step stands for. */
S32 Timer_SleepUntil(U32 target);

// Answer the simulation's "is this voice still playing" from the sample's own length on
// the game clock instead of from the mixer. True whenever the pinned clock is armed, and
// separately settable by the recorder, which needs the same answer on a host-sampled
// clock: SOURCES/AMBIANCE.CPP draws its random pan only `if (!IsSamplePlaying(...))`, and
// that draw comes from the one random stream actor behaviour uses, so a voice that
// outlives its recording by a frame moves every actor decision after it.
void Timer_SetSimAudioClock(S32 on);
S32 Timer_SimAudioClock(void);

// --- Fixed simulation timestep (production, issue #358) ----------------------
// Movement/animation is only correct near ~60 fps because locomotion is baked into
// animation keyframes advanced once per rendered frame (see docs/MOVEMENT_FRAMERATE.md).
// This scheduler decouples the simulation rate from the render rate: given the real
// wall-clock elapsed since the last rendered frame, it returns how many fixed dt-sized
// simulation steps to run this frame, carrying the sub-step remainder so movement over
// game-time is invariant to the frame rate.
//
// Timer_FixedStepCount is the pure core (no clock, no globals): fold `elapsedMs` into
// `*accMs` and return the step count, clamped to `maxSteps` (a spiral-of-death guard;
// pass a negative value for no clamp). On clamp the backlog beyond the clamp is dropped,
// keeping only the sub-dt remainder. Post-condition: `*accMs < dt`. Unit-tested directly.
// #358: the game clock the last simulated sub-step ran at -- the accumulator
// Timer_PlanSimSteps carries between frames. Simulation state, not a clock reading: it
// decides where this frame's sub-step boundaries fall, so two runs that agree on
// TimerRefHR to the millisecond still simulate differently if they disagree here. Lives
// beside TimerRefHR because a session that hands over one has to hand over both, and
// because the function that owns it is in this file.
extern U32 LastSimRefHR;

S32 Timer_FixedStepCount(U32 *accMs, U32 elapsedMs, U32 dt, S32 maxSteps);

// Plan one rendered frame of the production sub-step loop (SOURCES/PERSO.CPP MainLoop). Pure:
// no clock read, no globals. Given the frame's game clock `now` (TimerRefHR) and the game-time
// `lastSim` of the last simulated sub-step, return how many fixed `dt`-ms sub-steps to run this
// frame and, via the out-params, the anchor and the next `lastSim`:
//   *baseRefOut  -- sub-step k (0-based) runs at clock *baseRefOut + (k+1)*dt.
//   *lastSimOut  -- the caller writes this back to LastSimRefHR (carries the sub-dt remainder).
// Cases (the whole point of the fixed-timestep fix, issue #358):
//   0 steps, lastSim unchanged  -- rendering faster than the sim rate (elapsed < dt): skip and
//                                  re-present, the remainder carries in the lastSim gap.
//   0 steps, lastSim = now      -- the game clock rewound (a modal SaveTimer restore): re-anchor.
//   1 step,  grid re-anchored   -- elapsed > maxSteps*dt (first frame / load / cube jump / below
//                                  the catch-up floor): drop the backlog, step once at `now`.
//   N steps                     -- elapsed = N*dt (+remainder): sub-step so a long frame advances
//                                  the animation the correct amount instead of losing it.
// The normal-path count+carry delegates to Timer_FixedStepCount, so that tested core is the
// engine here. At dt == 16 and elapsed == 16 this returns exactly 1 step (the historical
// per-frame path, byte-for-byte). dt <= 0 (throttle off) returns 1 and leaves lastSim alone.
S32 Timer_PlanSimSteps(U32 now, U32 lastSim, S32 dt, S32 maxSteps, U32 *baseRefOut, U32 *lastSimOut);

// Promote a throttle-skip into a single delivered step when a one-frame game event is pending
// this frame (issue #358). `plannedSteps` is Timer_PlanSimSteps' result; `pending` is non-zero
// when the caller has a discrete event that the object loop must consume this frame (an inventory
// item used this frame, consumed by LF_USE_INVENTORY in DoLife). If the frame already runs a step
// (plannedSteps > 0) or nothing is pending, the plan is returned untouched. Otherwise the skip is
// promoted to one step at `now`: the sub-step grid is re-anchored to `now - dt` (so the step runs
// at `now`) and `*lastSimOut` to `now`, so the event is delivered without the throttle swallowing
// it on high-refresh displays. Pure and unit-tested; the main loop's event-delivery guard lives
// here rather than in the throttle math. See SOURCES/PERSO.CPP and docs/MOVEMENT_FRAMERATE.md.
S32 Timer_ForceStepIfPending(S32 plannedSteps, S32 pending, U32 now, S32 dt, U32 *baseRefOut,
                             U32 *lastSimOut);

void ManageTime();
void HandleEventsTimer(const PlatformEvent *event);

/* Keep the clock running when the window loses focus. Set by the control harness for a
   batch run; leave off for a player, who expects the game to pause when tabbed away. */
void Timer_SetIgnoreFocus(S32 ignore);

// -----------------------------------------------------------------------------
#define ManageSystem()  \
    {                   \
        ManageEvents(); \
        ManageTime();   \
    }

// =============================================================================
#ifdef __cplusplus
}
#endif
