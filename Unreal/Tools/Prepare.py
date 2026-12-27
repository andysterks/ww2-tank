"""Generate original surface masks and extract the project's existing sound effects.

Run in ordinary Python with NumPy and Pillow. The resulting files are source
for Bake.py, which runs inside Unreal. Neither script runs during play.
"""
from pathlib import Path
import math
import random
import re
import wave

import numpy as np
from PIL import Image, ImageDraw
from Optics import make_optics

PROJECT = Path(__file__).resolve().parents[1]
OUT = PROJECT / "Intermediate" / "Import"
OUT.mkdir(exist_ok=True, parents=True)
rng = random.Random(19441219)
noise = np.random.default_rng(19441219)


def sounds():
    table = (PROJECT.parent / "src/cues.ts").read_text()
    with wave.open(str(PROJECT.parent / "assets/soundbank.wav"), "rb") as bank:
        hz = bank.getframerate()
        for name in ("medium", "tracks", "servo", "case", "reload", "birds", "wind", "wood", "explosion", "bounce"):
            entry = re.search(rf"\b{name}:\s*\[([\d.]+),\s*([\d.]+)", table)
            start, duration = (float(x) for x in entry.groups())
            bank.setpos(round(start * hz))
            with wave.open(str(OUT / f"S_{name}.wav"), "wb") as clip:
                clip.setparams(bank.getparams())
                clip.writeframes(bank.readframes(round(duration * hz)))
    for name in ("gun", "impact"):
        (OUT / f"S_{name}.wav").write_bytes((PROJECT.parent / "assets" / f"{name}.wav").read_bytes())
    for name in ("crash", "ring", "pull", "step1", "step2", "step3", "bolt", "report", "vault", "mp40", "siren",
                 "m2a", "m2b", "dirt1", "dirt2", "dirt3", "he",
                 "m1919a", "m1919b", "m1919c", "m1919d"):
        path = PROJECT / "Tools" / "Audio" / f"S_{name}.wav"
        (OUT / path.name).write_bytes(path.read_bytes())


def field(size, scale):
    # Periodic noise with a two-texel apron on each side for cubic sampling.
    n = size // scale
    source = np.pad(noise.random((n, n), dtype="f") - .5, 2, mode="wrap")
    return np.asarray(Image.fromarray(source).resize((size, size), Image.Resampling.BICUBIC, box=(2,2,n+2,n+2)))


def detail():
    n = 1024
    dirt = 199 + 49*field(n,128) + 44*field(n,32) + 58*field(n,8) + 53*field(n,3) + 46*field(n,1)
    soil = Image.fromarray(np.clip(dirt, 0, 255).astype("uint8")).convert("RGB")
    draw = ImageDraw.Draw(soil)
    for _ in range(21000):
        x, y = rng.uniform(0, n), rng.uniform(0, n)
        angle = rng.random()*math.tau
        radius = rng.uniform(.6, 2.9)
        value = rng.randint(119,238)
        if rng.random() < .19:
            draw.line((x, y, x + math.cos(angle)*radius*4, y + math.sin(angle)*radius*4), (value,value-6,value-18), 1)
        else:
            draw.ellipse((x-radius,y-radius*.5,x+radius,y+radius*.6), (value,)*3)
            draw.line((x-radius, y, x, y-radius*.5), (min(value+34,250),)*3)
    soil.save(OUT / "T_Earth.png")
    n = 512
    patina = 225 + 14*field(n,86) + 23*field(n,28) + 23*field(n,6) + 33*field(n,1)
    wear = Image.fromarray(np.clip(patina,0,255).astype("uint8")).convert("RGB")
    draw = ImageDraw.Draw(wear)
    for _ in range(2100):
        x, y = rng.randrange(n), rng.randrange(n)
        t = rng.uniform(0, math.tau)
        length = rng.uniform(.7,6)
        value = rng.randint(143,233)
        draw.line((x,y, x+math.cos(t)*length, y+math.sin(t)*length), (value,value-3,value-7))
    wear.save(OUT / "T_Patina.png")
    y, x = np.mgrid[-1:1:512j, -1:1:512j]
    smoke = np.clip((.88-x*x-y*y + field(n,94)*.55 + field(n,33)*.35 + field(n,6)*.09)*1.3,0.,1.)
    smoke *= (np.maximum(0., 1-x*x-y*y)**.6)
    image = Image.new("RGBA", (n,n), "white")
    image.putalpha(Image.fromarray(np.uint8(255*smoke)))
    image.save(OUT / "T_Smoke.png")


