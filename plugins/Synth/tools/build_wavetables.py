# Rebuilds Wavetables/*.wav. Source: AKWF single-cycle waveforms (CC0), https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE
#   python tools/build_wavetables.py <AKWF-FREE/AKWF> Wavetables
# Output files are named after TABLES; prefix them "NN " in the order below (the number fixes the Table index).
# Assembles multi-frame wavetables (Serum layout: 2048-sample frames + "clm " chunk) from AKWF single cycles (CC0).
# Per table: take the cycles of the listed AKWF folders, phase-align them on the fundamental, equalise loudness,
# order them dark -> bright (spectral centroid) and keep up to 32 evenly spread frames, so Position morphs smoothly.
import sys, os, glob, struct, wave
import numpy as np

SRC, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
N, FRAMES = 2048, 32

TABLES = {
    "Bowed":       ["violin", "cello", "stringbox"],
    "Choir":       ["hvoice"],
    "FM Spectra":  ["fmsynth"],
    "Tonewheel":   ["eorgan"],
    "Tines":       ["epiano"],
    "Pickup":      ["eguitar", "aguitar"],
    "Low Wire":    ["ebass", "dbass"],
    "Chip":        ["oscchip", "vgame"],
    "Crushed":     ["bitreduced"],
    "Overdrive":   ["distorted"],
    "Grains":      ["granular"],
    "Overtones":   ["overtone", "sinharm"],
    "Reeds":       ["clarinett", "oboe", "altosax", "flute"],
    "Saw Family":  ["bw_saw", "bw_sawbright", "bw_sawrounded", "bw_sawgap"],
    "Hand Drawn":  ["hdrawn"],
    "Ether":       ["theremin"],
    "Hammers":     ["clavinet", "piano"],
    "Chirp":       ["birds"],
    "Lines":       ["linear"],
    "Blend":       ["bw_blended"],
    "Raw":         ["raw"],
    "Snippets":    ["snippets"],
}

def read_cycle(path):
    with wave.open(path) as w:
        if w.getsampwidth() != 2:
            return None
        x = np.frombuffer(w.readframes(w.getnframes()), dtype='<i2').astype(np.float64)
        if w.getnchannels() > 1:
            x = x.reshape(-1, w.getnchannels()).mean(axis=1)
    return x / 32768.0 if len(x) >= 16 else None

def to_spectrum(x):
    """Harmonics 1..N/2-1 of one cycle, phase-aligned so the fundamental starts at phase 0."""
    X = np.fft.rfft(x) / len(x)
    H = np.zeros(N // 2 + 1, dtype=complex)
    k = min(len(X), N // 2)
    H[1:k] = X[1:k]
    if abs(H[1]) > 1e-6:
        shift = -np.angle(H[1])                       # rotate the cycle: harmonic h turns by h * shift
        H *= np.exp(1j * shift * np.arange(len(H)))
    return H

def centroid(H):
    m = np.abs(H)
    return (m * np.arange(len(m))).sum() / max(m.sum(), 1e-12)

def write_table(path, frames):
    data = np.concatenate(frames)
    data = data / max(np.abs(data).max(), 1e-9) * 0.98
    raw = (data * 32767).astype('<i2').tobytes()
    fmt = struct.pack('<HHIIHH', 1, 1, 44100, 88200, 2, 16)
    clm = b'<!>2048 00000000 Redwing  '
    clm += b'\0' * (len(clm) % 2)
    body = b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'clm ' + struct.pack('<I', len(clm)) + clm \
         + b'data' + struct.pack('<I', len(raw)) + raw
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 4 + len(body)) + b'WAVE' + body)

for name, folders in TABLES.items():
    spectra = []
    for f in folders:
        for p in sorted(glob.glob(os.path.join(SRC, "AKWF_" + f, "*.wav"))):
            x = read_cycle(p)
            if x is None:
                continue
            H = to_spectrum(x - x.mean())
            if np.abs(H).sum() > 1e-4:
                spectra.append(H)
    spectra.sort(key=centroid)
    pick = np.unique(np.linspace(0, len(spectra) - 1, min(FRAMES, len(spectra))).round().astype(int))
    frames = []
    for i in pick:
        y = np.fft.irfft(spectra[i] * N, N)
        # equal loudness per frame, but a spiky frame (crest > 3) is held by its peak so it does not squash the table
        frames.append(y / max(np.sqrt((y * y).mean()), np.abs(y).max() / 3, 1e-9))
    write_table(os.path.join(OUT, name + ".wav"), frames)
    print(f"{name:12s} {len(spectra):4d} cycles -> {len(frames):2d} frames")
