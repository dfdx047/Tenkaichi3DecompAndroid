#!/usr/bin/env python3
"""The Tenkaichi Budokai Online menu of the BT3, from the project owner's three clips (04/12/2026): the Time Nest
(the backdrop), the fighter standing at the right (in place of Raditz) and the fighter powering up on the platform
behind, his shadow on the floor. Writes port/tbo/ui:
  bg.mpg / bg.png                 the backdrop with the fighter behind (16:9, 1280 x 720)
  raditz.mpg / raditz_bust.png    the fighter at the right, down to the knees (colours on top, solidity below,
                                  as gs/gs_draw.c's films), 448 x 672 a picture
  raditz.png                      the same fighter whole, standing (the small one of Tb_Hosts)
The names stay "raditz": the menu's code draws whoever is in them. The layout is that of the approved previews
(previas-bt3-tbo-trunks/tbo.py): on a 20:9 phone the backdrop shows what the previews show.

    python3 port/tools/tbo_ninho_films.py BACKDROP.mp4 FRONT.mp4 BEHIND.mp4
Then python3 port/tools/tbo_sizes.py. Needs numpy, scipy, pillow and an ffmpeg (FFMPEG=..., or imageio-ffmpeg's).
The drawings are on plain white: the white joined to the edges is background, and the white shut in between an arm
and the body when it is the background's own (~252, neutral: the armour and gloves are greyer). At the outline the
solidity comes from the lightness and the colour is the ink's, so no light pixel stays solid round the figure.
One picture at a time in memory (a small machine)."""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image
from scipy import ndimage

OUT = pathlib.Path(__file__).resolve().parents[2] / "port/tbo/ui"


def ffmpeg():
    if os.environ.get("FFMPEG"):
        return os.environ["FFMPEG"]
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except ImportError:
        return "ffmpeg"


FF = ffmpeg()


def stream(path, w, h, vf=None):
    cmd = [FF, "-v", "error", "-i", str(path)] + (["-vf", vf] if vf else []) + ["-f", "rawvideo", "-pix_fmt", "rgb24", "-"]
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE)
    while True:
        b = p.stdout.read(w * h * 3)
        if len(b) < w * h * 3:
            break
        yield np.frombuffer(b, np.uint8).reshape(h, w, 3)
    p.wait()


def size_of(path):
    out = subprocess.run([FF, "-i", str(path)], capture_output=True, text=True).stderr
    import re
    m = re.search(r"Video: .*?, (\d+)x(\d+)", out)
    return int(m.group(1)), int(m.group(2))


INK = np.array([18, 18, 30], np.float32)


