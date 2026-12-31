# Engine timing

Clocks, locks, and the game-clock vs wall-clock distinction. Read this before touching
`LIB386/SYSTEM/TIMER.CPP` or adding a `LockTimer`/`SaveTimer` call site. Companion to
[LIFECYCLES.md](LIFECYCLES.md) (which gives the main-loop call order) and
[FIXED_DT_PLAN.md](plan/FIXED_DT_PLAN.md) (which is the harness-only deterministic overlay).

Truth hierarchy: code > this document > external sources.

## The two clocks

The engine maintains two parallel `U32` millisecond clocks (`LIB386/SYSTEM/TIMER.CPP`):

| Variable | Meaning | Who reads it |
|---|---|---|
| `TimerSystemHR` | Wall clock. Snapshot of `SDL_GetTicks()` taken inside `ManageTime()`. | FPS calc, present pacing, palette and music fades and the other waits that read no event, anywhere "how long has the host been running" matters. |
| `TimerRefHR` | Game clock. Advances by wall-clock delta only when *unlocked*. | Animation interpolation (`Obj.Time`), `DoTrack` script delays, zone timers, RNG seeding at `ChangeCube`. |

The distinction matters: any pause/render/modal subloop that should freeze game time pauses
`TimerRefHR` but lets `TimerSystemHR` keep ticking. The fixed-dt deterministic mode
([FIXED_DT_PLAN.md](plan/FIXED_DT_PLAN.md)) replaces `SDL_GetTicks()` with a virtual clock that
only advances on explicit tick events, so both `TimerSystemHR` and `TimerRefHR` become
reproducible byte-for-byte.

## Internal state

| Variable | Role |
|---|---|
| `LastTime` | The most recent `TimerSystemHR` an *unlocked* `ManageTime()` saw. The next unlocked call computes `TimerRefHR += TimerSystemHR - LastTime`, then updates `LastTime` to the new `TimerSystemHR`. While locked, both `TimerRefHR` and `LastTime` are held frozen; `UnlockTimerDropping()` moves `LastTime` to now as it releases. |
| `MemoTimerRefHR` | Snapshot of `TimerRefHR` taken by the outermost `SaveTimer()`. The outermost `RestoreTimer()` *assigns* `TimerRefHR` back to this snapshot (see below). |
| `TimerLock` | Lock depth counter. Incremented by `LockTimer()`, decremented by `UnlockTimer()`. `ManageTime()` skips the `TimerRefHR`/`LastTime` updates while `TimerLock > 0`. |
| `CmptMemoTimerRef` | `SaveTimer/RestoreTimer` nesting counter. Only the outermost pair runs the snapshot/restore. |
| `LastEvaluate` | Sliding-window anchor for the FPS calc inside `ManageTime` (window is `FPS_EVAL_WINDOW_MS`, 250 ms, so `NbFramePerSecond` recomputes ~4×/s). Independent of `LastTime`. A backwards clock jump relative to this anchor re-anchors it rather than freezing the counter. |

`FixedDt*` state (off by default; see [FIXED_DT_PLAN.md](plan/FIXED_DT_PLAN.md)) overlays a
virtual clock source on `TimerSystemHR` for harness determinism.

## Lock vs Save — they are *not* the same

This is the most-common rake to step on. Both look like "pause and resume," only one is.

| Pattern | Outermost-entry behaviour | Outermost-exit behaviour | Net effect on game clock |
|---|---|---|---|
| `LockTimer` / `UnlockTimer` | Snapshot `LastTime`. | Resume `LastTime` from where it was. Next `ManageTime` credits the full elapsed wall time to `TimerRefHR`. | **Transparent**: the locked interval is invisible to game logic but the game clock catches up afterwards. |
| `SaveTimer` / `RestoreTimer` | Snapshot `TimerRefHR` into `MemoTimerRefHR`. | `TimerRefHR = MemoTimerRefHR`. Elapsed wall time is **discarded**. | **Rewind**: the locked interval is invisible *and* the game clock acts as if it never happened. |

Choose by intent:

- **Wrapping a synchronous render or a brief CPU window where game time should pause and
  then resume correctly**: `LockTimer/UnlockTimer`. Example: the full-redraw path in
  `AffScene` ([SOURCES/OBJECT.CPP](../SOURCES/OBJECT.CPP)).
- **Wrapping a modal subloop (menu, dialogue, paused message) that should leave the game
  clock exactly where it found it**: `SaveTimer/RestoreTimer`. Example:
  `GamePaused` ([SOURCES/PERSO.CPP](../SOURCES/PERSO.CPP)), around the pause/clover dialog.

`SaveTimer/RestoreTimer` discarding time is intentional, not a bug. `LockTimer/UnlockTimer`
*used* to discard time too — see the history section below.

