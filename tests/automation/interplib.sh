# shellcheck shell=bash
# Shared helpers for the fixtures about the picture between two simulation steps (gfx_interp).
#
# Each works on a `rendertrace` run: one log line per rendered frame, with where the hero is drawn
# (`pos`), where the simulation has him (`sim`), and the places on the screen of the hero (`scr`) and
# of a point that stands still in the world (`ground`, which shows how the view moves). At
# --fixed-dt 4 three frames in four have no simulation step, as on a display of 240 frames a second.

INTERP_SAVES="$REPO/tests/savegame/corpus/saves/steam_classic_2023"

# interp_precheck <corpus save>... -- everything these fixtures need, on top of the usual precheck.
interp_precheck() {
    local s
    precheck
    for s in "$@"; do
        [ -f "$INTERP_SAVES/$s.LBA" ] || skip "fixture missing: $s.LBA"
    done
    case "$(ctl_headless --exec 'varlist' --tick 2 --exit 2>/dev/null)" in
        *gfx_interp*) ;;
        *) skip "binary has no gfx_interp setting" ;;
    esac
}

# interp_run <folder> <corpus save> <gfx_interp> <commands> [engine args...]
#
# One run, with a settings folder of its own: the cfg written at the end of a run carries every
# setting into the next one. The log is <folder>/adeline.log and the state at the end
# <folder>/state.json; out.txt is what the console printed.
interp_run() {
    local dir="$1" save="$2" on="$3" cmds="$4"
    shift 4
    mkdir -p "$dir"
    cp "$INTERP_SAVES/$save.LBA" "$dir/start.LBA" || fail "cannot copy the save $save"
    LBA2_USER_DIR="$dir" ctl_headless --load "$dir/start.LBA" \
        --exec "gfx_interp $on; rendertrace 1; $cmds" "$@" \
        --dump-state "$dir/state.json" --exit > "$dir/out.txt" 2> "$dir/err.txt" || fail "run $dir failed: exit $?"
    grep -q '\[rendertrace\] frame' "$dir/adeline.log" || fail "no rendertrace lines in $dir"
}