def bough():
    im = Image.new("RGBA",(1024,1024),(155,155,155,0))
    d = ImageDraw.Draw(im)
    def branch(a,b,base,depth):
        x0,y0 = a
        dx,dy = b[0]-x0,b[1]-y0
        length = math.hypot(dx,dy)
        vx,vy = dx/length, dy/length
        d.line((*a,*b),(base,base,base),[4,9,19][depth])
        steps = [28,13,16][depth]
        for k in range(steps):
            t = (k+rng.uniform(.15,.85))/steps
            x,y = x0+t*dx,y0+t*dy
            for sign in (-1,1):
                size = (.41,.39,.38)[depth]*length*(1.1-t*.74)*rng.uniform(.66,1.32)
                if depth==0:
                    size = rng.uniform(9,28)*(1.-t*.42)
                slope = sign*rng.uniform(.68,1.31)
                ex = x+size*(vx-vy*slope)
                ey = y+size*(vy+vx*slope)
                v = min(255, base+rng.randint(-32,44))
                if depth:
                    branch((x,y),(ex,ey),v,depth-1)
                else:
                    d.polygon([(x-3*vy,y+3*vx),(x+3*vy,y-3*vx),(ex,ey)],(v,v,v))
    branch((512,1020),(516,115),181,2)
    im.resize((512,512), Image.Resampling.LANCZOS).save(OUT / "T_Needles.png")


def leafy():
    im = Image.new("RGBA",(1024,1024),(150,150,150,0))
    d = ImageDraw.Draw(im)
    for _ in range(28):
        a = rng.random()*math.tau
        dist = rng.uniform(.14,.83)
        cx, cy = 512+math.cos(a)*425*dist, 530+math.sin(a)*447*dist
        d.line((510,949,cx,cy),(131,113,97),9)
        for i in range(55):
            x,y = cx+rng.gauss(0,84),cy+rng.gauss(0,75)
            if (x-512)**2+(y-512)**2>458**2: continue
            t = rng.random()*math.tau
            vx,vy = math.cos(t),math.sin(t)
            r = rng.uniform(22,51)
            v = rng.randrange(143,254)
            tips = [(x+r*(vx*u-vy*w),y+r*(vy*u+vx*w)) for u,w in [(-1,0),(-.42,-.49),(.1,-.55),(1,0),(.18,.53),(-.45,.45)]]
            d.polygon(tips,(v,v,v))
            d.line((tips[0],tips[3]), (v-32, v-32,v-32), 2)
    im.resize((512,512),Image.Resampling.LANCZOS).save(OUT / "T_Leaves.png")


def tuft():
    im = Image.new("RGBA",(512,512),(146,146,146,0))
    d = ImageDraw.Draw(im)
    # Leave space between the blades, especially near the outside. This
    # keeps the silhouette irregular when several cards cross at a verge.
    for i in range(76):
        x = rng.uniform(52,460)
        h = rng.uniform(94,490)*(1.-.38*abs(x-256)/204)
        w = rng.uniform(2.5,7.8)
        slope = rng.uniform(-47,47)+(x-256)*.19
        v = rng.randrange(141,254)
        d.polygon([(x-w,512),(x-w*.7+slope*.26,512-h*.66),(x+slope,512-h),
                   (x+w*.55+slope*.28,512-h*.66),(x+w,512)],(v,v,v))
        if i%9 == 1:
            d.line((x+slope,512-h,x+slope*1.06,491-h),(246,221,170),4)
    im.resize((256,256),Image.Resampling.LANCZOS).save(OUT / "T_Grass.png")


if __name__ == "__main__":
    detail()
    bough()
    leafy()
    tuft()
    make_optics()
    sounds()
    print(f"Prepared {len(list(OUT.iterdir()))} assets in {OUT}")
