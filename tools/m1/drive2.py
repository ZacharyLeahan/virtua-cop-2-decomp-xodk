#!/usr/bin/env python3
"""Memory-reading aiming bot for recording whole courses (runs on the droplet, DISPLAY from env).

  drive2.py play SECONDS [--pid PID]

Unlike drive.py (screenshots + colour search) this reads the running game's memory through /proc/PID/mem
(PPJ2DD.EXE is a 32-bit Wine process, so a Windows virtual address is a file offset):
  g_gameMode 0x4cf1b4 (i16), arcade sub-state 0x4cf120 (i16), tick 0x4cf168
  player 1 cursor  i16 x,y at 0x52b904 / 0x52b906   (game units: x -176..176, y -120..120, centre = 0,0)
  enemy pool 0x52bbe0, 10 x 0x5d0 bytes: +0 active, +0xb shootable, +0x98/+0x9c f32
  screen x,y of the actor in the same units as the cursor (FUN_00415d70-ish marker code adds 176/120)
  course cleared bits 0x4dcdaf (bit N = course N done; 0xf = all four -> end card)
Pointer motion is relative game input: the bot moves the X pointer by a damped fraction of the error and waits
two ticks, i.e. closed loop on the true cursor position. Shots are fired only when the cursor is on the target;
reload after 5 shots. Outside sub-state 9 (gameplay) it presses Start/click now and then so that CONTINUE?,
results, ranking and name entry advance; at name entry (sub 16/17) it shoots letters then confirms with Start.
Writes a mode/sub-state transition log to stdout.
Needs the game's own free-play settings (vcop2.ini [GameSetting] Continue=10, 1PLife=9) to survive a course.
DRIVE_FAST=1 shrinks the sleeps for a REALTIME=0 (max-speed) recording; DRIVE_DEBUG=1 prints the actor table.
"""
import os, subprocess, sys, time, struct, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import drive as D

FAST = bool(os.environ.get("DRIVE_FAST"))
S_WAIT = 0.008 if FAST else 0.07
S_HOLD = 0.03 if FAST else 0.09
S_CTR = 0.01 if FAST else 0.1

def find_pid():
    me = os.environ.get("WINEPREFIX", "")
    for p in subprocess.run(["pgrep", "-x", "PPJ2DD.EXE"], capture_output=True, text=True).stdout.split():
        try:
            env = open("/proc/%s/environ" % p, "rb").read().split(b"\0")
        except OSError:
            continue
        if not me or ("WINEPREFIX=" + me).encode() in env:
            return int(p)
    raise SystemExit("no game process")

class Mem:
    def __init__(self, pid): self.f = open("/proc/%d/mem" % pid, "rb", 0)
    def rd(self, a, n):
        self.f.seek(a); b = self.f.read(n)
        if len(b) < n: raise IOError("short read at %#x" % a)
        return b
    def i16(self, a): return struct.unpack("<h", self.rd(a, 2))[0]
    def i32(self, a): return struct.unpack("<i", self.rd(a, 4))[0]

def actors(m):
    blob = m.rd(0x52bbe0, 10 * 0x5d0)
    out = []
    for i in range(10):
        b = blob[i * 0x5d0:(i + 1) * 0x5d0]
        if b[0] != 1: continue
        x, y = struct.unpack_from("<ff", b, 0x98)
        out.append(dict(i=i, x=x, y=y, tgt=b[0x550], st=b[0x4ce], vis=b[0xa0], ty=b[1], sh=b[0xb], hp=b[0x4d7],
                        boss=(b[0x4ce] & 0x38) == 0x18))
    return out

# The actor's reported screen position is not always where its model is drawn (sliding or falling soldiers,
# camera shake), so the shots sweep a small pattern around it (game units).
JIT = [(0, 0), (0, -18), (-18, -9), (18, -9), (0, 14), (-26, -26), (26, -26), (0, -34), (-12, 12), (12, 12), (-30, 0), (30, 0)]
# Bosses (Enemy.kind & 0x38 == 0x18) are vehicles/tanks: Enemy.shootable is 0 (the enemy hit test is off) but the
# player still damages them by shooting their attached StageObj's hit spheres, which sit around the same root. Sweep a
# wider grid and never blacklist them (they need ~100 hits: see FUN_004262a0 / FUN_00427d90, DAT_004cf90e).
JITBOSS = [(0, 0), (0, -18), (0, 18), (-18, 0), (18, 0), (-30, -18), (30, -18), (-30, 18), (30, 18),
           (-44, 0), (44, 0), (0, -40), (0, 40), (-16, -34), (16, -34), (-16, 34), (16, 34)]

