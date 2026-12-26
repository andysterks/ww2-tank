"""Trim, downmix and crossfade the Sound effects recording for the game."""
import wave, glob, numpy as np
with wave.open(glob.glob('assets/music-16s*.wav')[0]) as f:
    a=np.frombuffer(f.readframes(f.getnframes()),dtype=np.int16).reshape(-1,4).mean(axis=1)
def save(name,a):
    a=a*29000/np.max(abs(a))
    with wave.open('assets/'+name+'.wav','wb') as w:
        w.setparams((1,2,24000,len(a),'NONE','NONE'))
        w.writeframes(a.astype(np.int16).tobytes())
save('gun',a[:64000])
save('impact',a[94500:144000])
motor=a[240000:379200]
fade=np.linspace(0,1,10000)
motor[:10000]=motor[-10000:]*(1-fade)+motor[:10000]*fade
save('engine',motor[:-10000])
