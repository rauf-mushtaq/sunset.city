"""Turns a video of someone doing a move into a Sunset City move file (Plugins/SunsetCityGame/Moves/<Name>.txt).

Run by hand (it is not part of the one-click setup):

    pip install mediapipe numpy pillow          (and ffmpeg, to read the video)
    python video_to_move.py VIDEO NAME --from 0.4 --to 2.1 [--mode full|upper|hold] [--air] [--hold-at 1.2] [--preview out.gif]

NAME says what the move is for, by the part before "_": Kick_Front is a kick (the game picks one of the kicks each time), Punch_Hook a punch,
Stab_Lunge the knife, PistolAim (--mode hold) the gun hand's pose. The frames it reads from the video are deleted as soon as they are read.

MediaPipe's pose tracker (https://ai.google.dev/edge/mediapipe/solutions/vision/pose_landmarker, the "heavy" model, downloaded once
next to this script) finds 33 points on the body in each frame, in metres, with depth. From them the file keeps, for each frame, which
way each part of the body points: the hips, the chest, the head, the upper arms, forearms and hands, the thighs, shins and feet. Only
directions are kept (no positions, no sizes, nothing of the picture), so the move fits any body: the game turns each bone of the
character's own skeleton to point the same way (SunsetCityMoves.h).

Directions are in the move's own frame: x the way the person faced at the start, y their right, z up (as Unreal has them).
"""
import argparse, json, math, os, shutil, subprocess, sys, tempfile, urllib.request

import numpy as np

MODEL_URL = "https://storage.googleapis.com/mediapipe-models/pose_landmarker/pose_landmarker_heavy/float16/latest/pose_landmarker_heavy.task"
FPS = 30

# MediaPipe's points (the person's own left and right)
NOSE, EAR_L, EAR_R = 0, 7, 8
SH_L, SH_R, EL_L, EL_R, WR_L, WR_R = 11, 12, 13, 14, 15, 16
PINKY_L, PINKY_R, INDEX_L, INDEX_R = 17, 18, 19, 20
HIP_L, HIP_R, KNEE_L, KNEE_R, ANK_L, ANK_R = 23, 24, 25, 26, 27, 28
HEEL_L, HEEL_R, TOE_L, TOE_R = 29, 30, 31, 32
SWAP = list(range(33))
for a, b in [(1, 4), (2, 5), (3, 6), (7, 8), (9, 10), (11, 12), (13, 14), (15, 16), (17, 18), (19, 20), (21, 22), (23, 24), (25, 26), (27, 28), (29, 30), (31, 32)]:
    SWAP[a], SWAP[b] = b, a

# What each line of the file holds, in order: (name, kind). "frame": two directions, the part's forward (or along it) and its up (or the
# way it bends); "dir": one direction (the second is written as 0 0 0).
SEGMENTS = [
    ("pelvis", "frame"), ("chest", "frame"), ("head", "frame"),
    ("upperarm_l", "frame"), ("lowerarm_l", "dir"), ("hand_l", "frame"),
    ("upperarm_r", "frame"), ("lowerarm_r", "dir"), ("hand_r", "frame"),
    ("thigh_l", "frame"), ("calf_l", "dir"), ("foot_l", "frame"),
    ("thigh_r", "frame"), ("calf_r", "dir"), ("foot_r", "frame"),
]


def unit(v):
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-9)


def perp(v, axis):
    """v without its part along axis (axis a unit vector)."""
    return v - axis * np.sum(v * axis, axis=-1, keepdims=True)


def model_path():
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pose_landmarker_heavy.task")
    if not os.path.exists(here):
        urllib.request.urlretrieve(MODEL_URL, here)
    return here


def track(video):
    """The 33 points in each frame (world: metres, hips at 0; image: 0..1) and the frame's size, at FPS frames a second."""
    import mediapipe as mp
    from mediapipe.tasks import python as mpt
    from mediapipe.tasks.python import vision
    from PIL import Image
    tmp = tempfile.mkdtemp(prefix="move_")
    try:   # the frames never outlive this, even if something goes wrong
        subprocess.run(["ffmpeg", "-v", "error", "-i", video, "-vf", f"fps={FPS}", os.path.join(tmp, "f%04d.png")], check=True)
        files = sorted(f for f in os.listdir(tmp) if f.endswith(".png"))
        opts = vision.PoseLandmarkerOptions(base_options=mpt.BaseOptions(model_asset_path=model_path(), delegate=mpt.BaseOptions.Delegate.CPU),
                                            running_mode=vision.RunningMode.VIDEO)
        world = np.full((len(files), 33, 3), np.nan)
        image = np.full((len(files), 33, 3), np.nan)
        size = (1, 1)
        with vision.PoseLandmarker.create_from_options(opts) as lm:
            for k, f in enumerate(files):
                path = os.path.join(tmp, f)
                with Image.open(path) as im:
                    size = im.size
                r = lm.detect_for_video(mp.Image.create_from_file(path), int(k * 1000 / FPS))
                if r.pose_world_landmarks:
                    world[k] = [(p.x, p.y, p.z) for p in r.pose_world_landmarks[0]]
                    image[k] = [(p.x, p.y, p.visibility or 0.0) for p in r.pose_landmarks[0]]
                os.remove(path)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return world, image, size