The pause while the window is in the background is a lock that drops its interval.
`HandleEventsTimer` ([LIB386/SYSTEM/TIMER.CPP](../LIB386/SYSTEM/TIMER.CPP)) locks on focus loss and
releases with `UnlockTimerDropping` on focus gain, which moves `LastTime` to now first, so the time
away never reaches `TimerRefHR`, as with the original's pause, where every lock dropped its interval.
A plain lock there would credit the whole absence on the next `ManageTime`: every deadline on the game
clock (a script's wait, a door) would end at once, and whatever moves at a speed would cover the whole
absence in one frame, a lift mid-ride (`GetDeltaMove`, [LIB386/3D/MOVE.CPP](../LIB386/3D/MOVE.CPP))
thrown that far past its stop. It releases only the lock it took, so a focus gain never frees a lock
held around work (`tests/timer/test_focus_pause.cpp`).

## `ManageTime` and the call-site population

`ManageTime()` is the only function that *accumulates* into `TimerRefHR`. It is not the only
one that writes it. The difference is what matters for anything observing the clock: see
"Direct writers" below. The body (`ManageTime` in `LIB386/SYSTEM/TIMER.CPP`):

```c
void ManageTime() {
    U32 nowSample = FixedDtActive ? FixedDtNow : SDL_GetTicks();
    Record_ClockHook(&nowSample);
    TimerSystemHR = nowSample;

    if (!TimerLock) {
        TimerRefHR += TimerSystemHR - LastTime;
        LastTime = TimerSystemHR;
    }

    // FPS calc against LastEvaluate ...
}
```

The reading is offered to `Record_ClockHook` *before* it becomes `TimerSystemHR`, which is how
a replay substitutes a recorded clock without the rest of the engine knowing. The hook is a weak
symbol with an empty default beside the call, so LIB386 carries no dependency on SOURCES.

Note that `LastTime` is updated inside the same `!TimerLock` guard as the accumulation. Both are
skipped while locked, so a lock holds the game clock still *and* preserves the delta source that
the next unlocked call will measure from.

### Direct writers

Eight sites assign `TimerRefHR` outright rather than accumulating into it. A lock does not stop
them and `Record_ClockHook` never sees them, so anything that observes or reproduces the clock
has to account for them separately:

| Writer | What it does |
|---|---|
| `RestoreTimer` (`LIB386/SYSTEM/TIMER.CPP`) | Assigns `MemoTimerRefHR` back, at the outermost bracket only. Calls `ManageTime` first, so unlocked the delta source is refreshed and the rewind is clean; locked, `ManageTime` does nothing and `LastTime` is left stale, and the next unlocked call banks the interval the rewind was meant to discard. |
| `SetTimerHR` (`LIB386/SYSTEM/TIMER.CPP`) | Sets the clock to a caller-supplied value. |
| `Timer_EnableFixedDt` (`LIB386/SYSTEM/TIMER.CPP`) | Zeroes it when seeding the virtual clock, and forces `LastTime` to agree. |
| `MainLoop` (`SOURCES/PERSO.CPP`), two sites | Drives the clock across a fixed simulation step and lands it on the final reference. |
| `GamePlayCredits` (`SOURCES/CREDITS.CPP`), two sites | Swaps between a simulated credits clock and the real reference. |
| `BeginDemoSlide` (`SOURCES/GAMEMENU.CPP`) | Zeroes it, as defence-in-depth for clock-derived state on the demo path. |

`LastTime` likewise has writers outside `ManageTime`: `InitTimer`, `UnlockTimerDropping`,
`Timer_EnableFixedDt` and `Timer_DisableFixedDt`, all in `LIB386/SYSTEM/TIMER.CPP`, each resyncing
it so that the next delta is not a jump.

There are ~100 `ManageTime()` call sites across the engine. Most are inside modal/wait
loops that pump the clock manually because the main loop's `ManageSystem()` macro
([LIB386/H/SYSTEM/TIMER.H](../LIB386/H/SYSTEM/TIMER.H)) isn't reached during a modal. Examples:

| File | Use case |
|---|---|
| `SOURCES/PERSO.CPP` (`MainLoop`) | Once per tick via `ManageSystem()` at the top of the loop body. |
| `SOURCES/AMBIANCE.CPP`, `SOURCES/MESSAGE.CPP`, `SOURCES/INVENT.CPP` | Modal subloops pump the clock while waiting for input or for an animation to finish. |
| `SOURCES/MUSIC.CPP` | Music fade-out loops; under fixed-dt these use `Timer_FixedDtPump` to step the virtual clock without a present. |
| `LIB386/SVGA/SDL.CPP`, `LIB386/SYSTEM/TIMER.CPP` | Internal callers from `LockTimer`/`SaveTimer`/`SetTimerHR`. |

If you add a new modal/wait loop, pump `ManageTime` (and call `Timer_FixedDtPump` if you
also want the loop to terminate under fixed-dt). `PauseMusic`
([SOURCES/MUSIC.CPP](../SOURCES/MUSIC.CPP)) is the canonical fade pattern.

## Fixed-dt mode (harness only)

Inert in default builds. When `Timer_EnableFixedDt(dt_ms)` is called (from
`Control_Begin` when the harness sees `--fixed-dt`):

- `TimerSystemHR` reads `FixedDtNow` instead of `SDL_GetTicks()`.
- `Timer_FixedDtAdvance()` is called once per main-loop tick from the control hook,
  incrementing `FixedDtNow` by `dt`.
- `Timer_FixedDtPresent()` is called from `BoxBlit`; the first present after each
  `Timer_FixedDtAdvance()` is "free" (the main-loop render already paid for it). Every
  additional present in the same tick advances `FixedDtNow` by `dt` — that's how modal
  subloops avoid deadlocking on a `TimerRefHR` deadline.
- `Timer_FixedDtPump()` advances `FixedDtNow` without a present, for non-presenting
  busy-waits. It is also where a session recording mints a step of the clock it is holding,
  for the same reason and to the same end: see [RECORDING.md](RECORDING.md).
- `Timer_FixedDtOverlayPresent()` marks the next present as an overlay refresh, so it
  neither advances `FixedDtNow` nor spends the tick's free present.

### An overlay is not a frame

The console redraws every frame while it is open, so typing is visible
([SOURCES/INPUT.CPP](../SOURCES/INPUT.CPP)). In play the main loop's own present carries it: the
poll marks the whole screen for that present and makes none itself. A modal may draw nothing in an
iteration, so there the poll presents, and beside a present of the modal's own that is two in one
iteration.

Counted as a frame, that redraw ran **the game clock at double rate for as long as the console was
open**. Anything driven by `TimerRefHR` (animation frames, script waits, fades) ran twice as fast
with it.

Found through a session recording, which stores the clock per tick and so states the
problem outright: 16 ms a tick until the console opened, 32 ms a tick from there to the
end of the session.

Hence the overlay marker. Both halves of it matter: an overlay present must not advance
the clock, and it must not spend the free present either, because the frame's own render
may still follow and would then pay the step the overlay dodged. `tests/timer` covers both,
including that a real modal present in the same tick still advances the clock, so nothing
that relied on the clock moving inside an inner loop changed.

Result: `--dump-state` is byte-identical across repeated harness runs. The host wall
clock has zero influence. See [FIXED_DT_PLAN.md](plan/FIXED_DT_PLAN.md) for the design rationale
and [CONTROL.md](CONTROL.md) for the CLI surface.

## History — the 1997 `ManageTime` bug

A latent bug lived in `ManageTime` from the 1997 retail release until 2026-05.

The original Adeline source (`LIB386/SYSTEM/TIMERWIN.CPP` in the initial public
commit `333929ab`, 2021-10-27) updated `LastTime` *unconditionally* — outside the
`if (!TimerLock)` guard:

```c
if (!TimerLock) {
    TimerRefHR += TimerSystemHR - LastTime;
}
LastTime = TimerSystemHR;  // unconditional
```

Effect: any `ManageTime()` call inside a Lock or Save window (audio, input, animation,
modal pumps — ~100 sites) bumped `LastTime` to the current wall clock while skipping the
`TimerRefHR` increment. When the lock released, the next `ManageTime()` saw
`TimerSystemHR - LastTime ≈ 0` and the whole locked interval was discarded from `TimerRefHR`.

**Why retail never noticed.** On bare-metal DOS at 640×480, the `LockTimer` window in
`AffScene`, around the full-redraw path, contained sub-millisecond CPU
work between the lock and the direct-to-VGA blit. The amount of wall time "lost" per frame
was rounding noise.

**Why the SDL port resurrected it.** The SDL port (PR #3, commit `e29b9bd7`, 2023-01-24)
created `LIB386/SYSTEM/TIMER.CPP` as a byte-for-byte clone of the original logic, with
`timeGetTime()` replaced by `SDL_GetTicks()`. The same window now contained
`BoxBlit` → `UnlockVideoSurface` → `SDL_RenderPresent`, which under SDL3 + GL backbuffer
blocks on vsync for a full refresh period (~16.67 ms at 60 Hz). At native resolution where
vsync becomes the dominant per-frame cost, ~16-17 ms of game-clock advance was discarded
*every frame*. Animations and sim ran at 25-50% real speed; held movement keys felt
unresponsive.

**Local patch first.** PR #50 (`8af40faa7`, 2026-04-08) noticed the symptom on
`FollowCamTerrainFrame` exterior frames and patched it locally in `MainLoop`
([SOURCES/PERSO.CPP](../SOURCES/PERSO.CPP)) with a `SaveTimer`/`RestoreTimer` + wall-clock re-add. The
comment there named the mechanism exactly:

> "save the timer before the render+vsync and restore it after, then add back the real
> wall-clock time elapsed ... This makes the full render+vsync transparent to the game
> clock so hero, NPCs, and rain run at correct speed."

The patch fixed the FollowCam exterior path. Every other Lock/Save site in the engine
still discarded its window's wall time.

**General fix in 2026-05.** Diagnosis with a `perftrace`-style ring-buffer instrumentation
narrowed the leak to one source line (the `LockTimer()` in `AffScene`, called every frame
in the user-facing scene). The fix is one line moved: `LastTime = TimerSystemHR;` moves
*inside* the `if (!TimerLock)` block, so `LastTime` is held frozen across the locked
window and the next unlocked `ManageTime` correctly credits the full wall-clock delta to
`TimerRefHR`. That made the `FollowCamTerrainFrame` workaround redundant, and it was
removed in `002d5af2`; the name survives only in this history and in a comment in
`ManageTime` crediting PR #50.

Self-determinism (`test_demo` at `--fixed-dt 16`, byte-identical reruns) is preserved.
The 5-tick projection-corpus replay drifts on 12/50 saves with active animations in the
window — the drift is the fix working, since animation interpolation now lands at the
correct game-clock time. The corpus golden was regenerated alongside the fix.

## Practical guidance

When adding code that touches the timer, in rough order of how often you'll need each:

1. **Don't wrap rendering in `SaveTimer`.** Use `LockTimer/UnlockTimer`. `Save/Restore`
   *rewinds* the game clock; you almost never want that.
2. **Wrapping a modal subloop (menu, dialogue, paused message)?** Use
   `SaveTimer/RestoreTimer` — the rewind is the point.
3. **Adding `ManageTime()` inside a Lock/Save window** (e.g. you have a busy-wait that
   pumps animation): pre-2026-05 fix, this silently discarded the wall time. Post-fix it
   doesn't, but the standing rule is the same — only pump `ManageTime` inside loops that
   need the game clock to actually move, and call `Timer_FixedDtPump`/`Timer_FixedDtPresent`
   alongside if the loop should also terminate under fixed-dt. The pump is what ends such a
   loop under a session recording too, which holds the clock at the last input poll: a wait
   that does not poll and does not pump never ends there. **Which pump depends on whether the
   loop polls.** `Timer_FixedDtPump` also drives the recorder's wait hook and is for a loop
   that does not poll; a loop calling `MyGetInput` every iteration already gets a fresh
   reading per iteration and wants `Timer_FixedDtPumpPolled`, which mints the fixed-dt step
   and nothing else. Giving a polling wait the unpolled form makes it end early under a
   recording and sleep 16 ms an iteration in a loop that runs thousands a second.
4. **Adding a new modal/wait loop?** Mirror `PauseMusic`
   ([SOURCES/MUSIC.CPP](../SOURCES/MUSIC.CPP)), the fade-out: `SaveTimer()`, loop with
   `ManageTime()` + `Timer_FixedDtPump()`, `RestoreTimer()`. A loop that does not reach
   `ManageEvents()` times itself by `TimerSystemHR`, as that fade does: the window losing the focus
   stops the game clock (`HandleEventsTimer`), only the event pump reads the focus coming back, and
   a wait on `TimerRefHR` that begins in between never ends.
5. **Touching `ManageTime` itself?** Re-run the projection-corpus regression after any
   change to `TimerRefHR`/`LastTime` semantics — the 5-tick golden catches one-frame
   timing drift across 50 diverse saves and is the strongest fixed-dt invariant the
   suite carries today.

## Related

- [LIFECYCLES.md](LIFECYCLES.md) — main loop step order; where `ManageTime` lives in the
  per-tick sequence.
- [CONTROL.md](CONTROL.md) — the CLI control harness; `--fixed-dt`, `--tick`,
  `--dump-state`.
- [FIXED_DT_PLAN.md](plan/FIXED_DT_PLAN.md) — the deterministic-clock design that overlays the
  virtual time source on `TimerSystemHR`.
- [FIXED_DT_RESEARCH.md](plan/FIXED_DT_RESEARCH.md) — Phase 1 research mapping loop classes
  and inventorying every site that reads `TimerRefHR`/`TimerSystemHR`.
- [ENGINE_TICK_POLICY_SURVEY.md](plan/ENGINE_TICK_POLICY_SURVEY.md) -- the four policies that
  decide when the pinned clock mints, measured per modal surface, and the waits that have no
  clock source without one.
- `LIB386/SYSTEM/TIMER.CPP`, `LIB386/H/SYSTEM/TIMER.H` — source of truth for
  everything above.
