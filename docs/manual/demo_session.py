"""Makes a small demo session for the Redwing screenshots: python demo_session.py <folder>"""
import json, sys, uuid, wave
from pathlib import Path
import numpy as np

root = Path(sys.argv[1]); media = root / "Media"; media.mkdir(parents=True, exist_ok=True)
M = "Media/"
sr = 48000; rng = np.random.default_rng(3)
def wav(name, x):
    x = np.clip(x, -1, 1); w = wave.open(str(media / name), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
    w.writeframes((x * 32767).astype("<i2").tobytes()); w.close()
def env(n, decay): return np.exp(-np.arange(n) / (decay * sr))
def hit(x, t, sig, gain): i = max(0, int(t * sr)); n = min(len(sig), len(x) - i); x[i:i + n] += gain * sig[:n]
dur = 16.0; beat = 0.5
kick = np.sin(2 * np.pi * (50 + 90 * env(int(.3 * sr), .03)) * np.arange(int(.3 * sr)) / sr) * env(int(.3 * sr), .09)
snare = rng.standard_normal(int(.25 * sr)) * env(int(.25 * sr), .05)
hat = rng.standard_normal(int(.06 * sr)) * env(int(.06 * sr), .012)
drums = np.zeros(int(dur * sr))
for b in range(int(dur / beat)):
    t = b * beat
    if b % 4 in (0, 2): hit(drums, t, kick, .9)
    if b % 4 in (1, 3): hit(drums, t, snare, .6)
    hit(drums, t, hat, .25); hit(drums, t + beat / 2, hat, .15)
wav("Drums.wav", drums * .8)
def pluck(freq, n):
    t = np.arange(n) / sr; return sum(np.sin(2 * np.pi * freq * k * t) / k for k in (1, 2, 3, 4)) * env(n, .5) * .25
def guitar(seed):
    r = np.random.default_rng(seed); x = np.zeros(int(8 * sr))
    for i in range(16):
        f = [196, 247, 294, 330][r.integers(0, 4)]; hit(x, i * .5 + r.normal(0, .01), pluck(f, int(.6 * sr)), 1)
    return x
for k in range(3): wav(f"Guitar take {k + 1}.wav", guitar(k))
t = np.arange(int(6 * sr)) / sr
vocal = np.sin(2 * np.pi * (330 + 40 * np.sin(t * 2.2)) * t) * (0.5 + .5 * np.sin(t * 3.1) ** 2) * .3 * np.minimum(1, t * 4)
wav("Vocal.wav", vocal)

def clip(**k):
    d = dict(id=uuid.uuid4().hex, type="audio", name="", start=0.0, length=1.0, offset=0.0, gain=1.0, fadeIn=.003, fadeOut=.003,
             fadeInShape=0, fadeOutShape=0, fadeInLp=False, fadeOutLp=False); d.update(k); return d
def track(name, colour, clips, **k):
    d = dict(id=uuid.uuid4().hex, input="audio", name=name, colour=colour, volumeDb=0.0, pan=0.0, mute=False, solo=False, inputChannel=0,
             inputStereo=False, parent="0" * 32, collapsed=False, outKind="master", outTrack="0" * 32, outChannel=0, sends=[], clips=clips); d.update(k); return d
bass = [[i * .5, .45, [40, 40, 43, 45][(i // 2) % 4] if i % 2 == 0 else 47, 100] for i in range(32)]
tracks = [
    track("Drums", "ff3d9bff", [clip(name="Drums", file=M + "Drums.wav", length=16.0)], volumeDb=-3.0),
    track("Bass", "ffa35cff", [clip(type="midi", name="Bass line", start=0.0, length=16.0, notes=bass)], input="midi", volumeDb=-5.0, pan=-.2),
    track("Guitar", "ff5fcf6a", [clip(name="Guitar", file=M + "Guitar take 3.wav", start=8.0, length=8.0,
          takes=[dict(file=M + "Guitar take 2.wav", offset=0.0), dict(file=M + "Guitar take 1.wav", offset=0.0)])], pan=.3, takeLanes=True),
    track("Vocal", "ffff7a2e", [clip(name="Vocal", file=M + "Vocal.wav", start=8.0, length=6.0, fadeIn=.25, fadeOut=.5)], volumeDb=-2.0),
]
markers = [dict(id=uuid.uuid4().hex, time=0.0, end=0.0, name="Intro"), dict(id=uuid.uuid4().hex, time=8.0, end=16.0, name="Chorus")]
(root / "session.redwing").write_text(json.dumps(dict(version=1, bpm=120.0, timeSigNum=4, timeSigDen=4, masterDb=0.0, masterOut=0, loopOn=True,
    loopStart=8.0, loopEnd=16.0, snap=True, metronome=False, monitor=True, markers=markers, tracks=tracks)), encoding="utf-8")
print("ok", root)