def fill_gaps(a):
    """Frames where nobody was found take the nearest frame's points."""
    ok = ~np.isnan(a[:, 0, 0])
    if not ok.any():
        raise SystemExit("nobody found in the video")
    idx = np.where(ok)[0]
    for k in range(len(a)):
        if not ok[k]:
            a[k] = a[idx[np.argmin(np.abs(idx - k))]]
    return a


def smooth(a, sigma):
    """Gaussian smoothing over time (frames), each point and axis on its own."""
    if sigma <= 0:
        return a
    r = int(math.ceil(sigma * 3))
    w = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2)
    w /= w.sum()
    pad = np.concatenate([a[:1].repeat(r, 0), a, a[-1:].repeat(r, 0)])
    out = np.zeros_like(a)
    for i, wi in enumerate(w):
        out += wi * pad[i:i + len(a)]
    return out


def fix_swaps(w, im):
    """The tracker sometimes takes the left side for the right for a frame or two (mostly with the back to the camera): put it back, by
    which labelling keeps the hips and shoulders turning smoothly from the frame before."""
    fixed = 0
    for k in range(1, len(w)):
        a = w[k - 1][HIP_L] - w[k - 1][HIP_R] + w[k - 1][SH_L] - w[k - 1][SH_R]
        b = w[k][HIP_L] - w[k][HIP_R] + w[k][SH_L] - w[k][SH_R]
        a[1] = b[1] = 0.0
        if np.dot(a, b) < -0.2 * np.linalg.norm(a) * np.linalg.norm(b):
            w[k] = w[k][SWAP]
            im[k] = im[k][SWAP]
            fixed += 1
    return fixed


def to_zup(w):
    """MediaPipe's world (x to the picture's right, y down, z away from the camera) to x right, y away, z up (same handedness)."""
    return np.stack([w[..., 0], w[..., 2], -w[..., 1]], axis=-1)


def directions(P):
    """For each frame, the (first, second) direction of each segment, in the camera's z-up frame."""
    n = len(P)
    up_body = unit((P[:, SH_L] + P[:, SH_R]) / 2 - (P[:, HIP_L] + P[:, HIP_R]) / 2)
    def facing(left, up):          # forward of a body part from its left-to-right line and its up: left x up (right-handed, z up)
        return unit(np.cross(unit(perp(left, up)), up))

    out = {}
    hip_left = P[:, HIP_L] - P[:, HIP_R]
    out["pelvis"] = (facing(hip_left, up_body), up_body)
    sh_left = P[:, SH_L] - P[:, SH_R]
    out["chest"] = (facing(sh_left, up_body), up_body)
    ears = (P[:, EAR_L] + P[:, EAR_R]) / 2
    head_up = unit((ears - (P[:, SH_L] + P[:, SH_R]) / 2))
    head_fwd = unit(perp(P[:, NOSE] - ears, head_up))
    out["head"] = (head_fwd, head_up)
    for s, (sh, el, wr, ix, pk) in {"l": (SH_L, EL_L, WR_L, INDEX_L, PINKY_L), "r": (SH_R, EL_R, WR_R, INDEX_R, PINKY_R)}.items():
        upper = unit(P[:, el] - P[:, sh])
        fore = unit(P[:, wr] - P[:, el])
        bend = perp(fore, upper)          # the way the elbow bends (toward the inside of the elbow): as long as it is bent
        chest_fwd = out["chest"][0]
        fallback = unit(perp(chest_fwd, upper))
        amount = np.linalg.norm(bend, axis=-1, keepdims=True)
        out["upperarm_" + s] = (upper, unit(bend + fallback * 0.3 * (1.0 - np.minimum(amount * 2.0, 1.0))))
        out["lowerarm_" + s] = (fore, np.zeros_like(fore))
        knuckles = (P[:, ix] + P[:, pk]) / 2
        hand = unit(knuckles - P[:, wr])
        out["hand_" + s] = (hand, unit(perp(P[:, ix] - P[:, pk], hand)))
    for s, (hp, kn, an, he, to) in {"l": (HIP_L, KNEE_L, ANK_L, HEEL_L, TOE_L), "r": (HIP_R, KNEE_R, ANK_R, HEEL_R, TOE_R)}.items():
        thigh = unit(P[:, kn] - P[:, hp])
        shin = unit(P[:, an] - P[:, kn])
        foot = unit(P[:, to] - P[:, he])
        bend = perp(shin, thigh)          # the way the knee bends (backwards)
        amount = np.linalg.norm(bend, axis=-1, keepdims=True)
        fallback = unit(perp(-foot, thigh))          # (a straight leg: the knee points where the toes do)
        out["thigh_" + s] = (thigh, unit(bend + fallback * 0.3 * (1.0 - np.minimum(amount * 2.0, 1.0))))
        out["calf_" + s] = (shin, np.zeros_like(shin))
        out["foot_" + s] = (foot, unit(perp(P[:, an] - P[:, he], foot)))
    return out


