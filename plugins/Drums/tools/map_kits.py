"""Writes SFZ maps for downloaded sample sets that come without a usable one, so Drums can load them as kits.
    python -I tools/map_kits.py [kits folder]
The Open Source Drum Kit: velocity bands from each hit's measured loudness. Acoustic Kit Two Handed: unpacked from its
Renoise instrument. Sonic Pi samples: two kits picked by name. DeathMetal: from its Hydrogen file. Only reads audio and writes .sfz next to it; runs nothing."""
import math
import re
import sys
import tarfile
import wave
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

KITS = Path(sys.argv[1]) if len(sys.argv) > 1 else Path.home() / "Documents" / "Redwing" / "DrumKits"


def loudness(path):
    """RMS of the first 100 ms of a WAV, on any sample width"""
    with wave.open(str(path)) as w:
        width, rate, channels = w.getsampwidth(), w.getframerate(), w.getnchannels()
        data = w.readframes(int(rate * 0.1))
    count = len(data) // width
    if count == 0:
        return 0.0
    total = 0.0
    for i in range(0, count * width, width * channels):
        chunk = data[i:i + width]
        value = int.from_bytes(chunk, "little", signed=width > 1)
        total += float(value) * value
    return math.sqrt(total / max(1, count // channels)) / (1 << (8 * width - 1))


def bands(files):
    """Softest first, velocities spread over the loudness on a dB scale, one band per hit"""
    measured = sorted((loudness(f), f) for f in files)
    low, high = 20 * math.log10(max(measured[0][0], 1e-5)), 20 * math.log10(max(measured[-1][0], 1e-5))
    tops = []
    for level, _ in measured:
        db = 20 * math.log10(max(level, 1e-5))
        tops.append(1 + round(126 * (db - low) / max(high - low, 1e-3)) if high > low else 127)
    out, previous = [], 0
    for i, (top, (_, f)) in enumerate(zip(tops, measured)):
        hi = 127 if i == len(measured) - 1 else max(previous + 1, min(top, 127 - (len(measured) - 1 - i)))
        out.append((previous + 1, hi, f))
        previous = hi
    return out


def open_source_drum_kit():
    root = KITS / "The Open Source Drum Kit"
    if not root.exists():
        return
    # note, folder, the files' name without their number
    pieces = [(36, "kick", "kick"), (38, "snare", "snare-top"), (40, "rimshot", "rimshot"), (37, "sidestick", "sidestick"),
              (41, "toms", "large-tom"), (45, "toms", "medium-tom"), (48, "toms", "small-tom"),
              (42, "hihat/closed-hihat", ""), (44, "hihat/foot-hihat", ""), (46, "hihat/half-open-hihat", ""),
              (49, "crash", "crash"), (57, "crash", "crash-edge"), (51, "ride", "ride-mid-in"), (53, "ride", "ride-bell"),
              (59, "ride", "ride-edge"), (52, "gong", "mallet-hit")]
    lines = ["// The Open Source Drum Kit by Real Music Media (public domain). Map made by tools/map_kits.py.",
             "<global> loop_mode=one_shot amp_veltrack=0"]
    for note, folder, stem in pieces:
        files = [f for f in (root / folder).glob("*.wav") if re.sub(r"\d+$", "", f.stem) == stem or (not stem)]
        if not files:
            print("  nothing for", folder, stem)
            continue
        group = " group=1 off_by=1" if "hihat" in folder else ""
        lines.append(f"<group> key={note}{group}")
        for lo, hi, f in bands(files):
            lines.append(f"<region> lovel={lo} hivel={hi} sample={f.relative_to(root).as_posix()}")
            # The snare was recorded on two mics at once: the bottom one sounds with the top one
            under = f.with_name(f.name.replace("snare-top", "snare-bottom"))
            if under != f and under.exists():
                lines.append(f"<region> lovel={lo} hivel={hi} sample={under.relative_to(root).as_posix()}")
    (root / "Open Source Drum Kit.sfz").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("Open Source Drum Kit:", len(lines), "lines")


def nice(name):
    """'SampleData/Sample00 (kick stop 5).flac' -> 'kick stop 5.flac'"""
    return re.sub(r"^Sample\d+ \((.*)\)$", r"\1", Path(name).stem) + ".flac"


def two_handed():
    root = KITS / "Acoustic Kit Two Handed"
    xrni = root / "AcousticKitTwoHanded.xrni"
    if not xrni.exists():
        return
    with zipfile.ZipFile(xrni) as z:
        audio = [n for n in z.namelist() if n.startswith("SampleData/") and n.lower().endswith(".flac")]
        samples_dir = root / "Samples"
        samples_dir.mkdir(exist_ok=True)
        for n in audio:
            (samples_dir / nice(n)).write_bytes(z.read(n))
        xml = ET.fromstring(z.read("Instrument.xml"))
    by_index = sorted(audio)
    lines = ["// Acoustic Kit Two Handed by crash_noise_division (CC0). Map made by tools/map_kits.py from the Renoise instrument.",
             "<global> loop_mode=one_shot amp_veltrack=0"]
    for i, s in enumerate(xml.iter("Sample")):
        m = s.find("Mapping")
        if m is None or i >= len(by_index) or (m.findtext("Layer") or "").startswith("Note-Off"):
            continue
        lines.append(f"<region> lokey={m.findtext('NoteStart')} hikey={m.findtext('NoteEnd')} lovel={max(1, int(m.findtext('VelocityStart') or 1))} "
                     f"hivel={m.findtext('VelocityEnd')} sample=Samples/{nice(by_index[i])}")
    (root / "Acoustic Kit Two Handed.sfz").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("Two Handed:", len(lines), "lines")


def sonic_pi():
    root = KITS / "Sonic Pi samples"
    if not root.exists():
        return
    # note -> samples soft to hard
    acoustic = {36: ["drum_bass_soft", "drum_bass_hard"], 35: ["drum_heavy_kick"], 38: ["drum_snare_soft", "drum_snare_hard"],
                41: ["drum_tom_lo_soft", "drum_tom_lo_hard"], 45: ["drum_tom_mid_soft", "drum_tom_mid_hard"], 48: ["drum_tom_hi_soft", "drum_tom_hi_hard"],
                42: ["drum_cymbal_closed"], 44: ["drum_cymbal_pedal"], 46: ["drum_cymbal_open"], 49: ["drum_cymbal_soft", "drum_cymbal_hard"],
                55: ["drum_splash_soft", "drum_splash_hard"], 56: ["drum_cowbell"]}
    electro = {36: ["bd_tek"], 35: ["bd_fat"], 38: ["elec_hi_snare"], 40: ["elec_filt_snare"], 37: ["elec_tick"], 39: ["elec_pop"],
               41: ["elec_fuzz_tom"], 42: ["hat_tap"], 44: ["hat_snap"], 46: ["hat_metal"], 49: ["elec_cymbal"], 51: ["ride_tri"], 56: ["perc_bell"]}
    for name, kit in (("Sonic Pi Acoustic", acoustic), ("Sonic Pi Electro", electro)):
        lines = ["// Sonic Pi samples (CC0, see README.md). Map made by tools/map_kits.py.", "<global> loop_mode=one_shot"]
        for note, samples in kit.items():
            hat = " group=1 off_by=1" if note in (42, 44, 46) else ""
            for i, s in enumerate(samples):
                lo, hi = (1, 127) if len(samples) == 1 else ((1, 80) if i == 0 else (81, 127))
                lines.append(f"<region> key={note}{hat} lovel={lo} hivel={hi} sample={s}.flac")
        (root / f"{name}.sfz").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("Sonic Pi: 2 kits")


def death_metal():
    """Hydrogen's DeathMetal kit: unpacked from the .h2drumkit in Downloads (file names only, nothing outside the folder)"""
    source = Path.home() / "Downloads" / "DeathMetal.h2drumkit"
    if not source.exists():
        return
    root = KITS / "DeathMetal"
    root.mkdir(exist_ok=True)
    with tarfile.open(source) as t:
        for member in t.getmembers():
            if member.isfile():
                (root / Path(member.name).name).write_bytes(t.extractfile(member).read())
    xml = ET.parse(root / "drumkit.xml").getroot()
    # Hydrogen's instrument id -> General MIDI note; ids 0 and 1 and 7 are copies of others, left out
    notes = {2: 36, 9: 35, 3: 37, 6: 38, 11: 40, 4: 39, 5: 31, 10: 32, 16: 48, 13: 47, 14: 45, 15: 43, 12: 41, 19: 42, 20: 44, 18: 46, 22: 26, 21: 27,
             25: 49, 26: 57, 27: 56, 8: 28, 23: 52, 24: 58, 29: 51, 28: 53, 30: 55, 31: 54}
    lines = ["// DeathMetal by archman, from Hydrogen's library (licence stated there: CC-Attribution). Map made by tools/map_kits.py.",
             "<global> loop_mode=one_shot amp_veltrack=0"]
    for i in xml.find("instrumentList"):
        note = notes.get(int(i.findtext("id")))
        if note is None:
            continue
        left, right = float(i.findtext("pan_L") or 1), float(i.findtext("pan_R") or 1)
        pan = round((right - left) * 100)
        hat = " group=1 off_by=1" if note in (42, 44, 46, 26) else ""
        lines.append(f"<group> key={note} amplitude={round(float(i.findtext('volume') or 1) * 100)} pan={pan}{hat}")
        for layer in i.findall("layer"):
            lo = max(1, round(float(layer.findtext("min")) * 127) + (1 if float(layer.findtext("min")) > 0 else 0))
            hi = round(float(layer.findtext("max")) * 127)
            lines.append(f"<region> lovel={lo} hivel={hi} sample={layer.findtext('filename')}")
    (root / "DeathMetal.sfz").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("DeathMetal:", len(lines), "lines")


open_source_drum_kit()
two_handed()
sonic_pi()
death_metal()
