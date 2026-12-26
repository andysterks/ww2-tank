"""Build a mono effect bank from the original Sound plugin recordings.
Run from the project root. Keep originals and their provenance files together.
"""
import glob
import json
import wave
from pathlib import Path
import numpy as np

RATE = 24000
clips, cues = [], {}
frames = 0

def recording(seconds):
    with wave.open(glob.glob(f'assets/music-{seconds}s-*.wav')[0]) as f:
        assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (48000, 2, 2)
        return np.frombuffer(f.readframes(f.getnframes()), dtype='<i2').reshape(-1,4).mean(axis=1)

def cue(name, source, start, end, seam=0, radio=False):
    global frames
    a = source[round(start*RATE):round(end*RATE)].copy()
    a -= a.mean()
    if radio:
        # Gentle band limiting and compression on the crew intercom.
        a -= np.convolve(a, np.ones(63)/63, mode='same')
        a = np.convolve(a, np.ones(5)/5, mode='same')
        a = np.tanh(2.0*a/abs(a).max())
    if seam:
        n = round(RATE*seam)
        ph = np.linspace(0, np.pi/2, n)
        a[:n] = a[-n:] * np.cos(ph) + a[:n] * np.sin(ph)
        a = a[:-n]
    else:
        a[:120] *= np.linspace(0,1,120)
        a[-960:] *= np.linspace(1,0,960)
    a = a * (28000/abs(a).max())
    cues[name] = [frames / RATE, len(a) / RATE]
    clips.extend([a, np.zeros(1200)])
    frames += len(a)+1200

mechanics = recording(37)
cue('light',mechanics,0.65,4.71,0.38)
cue('medium',mechanics,5.36,9.7,0.4)
cue('heavy',mechanics,10.28,14.6,0.38)
cue('tracks',mechanics,15.15,19.72,0.37)
cue('servo',mechanics,20.05,23.85,0.3)
cue('case',mechanics,24,25.95)
cue('reload',mechanics,26.08,27.46)
cue('bounce',mechanics,27.57,28.26)
forest = recording(24)
cue('birds',forest,0.7,9.6,0.55)
cue('wind',forest,10,14.65,0.36)
cue('distant',forest,14.93,18.9)
blast = recording(11)
cue('wood',blast,0.16,3.84)
cue('explosion',blast,4.87,9.6)
crew = recording(20)
for i, name in enumerate(('spotted','hit','brokenTrack','jam','burn','fixed','destroyed','gun88')):
    cue(name,crew,i*2,i*2+2,radio=True)
with wave.open('assets/soundbank.wav','wb') as out:
    out.setparams((1,2,RATE,frames,'NONE','NONE'))
    out.writeframes(np.concatenate(clips).astype('<i2').tobytes())
Path('src/cues.ts').write_text('// Trimmed by tools/bank.py. Start time and duration in seconds.\nexport const cues = '+json.dumps(cues, indent=2)+' as const\n')
print(frames/RATE,'seconds,',len(cues),'clips')
