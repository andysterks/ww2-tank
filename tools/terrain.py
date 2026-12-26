"""Bake the hand-tuned road network and forest floor. Requires NumPy and Pillow.
Run from the repo root only when changing the map. Keep the roads in sync with data.ts.
"""
import numpy as np
from PIL import Image
rng = np.random.default_rng(1944)
n = 4096
def noise(scale):
    d = round(176/scale)
    a = rng.random((d,d),dtype='f')
    return np.asarray(Image.fromarray(a).resize((n,n),Image.Resampling.BICUBIC))-.5
def sat(a):
    return np.clip(a,0,1)
def mix(a,b,t):
    return a+(b-a)*sat(t)
fine=noise(.05)
grain=noise(.12)
small=noise(.35)
medium=noise(1)
large=noise(3)
cloud=noise(9)
result=Image.new('RGB',(n,n))
for start in range(0,n,256):
    i=slice(start,start+256)
    x=(np.arange(n,dtype='f')[None,:]+.5)/n*176-88
    z=(np.arange(start,start+256,dtype='f')[:,None]+.5)/n*176-88
    center=x+3*np.sin((43-z)*.119)-4*np.sin((43-z)*.064)
    south=z-9-4*np.sin(x*.079)
    north=z+26+4*np.sin(x*.077)
    east=x-31-2*np.sin(z*.128)
    west=x+29-3*np.sin(z*.113)
    d=np.abs(center)
    tracks=np.zeros_like(d)
    shoulder=large[i]*.5+medium[i]*.44+small[i]*.31+grain[i]*.25+fine[i]*.15
    for line,pos,extra in [(center,z,0),(south,x,.5),(north,x,.6),(west,z,1),(east,z,1)]:
        dev=np.abs(line)
        if extra==1:
            dev=np.maximum(dev,np.maximum(south-1,-north-1))
        d=np.minimum(d,dev+extra)
        t=np.abs(np.abs(line+.25*np.sin(.55*pos)+.46*np.sin(.15*pos)+.09*medium[i])-1.21)
        t+=.17*grain[i]+.1*small[i]
        rut=sat((.44-t)*6)*sat(3.4-dev)
        tread=np.sin(pos*24+t*4)
        tracks=np.maximum(tracks,rut*(.8+tread*.22))
    d+=shoulder*1.45
    # Rutted mud, bare gravel, grass and damp forest litter.
    grit=fine[i]*23+grain[i]*13+small[i]*8
    mud=grit+medium[i]*9+large[i]*18+cloud[i]*15
    dry=sat(.5+large[i]+grain[i]*.3+small[i]*.55+medium[i]*.8)
    wear=sat(.65+large[i]*.75+cloud[i]*.8+medium[i]*.56)
    wheel=tracks*wear
    grass=grit*1.03+medium[i]*17+large[i]*18+cloud[i]*16
    edge=sat((d-3.25)*1.6)
    deep=sat((d-5)*.21+large[i]*.24)
    patch=sat(.36+cloud[i]*.7+large[i]+medium[i]*.48+small[i]*.35)
    earth=sat((2.9-d)*2)
    img=[]
    for k in range(3):
        soil=mix([130,99,70][k],[183,150,106][k],dry)+mud-wheel*[42,38,30][k]
        soil+=sat((.38-abs(center))*2)*earth*7
        field=mix([80,106,49][k],[158,159,68][k],patch)+grass-deep*[34,30,14][k]
        field=mix(field,[78,68,35][k]+grit,sat((medium[i]+large[i]+small[i]-.68)*4)*deep)
        border=mix(soil,[149,132,68][k]+grass,1-earth)
        img.append(np.clip(mix(border,field,edge),0,255).astype('uint8'))
    result.paste(Image.fromarray(np.stack(img,axis=-1)),(0,start))
result.save('assets/terrain.webp',quality=81,method=5)