def click_btn(n, hold=None):
    hold = S_HOLD if hold is None else hold
    D.xd("mousedown", n); time.sleep(hold); D.xd("mouseup", n)

def play(secs, pid):
    m = Mem(pid)
    t_end = time.time() + secs
    last = None; shots = 0; tgt = None; bl = {}; lastss = None; tshots = 0; lastkey = 0; lastname = 0
    st = dict(volleys=0, shots=0, reloads=0, recentres=0)
    lastcur = None; curtick = 0; lasthome = -1; recentres = 0
    ttick = 0; t0 = time.time(); seen7 = False; left = None; lastcleared = None
    try:
        while time.time() < t_end:
            mode, sub, tick = m.i16(0x4cf1b4), m.i16(0x4cf120), m.i32(0x4cf168)
            if (mode, sub) != last:
                print("t=%.0fs tick=%d mode=%#x sub=%d" % (time.time() - t0, tick, mode, sub), flush=True)
                last = (mode, sub)
            if mode == 7:
                sc = m.i32(0x4cf164)
                cl = m.rd(0x4dcdaf, 1)[0]
                if cl != lastcleared:
                    print("   tick=%d cleared=%#x" % (tick, cl), flush=True); lastcleared = cl
                if sc:
                    ss = (m.i16(sc + 0x18), m.rd(sc + 0xb, 1)[0])
                    if ss != lastss:
                        print("   tick=%d course=%d sel=%d" % (tick, ss[0], ss[1]), flush=True); lastss = ss
                seen7 = True; left = None
            elif seen7 and mode < 7:                         # back at the title after the course: done
                left = left or time.time()
                if time.time() - left > 3: print("left arcade mode at tick %d" % tick, flush=True); break
            if mode != 7 or sub != 9:
                now = time.time()
                if mode == 7 and sub in (16, 17):            # name entry: shoot letters, then Start to confirm
                    if now - lastname > 0.8:
                        x = 120 + (int(tick) % 5) * 80
                        D.xd("mousemove", x, D.YOFF + 180); time.sleep(S_CTR)
                        click_btn(1)
                        D.xd("key", "--delay", 60, "space")
                        lastname = now
                # continue (12/13), ranking (18/19), results (24/25): Start + click.  Leave the course
                # select (1..8) alone: it times out to FILE 1 (Beginner) by itself.
                elif now - lastkey > 1.2 and (mode != 7 or sub in (12, 13, 18, 19, 24, 25)):
                    D.xd("key", "--delay", 60, "space"); click_btn(1); lastkey = now
                time.sleep(S_WAIT); continue
            cx, cy = struct.unpack("<hh", m.rd(0x52b904, 4))
            bl = {k: v for k, v in bl.items() if v > tick}
            # only shootable ones (Enemy.shootable +0xb == 1): enemies waiting off the bottom edge (state 0x15)
            # are visible but unshootable and their y (~110) is outside the pointer's reach, which used to stall.
            # Bosses are the exception: shootable is 0 but they are damaged through their StageObj hit spheres.
            cand = [a for a in actors(m) if a["vis"] and not a["st"] & 0xc0 and a["i"] not in bl
                    and abs(a["x"]) < 168 and abs(a["y"]) < 100
                    and (a["sh"] == 1 or a["boss"])]
            cur = next((a for a in cand if a["i"] == tgt), None)
            if tgt is not None and ((cur is None) or (not cur["boss"] and (tshots > 40 or tick - ttick > 240))):
                if cur is not None and not cur["boss"]: bl[tgt] = tick + 90
                tgt = None
            if tgt is None and cand:
                ttick = tick
                a = min(cand, key=lambda a: (0 if a["boss"] else 1, (a["st"] & 7) != 7, (a["x"] - cx) ** 2 + (a["y"] - cy) ** 2))
                tgt = a["i"]; tshots = 0
            a = next((a for a in cand if a["i"] == tgt), None)
            px, py = D.pointer()
            # keep the X pointer off the window edges (DirectInput sees no relative motion once it is clamped)
            # and re-centre it when the game cursor has not moved for ~60 ticks
            if (cx, cy) != lastcur: lastcur = (cx, cy); curtick = tick
            MG = 70
            if (tick - curtick > 60 and tick != lasthome) or not (MG < px < D.W - MG and D.YOFF + MG < py < D.YOFF + D.H - MG):
                D.xd("mousemove", D.W // 2, D.YOFF + D.H // 2); time.sleep(S_CTR)
                D.xd("mousemove_relative", "--", 3, 2); time.sleep(S_CTR)
                recentres += 1; curtick = tick; lasthome = tick
                if recentres % 20 == 1: print("recentre #%d tick=%d cur=%s ptr=%s" % (recentres, tick, (cx, cy), (px, py)), flush=True)
                continue
            if os.environ.get("DRIVE_DEBUG") and tick % 30 == 0:
                print("dbg tick", tick, "cur", (cx, cy), "ptr", (px, py), "tgt", tgt, [(q["i"], round(q["x"]), round(q["y"]), q["tgt"], q["st"], q["vis"], q["ty"]) for q in actors(m)], flush=True)
            if a is None:                                   # nothing to shoot: drift to the centre, reload
                dx, dy = -cx, -cy
                if abs(dx) > 20 or abs(dy) > 20:
                    D.xd("mousemove", D.clamp(px + int(dx * 0.7), 4, D.W - 4), D.clamp(py + int(dy * 0.7), D.YOFF + 4, D.YOFF + D.H - 4))
                time.sleep(S_WAIT); continue
            sweep = JITBOSS if a["boss"] else JIT
            ox, oy = sweep[tshots % len(sweep)]
            dx, dy = a["x"] + ox - cx, a["y"] + oy - cy
            if abs(dx) < 9 and abs(dy) < 9:
                if shots >= 5:
                    click_btn(3); st["reloads"] += 1; shots = 0; time.sleep(0.25 if not FAST else 0.05)
                click_btn(1); shots += 1; tshots += 1; st["shots"] += 1; time.sleep(0.06 if not FAST else 0.012)
            else:
                k = 0.7
                sx = D.clamp(px + int(dx * k * 1.0), 4, D.W - 4); sy = D.clamp(py + int(dy * k * 1.0), D.YOFF + 4, D.YOFF + D.H - 4)
                D.xd("mousemove", sx, sy); time.sleep(S_WAIT)
    except (IOError, OSError, struct.error) as e:
        print("memory read failed (%r); game process gone" % e, flush=True)
    st["recentres"] = recentres
    return st

def nav(secs=60):
    """Click until the title menu fires Arcade Game (mode 7).  Needed for a REALTIME=0 recording: the
    attract/title cycle runs far too fast for fixed-sleep clicks (drive.py click/select).  Once mode 7 is
    reached the course select is left to time out (FILE 1 = Beginner)."""
    m = Mem(find_pid())
    t_end = time.time() + secs
    last = None; t0 = time.time()
    while time.time() < t_end:
        mode, sub = m.i16(0x4cf1b4), m.i16(0x4cf120)
        if (mode, sub) != last:
            print("nav t=%.1f mode=%#x sub=%d" % (time.time() - t0, mode, sub), flush=True); last = (mode, sub)
        if mode == 7:
            print("nav: arcade reached", flush=True); return True
        # Only tiny RELATIVE moves: an absolute mousemove drags the game's own cursor down onto
        # "Proving Ground" (mode 0xc).  Nudging up keeps the top entry "Arcade Game" highlighted.
        D.xd("mousemove_relative", "--", 1, 0)
        D.xd("mousemove_relative", "--", 0, -12)
        time.sleep(0.03)
        click_btn(1, 0.05)
        time.sleep(0.15)
    return False

if __name__ == "__main__":
    pid = int(sys.argv[sys.argv.index("--pid") + 1]) if "--pid" in sys.argv else find_pid()
    if sys.argv[1] == "play": print(play(float(sys.argv[2]), pid))
    elif sys.argv[1] == "nav": print(nav(float(sys.argv[2]) if len(sys.argv) > 2 else 60))