def lift(im, size, P, start_frames=5):
    """How far the lowest foot is off the floor in each frame, as a share of the leg's length (for jumps): from the picture, the floor
    being where the feet were at the start, and the size from the length of the body in the picture against its length in metres."""
    W, H = size
    px = im[..., :2] * np.array([W, H])
    feet = px[:, [HEEL_L, HEEL_R, TOE_L, TOE_R, ANK_L, ANK_R], 1]
    lowest = feet.max(axis=1)          # (picture y grows downwards)
    floor = np.median(lowest[:start_frames])
    torso_px = np.linalg.norm((px[:, SH_L] + px[:, SH_R]) / 2 - (px[:, HIP_L] + px[:, HIP_R]) / 2, axis=-1)
    torso_m = np.linalg.norm((P[:, SH_L] + P[:, SH_R]) / 2 - (P[:, HIP_L] + P[:, HIP_R]) / 2, axis=-1)
    leg_m = np.median(np.linalg.norm(P[:, HIP_L] - P[:, KNEE_L], axis=-1) + np.linalg.norm(P[:, KNEE_L] - P[:, ANK_L], axis=-1))
    metres = (floor - lowest) / np.maximum(torso_px, 1.0) * torso_m
    share = metres / max(leg_m, 0.2)
    share[share < 0.06] = 0.0
    return share


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("video")
    ap.add_argument("name")
    ap.add_argument("--from", dest="start", type=float, default=0.0, help="seconds into the video where the move starts")
    ap.add_argument("--to", dest="end", type=float, default=0.0, help="seconds into the video where it ends (0: the end)")
    ap.add_argument("--mode", choices=["full", "upper", "hold"], default="full",
                    help="full: the whole body; upper: the hips up, over the legs' own walking; hold: one moment, held (a pose for aiming)")
    ap.add_argument("--hold-at", type=float, default=-1.0, help="for --mode hold: the second to hold (default: the arm most stretched out)")
    ap.add_argument("--air", action="store_true", help="the feet leave the floor (a jump): keep how high")
    ap.add_argument("--smooth", type=float, default=1.0, help="smoothing, in frames")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Plugins", "SunsetCityGame", "Moves"))
    ap.add_argument("--cache", default="", help="a .npz file to keep the tracking in (tracking takes a while)")
    ap.add_argument("--preview", default="", help="also draw the move as a stick figure into this .gif")
    ap.add_argument("--note", default="", help="a few words for the file's first line")
    a = ap.parse_args()

    if a.cache and os.path.exists(a.cache):
        d = np.load(a.cache)
        world, image, size = d["world"], d["image"], tuple(d["size"])
    else:
        world, image, size = track(a.video)
        if a.cache:
            np.savez(a.cache, world=world, image=image, size=np.array(size))
    world = fill_gaps(world.copy())
    image = fill_gaps(image.copy())
    first = int(round(a.start * FPS))
    last = len(world) if a.end <= 0 else min(len(world), int(round(a.end * FPS)) + 1)
    world, image = world[first:last], image[first:last]
    swaps = fix_swaps(world, image)
    P = smooth(to_zup(world), a.smooth)
    im = smooth(image, a.smooth)
    D = directions(P)

    # the move's own frame: forward where the hips faced at the start, right, up
    f0 = unit(np.mean(D["pelvis"][0][:3], axis=0) * np.array([1.0, 1.0, 0.0]))
    z = np.array([0.0, 0.0, 1.0])
    r0 = np.cross(f0, z)          # (right = forward x up, right-handed z up)
    basis = np.stack([f0, r0, z])

    def mv(v):
        return v @ basis.T

    frames = list(range(len(P)))
    if a.mode == "hold":
        if a.hold_at >= 0:
            k = int(round(a.hold_at * FPS)) - first
        else:          # the moment the right arm is most stretched out (upper arm and forearm most in line, and level)
            straight = np.sum(D["upperarm_r"][0] * D["lowerarm_r"][0], axis=-1) - np.abs(D["lowerarm_r"][0][:, 2])
            k = int(np.argmax(straight))
        k = max(0, min(len(P) - 1, k))
        frames = [k]
        # a pose held while aiming: forward is where the right arm points (the game turns it to where the camera looks)
        arm = mv(D["upperarm_r"][0][k] + D["lowerarm_r"][0][k])
        yaw = math.atan2(arm[1], arm[0])
        f0 = math.cos(yaw) * f0 + math.sin(yaw) * r0
        r0 = np.cross(f0, z)
        basis = np.stack([f0, r0, z])
    up = lift(im, size, P) if a.air else np.zeros(len(P))

    os.makedirs(a.out, exist_ok=True)
    path = os.path.join(a.out, a.name + ".txt")
    with open(path, "w", newline="\n") as o:
        o.write(f"# Sunset City move {a.name}{': ' + a.note if a.note else ''}. Made from a video by unreal/tools/video_to_move.py: only which way\n")
        o.write("# each part of the body points (x forward, y right, z up, as the person faced at the start), nothing of the picture.\n")
        o.write(f"move {a.name}\nfps {FPS}\nmode {a.mode}\nframes {len(frames)}\n")
        o.write("parts " + " ".join(n for n, _ in SEGMENTS) + "\n")
        for k in frames:
            vals = [f"{up[k]:.3f}"]
            for n, kind in SEGMENTS:
                p, s = D[n]
                vals += [f"{x:.3f}" for x in mv(p[k])]
                vals += [f"{x:.3f}" for x in (mv(s[k]) if kind == "frame" else (0.0, 0.0, 0.0))]
            o.write("f " + " ".join(vals) + "\n")
    print(f"{path}: {len(frames)} frames ({len(frames) / FPS:.2f} s), mode {a.mode}, left and right put back in {swaps} frames")
    if a.preview:
        draw(P[frames] @ basis.T if a.mode != "hold" else np.repeat(P[frames] @ basis.T, 15, 0), a.preview, a.name)


