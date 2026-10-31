#!/usr/bin/env python3
"""xdotool driver for recording gameplay sessions (runs on the droplet, DISPLAY from env).

  drive.py click X Y            DInput needs real motion before a held press (see running-under-wine.md)
  drive.py aim X Y              walk the blue cursor to X,Y (screen coords) using screenshots, then fire
  drive.py key space
  drive.py play SECONDS         closed-loop shooter: finds the enemies' attack rings (yellow/orange/red/green
                                circles drawn around an enemy that is about to fire) and the blue cursor in a
                                screenshot, walks the cursor there and fires; reloads (right button) regularly;
                                presses Start (space) now and then so a CONTINUE? screen is answered.
Not needed for correctness of replays: whatever happens is captured by the input recorder.
"""
import os, random, subprocess, sys, time

W, H, YOFF = 640, 461, 19        # client area of the 640x480 window, below the 19 px menu bar
E = dict(os.environ)
E.setdefault("DISPLAY", ":98")


def xd(*a):
    subprocess.run(["xdotool"] + [str(x) for x in a], env=E, check=False)


def click(x, y, hold=0.4):
    for _ in range(3):
        xd("mousemove", x - 20, y - 10); time.sleep(0.15)
        xd("mousemove", x, y); time.sleep(0.15)
    xd("mousedown", 1); time.sleep(hold); xd("mouseup", 1)


def grab():
    return subprocess.run(["import", "-window", "root", "-crop", "%dx%d+0+%d" % (W, H, YOFF), "-depth", "8", "rgb:-"],
                          env=E, capture_output=True).stdout


def pointer():
    o = subprocess.run(["xdotool", "getmouselocation"], env=E, capture_output=True, text=True).stdout.split()
    return int(o[0].split(":")[1]), int(o[1].split(":")[1])


def scan(img, fine=False, ybox=(20, H - 10)):
    """-> (ring bbox centre or None, ring pixel count, cursor centre or None)"""
    rx, ry, bx, by = [], [], [], []
    if len(img) < W * H * 3:
        return None, 0, None
    for y in range(40, 380, 3):
        row = y * W * 3
        for x in range(0, W, 3):
            i = row + x * 3
            r, g, b = img[i], img[i + 1], img[i + 2]
            if (r > 225 and ((g > 195 and b < 70) or (g < 45 and b < 45) or (110 < g < 195 and b < 50))) or \
               (g > 230 and r < 60 and b < 60):
                rx.append(x); ry.append(y)
    st = 1 if fine else 2
    for y in range(ybox[0], ybox[1], st):
        row = y * W * 3
        for x in range(0, W, st):
            i = row + x * 3
            if (img[i + 2] > 200 and img[i] < 150 and img[i + 1] < 150 and img[i + 2] - img[i] > 100) if fine else \
               (img[i + 2] > 235 and img[i] < 90 and img[i + 1] < 90):
                bx.append(x); by.append(y)
    ring = None
    if len(rx) > 70:
        rx.sort(); ry.sort(); n = len(rx)
        ring = ((rx[n // 20] + rx[-n // 20 - 1]) // 2, (ry[n // 20] + ry[-n // 20 - 1]) // 2)
    if fine and bx:
        bx.sort(); by.sort(); cur = (bx[len(bx) // 2], by[len(by) // 2]) if len(bx) < 2000 else None
    else:
        cur = (sum(bx) // len(bx), sum(by) // len(by)) if 4 <= len(bx) < 400 else None
    return ring, len(rx), cur


def aim_click(tx, ty, tries=60):
    """Walk the blue cursor to (tx, ty) (screen coords) and fire. The in-game cursor integrates relative
    mouse motion, so absolute click coordinates are meaningless: look where the cursor is."""
    ty -= YOFF
    for _ in range(tries):
        _, _, cur = scan(grab(), fine=True)
        px, py = pointer()
        if cur is None:
            xd("mousemove", clamp(px + random.randint(-40, 40), 4, W - 4), clamp(py + random.randint(-30, 30), YOFF + 4, YOFF + H - 4))
            time.sleep(0.2); continue
        dx, dy = tx - cur[0], ty - cur[1]
        if os.environ.get('DRIVE_DEBUG'): print('aim cur', cur, 'target', (tx, ty), 'pointer', (px, py), flush=True)
        if abs(dx) < 25 and abs(dy) < 25:
            shoot(1); return True
        xd("mousemove", clamp(px + int(dx * 0.85), 4, W - 4), clamp(py + int(dy * 0.85), YOFF + 4, YOFF + H - 4))
        time.sleep(0.08)
    return False


def select(n, budget=6.5):
    """Course select (Beginner/Medium/Expert = 1/2/3). The cursor starts over MEDIUM; the game rate-limits the
    cursor (keyboard does not move it, big pointer jumps are partly lost), so steer with small relative steps."""
    tx = {1: 113, 2: 320, 3: 527}[n]
    t_end = time.time() + budget
    while time.time() < t_end:
        _, _, cur = scan(grab(), fine=True, ybox=(120, 266))   # above the BEGINNER/MEDIUM/EXPERT captions
        if cur is None:
            time.sleep(0.1); continue
        dx = tx - cur[0]
        if os.environ.get('DRIVE_DEBUG'): print('select cur', cur, 'dx', dx, flush=True)
        if abs(dx) < 45:
            shoot(1); return True
        # small relative steps: the game rate-limits the cursor, bigger jumps are lost at the window edge
        step = max(-30, min(30, int(dx * 0.6)))
        xd("mousemove_relative", "--", step, 0); time.sleep(0.07)
    return False


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def shoot(n=2):
    for _ in range(n):
        xd("mousedown", 1); time.sleep(0.07); xd("mouseup", 1); time.sleep(0.09)


def play(secs):
    t_end = time.time() + secs
    it = 0
    stats = dict(aimed=0, wander=0)
    while time.time() < t_end:
        it += 1
        ring, nring, cur = scan(grab())
        px, py = pointer()
        if ring and cur:
            dx, dy = ring[0] - cur[0], ring[1] - cur[1]
            if abs(dx) < 16 and abs(dy) < 16:
                shoot(3); stats["aimed"] += 1
            else:
                xd("mousemove", clamp(px + int(dx * 0.85), 4, W - 4), clamp(py + int(dy * 0.85), YOFF + 4, YOFF + H - 4))
                time.sleep(0.08)
        elif ring:
            xd("mousemove", clamp(ring[0], 4, W - 4), clamp(ring[1] + YOFF, YOFF + 4, YOFF + H - 4)); time.sleep(0.1)
            shoot(1)
        else:
            xd("mousemove", random.randint(20, W - 20), random.randint(YOFF + 40, YOFF + 360)); time.sleep(0.1)
            shoot(1); stats["wander"] += 1
        if it % 6 == 0:
            xd("mousedown", 3); time.sleep(0.1); xd("mouseup", 3)       # reload
        if it % 12 == 0:
            xd("key", "space")                                          # Start: answers CONTINUE?
    return stats


if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "click": click(int(sys.argv[2]), int(sys.argv[3]))
    elif cmd == "select": print(select(int(sys.argv[2])))
    elif cmd == "aim": print(aim_click(int(sys.argv[2]), int(sys.argv[3])))
    elif cmd == "key": xd("key", "--delay", 100, sys.argv[2])
    elif cmd == "play": print(play(float(sys.argv[2])))
    elif cmd == "scan": print(scan(grab()), pointer())
