"""Bake the glass, rubber seals and worn metal around the two crew apertures.

Coordinates are optical pixels on a 2048 by 1152 plate. Draw at constant
aspect in Unreal so the glass does not stretch on ultrawide displays.
"""
from pathlib import Path
import math
import random
import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[1] / "Intermediate" / "Import"
W, H = 2048, 1152
CX, CY = W // 2, H // 2


def plate(driver):
    rng = random.Random(735)
    gen = np.random.default_rng(743 if driver else 742)
    y, x = np.mgrid[:H, :W].astype("f")
    x -= CX
    y -= CY
    # The observer sits against the near edge. Light falls in through
    # the recess, catching the lower rubber lip and opposing metal bevel.
    half, tall = (702, 190) if driver else (862, 254)
    image = Image.new("RGBA", (W, H), (7, 9, 8, 255))
    pen = ImageDraw.Draw(image)

    def box(rx, ry, w, h, r, fill):
        pen.rounded_rectangle((CX+rx-w, CY+ry-h, CX+rx+w, CY+ry+h), radius=r, fill=fill)

    def rivet(rx, ry, rad, slotted=False):
        u, v = CX+rx, CY+ry
        for radius, offset, color in [(1.33, 4, "#0a0d0b"), (1.24, 1, "#666954"),
                                      (1.2, 0, "#2b3029"), (1.05, 0, "#141817")]:
            r = round(rad*radius)
            pen.ellipse((u-r, v-r+offset, u+r, v+r+offset), color)
        turn = rng.random()*math.tau
        if slotted:
            for r, dy, c in [(rad, 2, "#191c19"),(rad, -1, "#8a8c76"),(rad-2, 0, "#454b41")]:
                pen.ellipse((u-r,v-r+dy,u+r,v+r+dy), c)
            a, b = .82*rad*math.cos(turn), .82*rad*math.sin(turn)
            pen.line((u-a,v-b+1,u+a,v+b+1), "#82836e", 4)
            pen.line((u-a,v-b,u+a,v+b), "#111512", 4)
            return
        corners = [(math.cos(turn+j*math.pi/3), math.sin(turn+j*math.pi/3)) for j in range(6)]
        for j, (dx,dy) in enumerate(corners):
            nx,ny = corners[(j+1)%6]
            value = round(69-35*(dy+ny)*.5-16*(dx+nx)*.5)
            pen.polygon([(u+rad*dx,v+rad*dy), (u+rad*nx,v+rad*ny), (u,v)], (value,value+3,value-6))
        pen.polygon([(u+rad*.76*dx,v+rad*.76*dy) for dx,dy in corners], "#43473d")

    def ridge(w, h, r, materials):
        for outset, col in materials:
            box(0, 0, w+outset, h+outset, max(2,r+outset*.38), col)

    # Support plate, dark cast recess and shadow under the padded brow.
    ridge(half, tall, 24, [(223,"#131713"),(208,"#080b0a"),(202,"#282d24"),(196,"#151a16"),
        (162,"#0a0e0d"),(154,"#353931"),(149,"#1d231d"),(137,"#0d100d")])
    for s in [-1,1]:
        for u in [-.74,-.42,.42,.74]:
            rivet(round(half*u),s*(tall+178),13)
        for dx,fill in [(0,"#101310"),(-6,"#343a32"),(-11,"#292f29")]:
            box(s*(half+140), 0, 96+dx,tall+50+dx,42,fill)
        for v in [-1,1]:
            rivet(s*(half+185), v*round(tall*.88), 27)
    ridge(half,tall,19,[(126,"#131511"),(119,"#55594a"),(111,"#393d32"),
        (107,"#464c3f"),(102,"#373e32"),(74,"#292e27"),(67,"#141714"),(61,"#777967"),
        (57,"#454c43"),(53,"#292e2c"),(49,"#131816"),(44,"#0a0d0e"),
        (38,"#2a312d"),(34,"#141917"),(30,"#1e2321"),(27,"#0e1412"),
        (22,"#111813"),(16,"#313c31"),(12,"#070c0b"),(8,"#38453b"),(5,"#161e19")])
    for s in [-1,1]:
        for v in [-.9, 0, .9]:
            rivet(s*(half+89),round(tall*v),14,True)
        for u in [-.92,-.59,-.29,.29,.59,.92]:
            rivet(round(half*u),s*(tall+88),12,True)
        pen.line((CX-half+31, CY+s*(tall+56), CX+half-31, CY+s*(tall+56)),
                 "#252925" if s<0 else "#acae95", 2)
        pen.line((CX-half+42, CY+s*(tall+9), CX+half-42, CY+s*(tall+9)),
                 "#141914" if s<0 else "#849689", 2)

    if driver:
        # Ribbed lid catches and the central knurled retaining screw.
        for s in [-1,1]:
            for outset,col in [(9,"#090d09"),(5,"#72796a"),(0,"#41493e"),(-8,"#2a302b")]:
                box(s*(half+122),0,48+outset,115+outset,18,col)
            for j in range(-10,11):
                box(s*(half+122),j*9,36,2,2,"#555b4d")
            rivet(s*(half+122),0,23)
        for rad,fill in [(69,"#0b100c"),(64,"#747967"),(60,"#454d40"),(45,"#1b1d1a")]:
            box(0, tall+124, rad+33,rad,21,fill)
        for i in range(57):
            a=i*math.tau/57
            brightness=round(90+49*math.cos(a+1.82))
            pen.line((CX+42*math.cos(a),CY+tall+124+42*math.sin(a),
                      CX+50*math.cos(a),CY+tall+124+50*math.sin(a)),
                     (brightness,brightness,brightness-8),4)
        rivet(0,tall+124,32,True)
    for j in range(23):
        color=(12+j//2,14+j//2,12+j//2)
        box(0,-tall-195,round(half*.63)-j,99-j,75-j,color)
    for j in range(-41,42):
        u=round(half*j*.0122)
        pen.line((CX+u-4,CY-tall-115,CX+u+2,CY-tall-115),"#4e4c40",2)

    for _ in range(2100):
        u = rng.uniform(-half-140,half+140)
        v = rng.uniform(-tall-127,tall+127)
        if abs(u)<half and abs(v)<tall: continue
        value=rng.randrange(22,79)
        pen.line((CX+u,CY+v,CX+u+rng.gauss(0,7),CY+v+rng.gauss(0,2)),(value,value,value-6),1)

    def texture(scale):
        v = gen.normal(size=(H//scale,W//scale)).astype("f")
        return np.asarray(Image.fromarray(v).resize((W,H),Image.Resampling.BICUBIC))
    # Distance to a rounded glass rectangle, used for spill and edge wear.
    ax,ay=np.abs(x)-half+19,np.abs(y)-tall+19
    d=np.hypot(np.maximum(ax,0),np.maximum(ay,0))+np.minimum(0,np.maximum(ax,ay))-19
    paint=texture(28)*.077+texture(5)*.065+texture(1)*.108
    light=(.51+.43*np.exp(-np.abs(d-36)/128)+.15*y/H+.07*np.sin(x*.004))
    shade=np.clip((W/2-np.abs(x))/155,0,1)*np.clip((H/2-np.abs(y))/173,0,1)
    light*=shade
    data=np.asarray(image).astype("f")
    for channel in range(3):
        data[:,:,channel]*=light*(1+paint)
    inside=d<0
    data[inside,:3]=(5,18,14)
    haze=np.exp(np.minimum(0,d)/(10+12*(y<0)))
    data[:,:,3][inside]=np.clip(haze[inside]*(137+paint[inside]*115)+5,0,240)
    output=Image.fromarray(np.uint8(np.clip(data,0,255)))
    output.save(OUT/("T_Periscopic.png" if driver else "T_Cupola.png"))


def make_optics():
    OUT.mkdir(exist_ok=True,parents=True)
    plate(True)
    plate(False)


if __name__=="__main__":
    make_optics()