def cutout(f):
    """A drawing on white -> (colours, solidity 0..1, the figure's pixels)."""
    g = f.astype(np.int16)
    white = (g.min(axis=2) > 222) & ((g.max(axis=2) - g.min(axis=2)) < 26)
    lab, n = ndimage.label(white)
    edge = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
    bgm = np.isin(lab, edge[edge > 0])
    if n:
        idx = np.arange(1, n + 1)
        sums = ndimage.sum(np.ones_like(lab), lab, idx)
        mean = np.stack([ndimage.mean(g[:, :, c], lab, idx) for c in range(3)], 1)
        hole = (mean.min(1) >= 250.5) & ((mean.max(1) - mean.min(1)) < 2.5) & (sums >= 400)
        bgm |= np.isin(lab, idx[hole])
    # the hair's tips are white inside (a cream highlight) and their outline has gaps: the background's white got in
    # through them. With the outline's gaps shut (its lines, light ones too, 3 pixels wider), a white part the background no longer
    # reaches is the figure's when it is large and not the background's pure neutral white
    lum0 = g.mean(axis=2)
    seal = ndimage.binary_dilation(lum0 < 200, iterations=3)
    lab2, n2 = ndimage.label(white & ~seal)
    edge2 = np.unique(np.concatenate([lab2[0], lab2[-1], lab2[:, 0], lab2[:, -1]]))
    lab3, n3 = ndimage.label(bgm & ~seal & ~np.isin(lab2, edge2[edge2 > 0]))
    if n3:
        idx3 = np.arange(1, n3 + 1)
        size3 = ndimage.sum(np.ones_like(lab3), lab3, idx3)
        mean3 = np.stack([ndimage.mean(g[:, :, c], lab3, idx3) for c in range(3)], 1)
        inside = np.isin(lab3, idx3[(size3 >= 50) & ((mean3.max(1) - mean3.min(1)) >= 3.0)])
        bgm &= ~(inside | (ndimage.binary_dilation(inside, iterations=4) & seal))
    bgm = ndimage.binary_opening(bgm, iterations=1)
    lum = g.mean(axis=2).astype(np.float32)
    grey = (g.max(axis=2) - g.min(axis=2)) < 28
    band = ndimage.binary_dilation(bgm, iterations=3) & ~bgm & grey
    a = (~bgm).astype(np.float32)
    ab = np.clip((236.0 - lum) / (236.0 - 70.0), 0, 1)
    a[band] = np.minimum(a[band], ab[band])
    col = f.astype(np.float32)
    col[band & (a < 0.98)] = INK
    col[bgm] = INK
    # what is not grey next to the background (sparks of ki): solid as far as it is not white
    loose = ndimage.binary_dilation(bgm, iterations=2) & ~bgm & ~grey
    ca = np.clip((255.0 - g.min(axis=2)) / 160.0, 0, 1)
    a[loose] = np.minimum(a[loose], ca[loose])
    a = np.clip(ndimage.gaussian_filter(a, 0.45), 0, 1)
    return col, a, ~bgm


def film(path, folder, count, rate):
    """The pictures folder/0000.png.. as an MPEG-1 film (pl_mpeg), there and back again: it loops without a jump."""
    order = list(range(count)) + list(range(count - 2, 0, -1))
    with open(folder / "list.txt", "w") as L:
        for k in order:
            L.write(f"file '{folder}/{k:04d}.png'\nduration {1 / 24:.6f}\n")
    subprocess.run([FF, "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(folder / "list.txt"), "-r", "24",
                    "-c:v", "mpeg1video", "-b:v", rate, "-maxrate", rate, "-bufsize", "4M", "-qmin", "1", "-qmax", "6",
                    "-g", "12", "-pix_fmt", "yuv420p", "-f", "mpeg", str(path)], check=True)
    print(path.name, path.stat().st_size, "bytes,", len(order), "pictures")


def front(clip, tmp):
    """The fighter at the right: the film down to his knees, 448 x 672 a picture, and him whole (raditz.png)."""
    w, h = size_of(clip)
    keep = round(w * 1.5)  # (the previews show him down to the knees: 2:3)
    n = 0
    for i, f in enumerate(stream(clip, w, h)):
        col, a, body = cutout(f)
        c = Image.fromarray(col[:keep].astype(np.uint8)).resize((448, 672), Image.LANCZOS)
        m = Image.fromarray((a[:keep] * 255).astype(np.uint8)).resize((448, 672), Image.LANCZOS)
        both = Image.new("RGB", (448, 1344))
        both.paste(c, (0, 0))
        both.paste(m.convert("RGB"), (0, 672))
        both.save(tmp / f"{i:04d}.png", compress_level=1)
        if i == 0:
            bust = c.convert("RGBA")
            bust.putalpha(m)
            bust.save(OUT / "raditz_bust.png")
            whole = Image.fromarray(col.astype(np.uint8)).convert("RGBA")
            whole.putalpha(Image.fromarray((a * 255).astype(np.uint8)))
            whole = whole.crop(whole.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox())
            whole.thumbnail((448, 900), Image.LANCZOS)
            whole.save(OUT / "raditz.png")
        n = i + 1
    film(OUT / "raditz.mpg", tmp, n, "3500k")