def draw(Pm, out, title):
    """The tracked points as a stick figure, from the front and from the side (in the move's frame)."""
    from PIL import Image, ImageDraw
    bones = [(SH_L, SH_R), (SH_L, EL_L), (EL_L, WR_L), (SH_R, EL_R), (EL_R, WR_R), (SH_L, HIP_L), (SH_R, HIP_R), (HIP_L, HIP_R),
             (HIP_L, KNEE_L), (KNEE_L, ANK_L), (ANK_L, TOE_L), (HIP_R, KNEE_R), (KNEE_R, ANK_R), (ANK_R, TOE_R), (NOSE, SH_L), (NOSE, SH_R)]
    frames = []
    for p in Pm:
        im = Image.new("RGB", (520, 300), (24, 26, 30))
        d = ImageDraw.Draw(im)
        d.text((8, 6), f"{title}: from the front", fill=(200, 200, 200))
        d.text((268, 6), "from the side", fill=(200, 200, 200))
        d.line((260, 0, 260, 300), fill=(60, 60, 60))
        for a, b in bones:
            col = (90, 200, 255) if a % 2 == 1 and b % 2 == 1 else (255, 170, 80) if a % 2 == 0 and b % 2 == 0 else (220, 220, 220)
            # front: the viewer looks back at the person (their right on the left); side: forward to the right
            for ox, ax, sign in ((130, 1, -1.0), (390, 0, 1.0)):
                pa = (ox + sign * p[a][ax] * 150, 150 - p[a][2] * 150)
                pb = (ox + sign * p[b][ax] * 150, 150 - p[b][2] * 150)
                d.line((pa, pb), fill=col, width=4)
        frames.append(im)
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=int(1000 / FPS), loop=0)


if __name__ == "__main__":
    main()
