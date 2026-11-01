#!/usr/bin/env python3
"""Memory-reading aiming bot for recording whole courses (runs on the droplet, DISPLAY from env).

  drive2.py play SECONDS [--pid PID]

Unlike drive.py (screenshots + colour search) this reads the running game's memory through /proc/PID/mem
(PPJ2DD.EXE is a 32-bit Wine process, so a Windows virtual address is a file offset):
  g_gameMode 0x4cf1b4 (i16), arcade sub-state 0x4cf120 (i16), tick 0x4cf168
  player 1 cursor  i16 x,y at 0x52b904 / 0x52b906   (game units: x -176..176, y -120..120, centre = 0,0)
  enemy pool 0x52bbe0, 10 x 0x5d0 bytes: +0 active, +0x550 targetable (Camera_SelectTargets), +0x98/+0x9c f32
  screen x,y of the actor in the same units as the cursor (FUN_00415d70-ish marker code adds 176/120)
Pointer motion is relative game input: the bot moves the X pointer by a damped fraction of the error and waits
two ticks, i.e. closed loop on the true cursor position. Shots are fired only when the cursor is on the target;
reload after 5 shots. Outside sub-state 9 (gameplay) it presses Start/click now and then so that CONTINUE?,
results, ranking and name entry advance. Writes a mode/sub-state transition log to stdout.
Needs the game's own free-play settings (vcop2.ini [GameSetting] Continue=10, 1PLife=9) to survive a course.
"""
import os, subprocess, sys, time, struct, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import drive as D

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
        self.f.seek(a); return self.f.read(n)
    def i16(self, a): return struct.unpack("<h", self.rd(a, 2))[0]
    def i32(self, a): return struct.unpack("<i", self.rd(a, 4))[0]

def actors(m):
    blob = m.rd(0x52bbe0, 10 * 0x5d0)
    out = []
    for i in range(10):
        b = blob[i * 0x5d0:(i + 1) * 0x5d0]
        if b[0] != 1: continue
        x, y = struct.unpack_from("<ff", b, 0x98)
        out.append(dict(i=i, x=x, y=y, tgt=b[0x550], st=b[0x4ce], vis=b[0xa0], ty=b[1], sh=b[0xb], hp=b[0x4d7]))
    return out

# The actor's reported screen position is not always where its model is drawn (sliding or falling soldiers,
# camera shake), so the shots sweep a small pattern around it (game units).
JIT = [(0, 0), (0, -18), (-18, -9), (18, -9), (0, 14), (-26, -26), (26, -26), (0, -34), (-12, 12), (12, 12), (-30, 0), (30, 0)]

def click_btn(n, hold=0.09):
    D.xd("mousedown", n); time.sleep(hold); D.xd("mouseup", n)

def play(secs, pid):
    m = Mem(pid)
    t_end = time.time() + secs
    last = None; shots = 0; tgt = None; bl = {}; lastss = None; tshots = 0; lastkey = 0; st = dict(volleys=0, shots=0, reloads=0)
    ttick = 0; t0 = time.time(); seen7 = False; left = None
    while time.time() < t_end:
        mode, sub, tick = m.i16(0x4cf1b4), m.i16(0x4cf120), m.i32(0x4cf168)
        if (mode, sub) != last:
            print("t=%.0fs tick=%d mode=%#x sub=%d" % (time.time() - t0, tick, mode, sub), flush=True)
            last = (mode, sub)
        if mode == 7:
            sc = m.i32(0x4cf164)
            ss = (m.i16(sc + 0x18), m.rd(sc + 0xb, 1)[0], m.rd(0x4cf1c0, 0x44)[:0x44].hex()[:0]) if sc else None
            if ss and ss != lastss:
                print("   tick=%d stage=%d scene=%d" % (tick, ss[0], ss[1]), flush=True); lastss = ss
        if mode == 7: seen7 = True; left = None
        elif seen7 and mode < 7:                         # back at the title after the course: done
            left = left or time.time()
            if time.time() - left > 3: print("left arcade mode at tick %d" % tick, flush=True); break
        if mode != 7 or sub != 9:
            now = time.time()
            if mode == 7 and now - lastkey > 1.2:        # continue / results / ranking / name entry: Start + click
                D.xd("key", "--delay", 100, "space"); click_btn(1); lastkey = now
            time.sleep(0.05); continue
        cx, cy = struct.unpack("<hh", m.rd(0x52b904, 4))
        bl = {k: v for k, v in bl.items() if v > tick}
        # only shootable ones (Enemy.shootable +0xb == 1): enemies waiting off the bottom edge (state 0x15) are visible
        # but unshootable and their y (~110) is outside the pointer's reach, which used to stall the bot for ever
        cand = [a for a in actors(m) if a["vis"] and a["sh"] == 1 and not a["st"] & 0xc0 and a["i"] not in bl
                and abs(a["x"]) < 168 and abs(a["y"]) < 100]
        if tgt is not None and (tshots > 40 or tick - ttick > 240 or not any(a["i"] == tgt for a in cand)):
            if tshots > 40 or tick - ttick > 240: bl[tgt] = tick + 90
            tgt = None
        if tgt is None and cand:
            ttick = tick
            # an attacking enemy (state bits 7) first, else the one nearest to the cursor
            a = min(cand, key=lambda a: ((a["st"] & 7) != 7, (a["x"] - cx) ** 2 + (a["y"] - cy) ** 2))
            tgt = a["i"]; tshots = 0
        a = next((a for a in cand if a["i"] == tgt), None)
        px, py = D.pointer()
        if os.environ.get("DRIVE_DEBUG") and tick % 30 == 0:
            print("dbg tick", tick, "cur", (cx, cy), "ptr", (px, py), "tgt", tgt, [(q["i"], round(q["x"]), round(q["y"]), q["tgt"], q["st"], q["vis"], q["ty"]) for q in actors(m)], flush=True)
        if a is None:                                   # nothing to shoot: drift to the centre, reload
            dx, dy = -cx, -cy
            if abs(dx) > 20 or abs(dy) > 20:
                D.xd("mousemove", D.clamp(px + int(dx * 0.7), 4, D.W - 4), D.clamp(py + int(dy * 0.7), D.YOFF + 4, D.YOFF + D.H - 4))
            time.sleep(0.07); continue
        ox, oy = JIT[tshots % len(JIT)]
        dx, dy = a["x"] + ox - cx, a["y"] + oy - cy
        if abs(dx) < 9 and abs(dy) < 9:
            if shots >= 5:
                click_btn(3); st["reloads"] += 1; shots = 0; time.sleep(0.25)
            click_btn(1); shots += 1; tshots += 1; st["shots"] += 1; time.sleep(0.06)
        else:
            k = 0.7
            sx = D.clamp(px + int(dx * k * 1.0), 4, D.W - 4); sy = D.clamp(py + int(dy * k * 1.0), D.YOFF + 4, D.YOFF + D.H - 4)
            D.xd("mousemove", sx, sy); time.sleep(0.07)
    return st

if __name__ == "__main__":
    pid = int(sys.argv[sys.argv.index("--pid") + 1]) if "--pid" in sys.argv else find_pid()
    if sys.argv[1] == "play": print(play(float(sys.argv[2]), pid))