def backdrop(world, behind, tmp):
    """The Time Nest, 16:9, with the fighter behind standing on the platform's lower step, right of the middle (in the
    gap between the screens' windows and the fighter at the right), his shadow on the floor, aligned by his feet in
    every picture (his clip's camera comes slowly closer). Laid out on a 2000 x 1125 canvas whose middle 900 rows are
    the previews' picture, then 1280 x 720."""
    W, H, TOP = 2000, 1125, 77  # the canvas: the world 2000 x 1128 from its row 77 (the previews' from 190)
    PW, PH = size_of(behind)
    SC = 0.36 * 768.0 / PW  # (the previews': 0.36 of a 768 x 1152 clip)
    FOOT = (1245, 712 + 190 - TOP)
    sw, sh = round(PW * SC), round(PH * SC)

    small, feet = [], []
    for f in stream(behind, PW, PH):
        col, a, body = cutout(f)
        lab, n = ndimage.label(body)
        big = lab == (np.argmax(ndimage.sum(body, lab, range(1, n + 1))) + 1)
        ys, xs = np.nonzero(big)
        low = ys >= ys.max() - 50
        feet.append((xs[low].mean(), ys.max() - 6))
        pre = np.concatenate([col * a[..., None], a[..., None] * 255], 2)
        small.append(np.stack([np.asarray(Image.fromarray(np.ascontiguousarray(pre[..., c].astype(np.float32))).resize((sw, sh), Image.LANCZOS))
                               for c in range(4)], 2).clip(0, 255).astype(np.uint8))
    feet = np.array(feet)
    feet = np.stack([ndimage.uniform_filter1d(feet[:, k], 9, mode="nearest") for k in range(2)], 1)

    gy, gx = np.mgrid[0:H, 0:W]

    def ellipse(cx, cy, rx, ry, blur):
        e = (((gx - cx) / rx) ** 2 + ((gy - cy) / ry) ** 2 <= 1).astype(np.float32)
        return ndimage.gaussian_filter(e, blur)

    shadow = 0.5 * ellipse(FOOT[0], FOOT[1] + 1, 150, 17, 7) + 0.55 * ellipse(FOOT[0] - 80, FOOT[1] - 1, 36, 8, 3) \
        + 0.55 * ellipse(FOOT[0] + 80, FOOT[1] - 1, 36, 8, 3)
    keep = (1 - np.clip(shadow, 0, 0.75))[..., None]
    del gy, gx

    n = 0
    for i, b in enumerate(stream(world, W, 1128, "scale=2000:1128:flags=lanczos")):
        if i >= len(small):
            break
        b = b[TOP:]
        b = np.concatenate([b, b[-2:-2 - (H - len(b)):-1]])  # (below the world's foot: its floor, mirrored)
        pre = small[i].astype(np.float32)
        A = pre[..., 3:4] / 255.0
        ox, oy = round(FOOT[0] - feet[i, 0] * SC), round(FOOT[1] - feet[i, 1] * SC)
        out = b.astype(np.float32) * keep
        y0, x0, y1, x1 = max(oy, 0), max(ox, 0), min(oy + sh, H), min(ox + sw, W)
        P, AA = pre[y0 - oy:y1 - oy, x0 - ox:x1 - ox], A[y0 - oy:y1 - oy, x0 - ox:x1 - ox]
        out[y0:y1, x0:x1] = P[..., :3] + out[y0:y1, x0:x1] * (1 - AA)
        im = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).resize((1280, 720), Image.LANCZOS)
        im.save(tmp / f"{i:04d}.png", compress_level=1)
        if i == 0:
            im.save(OUT / "bg.png")
        n = i + 1
    film(OUT / "bg.mpg", tmp, n, "7000k")


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    world, front_clip, behind = sys.argv[1:]
    for job, args in ((front, (front_clip,)), (backdrop, (world, behind))):
        tmp = pathlib.Path(tempfile.mkdtemp(prefix="tbo-film-"))
        try:
            job(*args, tmp)
        finally:
            shutil.rmtree(tmp)


if __name__ == "__main__":
    main()