# interp_ask <question> <run folder>... -- a reading of one or two runs, as one line of numbers.
#
#   smooth <run> <from> <to>
#           over those frames: "<frames that draw him where the last one did, %> <hero> <ground>
#           <hero on the ground> <longest step of the simulation>". The middle three are how much each
#           shakes on the screen, in hundredths of a pixel: how far a frame has it from the mean of the
#           frames 32 ms either side of it.
#   between <run>
#           the number of frames that draw him somewhere the simulation does not have him.
#   trace <off run> <on run>
#           "same", or the first frame whose line is not the same in both.
#   state <off run> <on run>
#           "same", or the first few values of the state dumps that are not.
#   putat <on run> <least distance> <first frame>
#           the hero's first step longer than that, from that frame on: "<distance> <frames drawn from
#           it on, until he next moves> <those not at the new place>". "none" when he makes no such step.
#   cutat <off run> <on run> <least pixels> <first frame>
#           the view's first step longer than that: "<pixels> <frames> <those not at the new view>".
interp_ask() {
    python3 - "$@" <<'PY'
import json, math, re, sys
LINE = re.compile(r"\[rendertrace\] frame (\d+) t=(\d+) step=(\d+) pos=\((-?\d+),(-?\d+),(-?\d+)\) beta=(-?\d+) "
                  r"sim=\((-?\d+),(-?\d+),(-?\d+)\) scr=\((-?\d+),(-?\d+)\) ground=\((\d+),(-?\d+),(-?\d+)\)")

class Frame:
    def __init__(self, m):
        n = [int(g) for g in m.groups()]
        self.num, self.t, self.step = n[0:3]
        self.pos, self.beta, self.sim = tuple(n[3:6]), n[6], tuple(n[7:10])
        self.scr, self.anchor, self.ground = tuple(n[10:12]), n[12], tuple(n[13:15])
        self.line = m.group(0)

def frames(run):
    with open(run + "/adeline.log", encoding="utf-8", errors="replace") as f:
        return [Frame(m) for m in map(LINE.search, f) if m]

def steps(fr):
    """The frames of each simulation step, in order."""
    out = []
    for f in fr:
        if not out or (out[-1][0].step, out[-1][0].sim) != (f.step, f.sim):
            out.append([])
        out[-1].append(f)
    return out

def shake(path, n):
    r = []
    for i in range(n, len(path) - n):
        w = path[i - n:i + n + 1]
        r.append(sum((path[i][c] - sum(q[c] for q in w) / len(w)) ** 2 for c in (0, 1)))
    return round(100 * math.sqrt(sum(r) / len(r)))

ask, args = sys.argv[1], sys.argv[2:]
if ask == "smooth":
    fr = [f for f in frames(args[0]) if int(args[1]) <= f.num < int(args[2])]
    ground, at, last = [], (0, 0), None
    for f in fr:  # a new number is a new point: the path goes on from where the last one was
        if last and last.anchor != f.anchor:
            at = (at[0] + last.ground[0] - f.ground[0], at[1] + last.ground[1] - f.ground[1])
        ground.append((at[0] + f.ground[0], at[1] + f.ground[1]))
        last = f
    scr = [f.scr for f in fr]
    n = round(32 / (fr[1].t - fr[0].t))
    print(100 * sum(a.pos == b.pos for a, b in zip(fr, fr[1:])) // (len(fr) - 1), shake(scr, n), shake(ground, n),
          shake([(s[0] - g[0], s[1] - g[1]) for s, g in zip(scr, ground)], n),
          round(max(math.dist(a.sim, b.sim) for a, b in zip(fr, fr[1:]))))
elif ask == "between":
    print(sum(f.pos != f.sim for f in frames(args[0])))
elif ask == "trace":
    a, b = frames(args[0]), frames(args[1])
    d = [i for i in range(min(len(a), len(b))) if a[i].line != b[i].line]
    print("same" if not d and len(a) == len(b) else "%d and %d frames, first differing %s" % (len(a), len(b), d[:1]))
elif ask == "state":
    def flat(v, p=""):
        if isinstance(v, dict):
            return [x for k in v for x in flat(v[k], p + "/" + k)]
        if isinstance(v, list):
            return [x for i, y in enumerate(v) for x in flat(y, p + "[%d]" % i)]
        return [(p, v)]
    # What a run reads off the machine, and the log, which has the trace itself in it.
    skip = ("/fps", "/clock_src_ms", "/wall_ms", "/log")
    a, b = ({k: v for k, v in flat(json.load(open(r + "/state.json", encoding="utf-8"))) if not any(s in k for s in skip)}
            for r in args)
    d = [k for k in sorted(set(a) | set(b)) if a.get(k) != b.get(k)]
    print("same" if a and not d else "%d values differ: %s" % (len(d), "; ".join("%s %s/%s" % (k, a.get(k), b.get(k)) for k in d[:4])))
elif ask == "putat":
    st = steps(frames(args[0]))
    for a, b in zip(st, st[1:]):
        d = math.dist(a[0].sim, b[0].sim)
        if d > int(args[1]) and b[0].num >= int(args[2]):
            print(round(d), len(b), sum(f.pos != f.sim for f in b))
            break
    else:
        print("none")
elif ask == "cutat":
    off, on = steps(frames(args[0])), steps(frames(args[1]))
    for i in range(1, min(len(off), len(on))):
        a, b = off[i - 1][-1], off[i][-1]
        d = math.dist(a.ground, b.ground)
        if a.anchor == b.anchor and d > int(args[2]) and b.num >= int(args[3]):
            print(round(d), len(on[i]), sum(f.ground != b.ground for f in on[i]))
            break
    else:
        print("none")
PY
}
