"""Turns voice_lines.tsv into the table the game reads and, when a speech model is present, into sounds.

python make_voices.py          the table, and any sound that is missing or whose words changed
python make_voices.py table    only the table

Needs: pip install kokoro-onnx scipy, best in an environment of its own.

The sounds come from Kokoro-82M (Apache 2.0) through kokoro-onnx, run on this computer. Put kokoro-v1.0.onnx and voices-v1.0.bin
in the folder named by RFE_VOICE_MODEL, or in Saved/VoiceModel. Without them the game still shows every line as a caption.
"""
import hashlib, json, os, pathlib, sys

HERE = pathlib.Path(__file__).resolve().parent
PROJECT = HERE.parent
OUT = PROJECT / "Saved" / "GeneratedVoice"
TABLE = PROJECT / "Source" / "RoomForEight" / "RFEVoiceLines.inl"
MODEL = pathlib.Path(os.environ.get("RFE_VOICE_MODEL", PROJECT / "Saved" / "VoiceModel"))
# Voice, speed, and a small pitch change in semitones so nobody sounds like the stock voice.
CAST = {"C": ("bf_emma", 1.04, 0.0), "1": ("am_fenrir", 1.12, -1.0), "2": ("af_bella", 1.02, 0.3), "3": ("bm_george", 1.08, -0.6),
        "4": ("am_puck", 1.02, 0.8), "5": ("af_kore", 1.10, -0.5), "6": ("bm_fable", 1.30, 0.0)}
# Cries the model would read as words or spell out, in its own sound alphabet.
CRIES = {"Ow!": "ˈaʊ!", "Agh!": "ˈæɑː!", "Ngh!": "ˈʌŋ!", "Aaagh!": "ˈæːɑːː!", "No, no, aah!": "nˈoʊ, nˈoʊ, ˈæːɑː!"}
SHOUTED = {"Pain", "Dying"}
HURRIED = {"FightTalk", "RunTalk"}  # Under fire: faster and harder.


def read():
    lines, notes = [], {}
    for raw in (HERE / "voice_lines.tsv").read_text(encoding="utf-8").splitlines():
        if not raw.strip() or raw.startswith("#"):
            continue
        part = [p.strip() for p in raw.split("|")] + [""] * 4
        id_, when, who, words, source, checked, until = part[:7]
        if when == "Source":
            assert source and checked and until, "a current line needs a source, a check date and an end date: " + raw
            notes[id_] = until
            continue
        lines.append(dict(id=id_, when=when, who=who, words=words))
    turns = {}
    for l in lines:
        l["turn"] = turns.get(l["id"], 0)
        turns[l["id"]] = l["turn"] + 1
        l["until"] = notes.get(l["id"], "")
        l["name"] = l["id"] + ("_%d" % l["turn"] if l["when"] in ("Banter", "FightTalk", "RunTalk") else "")
    return lines


def clips(lines):
    for l in lines:
        for who in ("123456" if l["who"] == "*" else l["who"]):
            yield "V_%s_%s" % (l["name"], who), who, l


def table(lines):
    rows = ["// Written by Tools/make_voices.py from Tools/voice_lines.tsv. Change the words there."]
    for l in lines:
        day = l["until"].replace("-", "") or "0"
        rows.append('{ TEXT("%s"), TEXT("%s"), TEXT("%s"), %d, TEXT(\'%s\'), %s },' % (l["name"], l["when"], l["words"].replace('"', '\\"'), l["turn"], l["who"], day))
    text = "\n".join(rows) + "\n"
    if not TABLE.exists() or TABLE.read_text(encoding="utf-8") != text:
        TABLE.write_text(text, encoding="utf-8", newline="\n")


def treat(x, rate, semitones, shouted, control):
    """Pitch, then a helmet radio: narrow band, a little grit, even level."""
    import numpy as np
    from scipy.signal import butter, resample, sosfilt
    f = 2 ** (semitones / 12)
    x = resample(x, int(len(x) / f)) if semitones else np.asarray(x)
    loud = np.flatnonzero(np.abs(x) > 0.012 * max(1e-6, np.abs(x).max()) + 0.003)
    if len(loud):
        x = x[max(0, loud[0] - int(0.02 * rate)):loud[-1] + int(0.06 * rate)]
    x = x / max(1e-6, np.abs(x).max())
    if shouted:
        x = np.tanh(x * 2.2) * 0.9
        x = sosfilt(butter(2, [140, 6500], "band", fs=rate, output="sos"), x)
    else:
        x = sosfilt(butter(3, [190, 4600 if control else 5600], "band", fs=rate, output="sos"), x)
        x = np.tanh(x * (1.7 if control else 1.35))
        rng = np.random.default_rng(len(x))
        x = x + 0.006 * sosfilt(butter(2, [900, 4000], "band", fs=rate, output="sos"), rng.normal(size=len(x)))
    n = int(0.008 * rate)
    x[:n] *= np.linspace(0, 1, n)
    x[-4 * n:] *= np.linspace(1, 0, 4 * n)
    return 0.86 * x / max(1e-6, np.abs(x).max())


def main():
    lines = read()
    table(lines)
    want = list(clips(lines))
    print("%d lines, %d sounds" % (len(lines), len(want)))
    if "table" in sys.argv[1:]:
        return
    onnx, voices = MODEL / "kokoro-v1.0.onnx", MODEL / "voices-v1.0.bin"
    if not onnx.exists():
        print("no speech model in", MODEL, "so no sounds were made")
        return
    import numpy as np
    import wave
    from kokoro_onnx import Kokoro
    speech = Kokoro(str(onnx), str(voices))
    OUT.mkdir(parents=True, exist_ok=True)
    seen = OUT / "made.json"
    made = json.loads(seen.read_text()) if seen.exists() else {}
    for name, who, l in want:
        voice, speed, pitch = CAST[who]
        shouted = l["when"] in SHOUTED or l["when"] in HURRIED
        speed *= 1.14 if l["when"] in HURRIED else 1
        key = hashlib.sha1(repr((voice, speed, pitch, l["words"], shouted, CRIES.get(l["words"]), 3)).encode()).hexdigest()
        if made.get(name) == key and (OUT / (name + ".wav")).exists():
            continue
        x, rate = speech.create(CRIES.get(l["words"], l["words"]), voice=voice, speed=speed, lang="en-gb" if voice[0] == "b" else "en-us", is_phonemes=l["words"] in CRIES, sentence_pause=0.16)
        x = treat(x, rate, pitch, shouted, who == "C")
        with wave.open(str(OUT / (name + ".wav")), "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(rate)
            f.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
        made[name] = key
        seen.write_text(json.dumps(made))
    keep = {n for n, _, _ in want}
    for old in OUT.glob("V_*.wav"):
        if old.stem not in keep:
            old.unlink()
    print("sounds ready in", OUT)


main()
