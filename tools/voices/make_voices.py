"""Sunset City's voices, made with VoxCPM2 (openbmb, Apache-2.0): every character's voice is designed from a description of a person who does not
exist (cast.json), then speaks its lines with a direction for each (lines.json, written by lines.mjs from the script and acting.json).

  python make_voices.py design <model folder> <out folder> [names...]                 several tries of every character's voice
  python make_voices.py lines  <model folder> <out folder> <lines.json> [tries]       every line in its character's chosen voice (voices/<name>.flac)
  python make_voices.py judge  <out folder> <lines.json>                              listens to every take: the words, the quality, whose voice it is
  python make_voices.py choose <out folder> <lines.json> <final folder>               the best take of each line, trimmed and evened out

Files already there are kept, so it can be stopped and started again."""
import json, os, re, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
TRIES = {"you_m": 5, "you_f": 5, "lu": 4, "dez": 4, "nico": 4, "pops": 4, "wire": 4, "crane": 4, "reyes": 4, "vance": 4, "thug": 4, "rufus": 4, "cop1": 4, "cop2": 4}
read = lambda p: json.load(open(p, encoding="utf-8"))


def engine(folder):
    import torch
    from voxcpm import VoxCPM
    return VoxCPM.from_pretrained(folder, load_denoiser=False, optimize=torch.cuda.is_available() and os.name != "nt")


def steps():
    import torch
    return 16 if torch.cuda.is_available() else 10          # (a graphics card has time for finer work)


def save(path, wav, rate):
    import soundfile as sf
    tmp = path + ".part.wav"
    sf.write(tmp, wav, rate)
    os.replace(tmp, path)


def voice(name):
    p = os.path.join(HERE, "voices", name)
    return p + ".flac" if os.path.exists(p + ".flac") else p + ".wav"


def design(model, out, names):
    import torch
    cast = read(os.path.join(HERE, "cast.json"))
    os.makedirs(out, exist_ok=True)
    todo = [(k, n) for n in range(5) for k in cast if n < TRIES.get(k, 3) and (not names or k in names)]
    todo = [(k, n) for k, n in todo if not os.path.exists(os.path.join(out, "%s_%d.wav" % (k, n)))]
    m = engine(model) if todo else None
    for i, (k, n) in enumerate(todo):
        t = time.time()
        torch.manual_seed(1000 + 77 * n + sum(map(ord, k)))
        w = m.generate(text="(%s)%s" % (cast[k]["design"], cast[k]["sample"]), cfg_value=2.0, inference_timesteps=steps())
        save(os.path.join(out, "%s_%d.wav" % (k, n)), w, m.tts_model.sample_rate)
        print("%d of %d: %s_%d, %.1f s of speech in %.0f s" % (i + 1, len(todo), k, n, len(w) / m.tts_model.sample_rate, time.time() - t), flush=True)


def lines(model, out, path, tries=0):
    """lines.json: [{"id": file name, "voice": who, "say": text, "how": direction, "tries": n}]"""
    import torch
    todo = read(path)
    os.makedirs(out, exist_ok=True)
    jobs = [(l, n) for n in range(tries or 3) for l in todo if n < (tries or l.get("tries", 1)) and not os.path.exists(os.path.join(out, "%s.%d.wav" % (l["id"], n)))]
    m = engine(model) if jobs else None
    began = time.time()
    for i, (l, n) in enumerate(jobs):
        t = time.time()
        torch.manual_seed(5000 + n + sum(map(ord, l["id"])))
        say = ("(%s)" % l["how"] if l.get("how") else "") + l["say"]
        w = m.generate(text=say, reference_wav_path=voice(l["voice"]), cfg_value=2.0, inference_timesteps=steps())
        save(os.path.join(out, "%s.%d.wav" % (l["id"], n)), w, m.tts_model.sample_rate)
        s = time.time() - began
        print("%d of %d: %s.%d, %.1f s of speech in %.1f s, about %.0f minutes to go" % (i + 1, len(jobs), l["id"], n, len(w) / m.tts_model.sample_rate, time.time() - t, s / (i + 1) * (len(jobs) - i - 1) / 60), flush=True)


ONES = "zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split()
TENS = "zero ten twenty thirty forty fifty sixty seventy eighty ninety".split()


def number(n):
    if n < 20: return ONES[n]
    if n < 100: return TENS[n // 10] + ("" if n % 10 == 0 else " " + ONES[n % 10])
    if n < 1000: return ONES[n // 100] + " hundred" + ("" if n % 100 == 0 else " " + number(n % 100))
    if n < 1000000: return number(n // 1000) + " thousand" + ("" if n % 1000 == 0 else " " + number(n % 1000))
    return str(n)


def words(s):
    s = s.lower().replace("’", "'").replace(",000", "000")
    s = re.sub(r"\$(\d+)", r"\1 dollars", s)
    s = re.sub(r"(\d+):(\d\d)", lambda m: number(int(m[1])) + " " + ("" if m[2] == "00" else number(int(m[2]))), s)
    s = re.sub(r"\d+", lambda m: " " + number(int(m[0])) + " ", s)
    for a, b in ((r"\bmr\b\.?", "mister"), (r"\bmrs\b\.?", "missus"), (r"\bdr\b\.?", "doctor"), (r"\bst\b\.?", "street"), (r"\bok\b", "okay"), (r"\bgonna\b", "going to"), (r"\bwanna\b", "want to"), (r"\bgotta\b", "got to"), (r"\b'cause\b", "because"), (r"\band\b", "and")):
        s = re.sub(a, b, s)
    return re.sub(r"[^a-z' ]", " ", s).replace("'", "").split()


def wrong(a, b):          # the share of words that came out wrong
    a, b = words(a), words(b)
    if "".join(a) == "".join(b): return 0.0
    D = list(range(len(b) + 1))
    for i, x in enumerate(a, 1):
        p, D[0] = D[:], i
        for j, y in enumerate(b, 1): D[j] = min(p[j] + 1, D[j - 1] + 1, p[j - 1] + (x != y))
    return D[-1] / max(1, len(a))


def judge(out, path):
    import warnings; warnings.filterwarnings("ignore")
    import numpy as np, soundfile as sf, librosa
    from faster_whisper import WhisperModel
    from resemblyzer import VoiceEncoder, preprocess_wav
    from speechmos import dnsmos
    file = os.path.join(out, "judged.json")
    have = read(file) if os.path.exists(file) else {}
    todo = [(l, n) for n in range(6) for l in read(path) if "%s.%d" % (l["id"], n) not in have and os.path.exists(os.path.join(out, "%s.%d.wav" % (l["id"], n)))]
    if not todo: return print("nothing new to judge")
    W = WhisperModel("small.en", device="cpu", compute_type="int8", cpu_threads=max(2, (os.cpu_count() or 4) // 2)); E = VoiceEncoder("cpu", verbose=False); own = {}
    def load(p):
        y, sr = sf.read(p); y = y if y.ndim == 1 else y.mean(1)
        return y, sr, librosa.resample(y.astype(np.float32), orig_sr=sr, target_sr=16000)
    def who(y16): return E.embed_utterance(preprocess_wav(y16, source_sr=16000))
    for i, (l, n) in enumerate(todo):
        k = "%s.%d" % (l["id"], n)
        try:
            if l["voice"] not in own: own[l["voice"]] = who(load(voice(l["voice"]))[2])
            y, sr, y16 = load(os.path.join(out, k + ".wav"))
            said = " ".join(s.text for s in W.transcribe(y16, language="en", initial_prompt=l["say"] if len(l["say"]) < 24 else None)[0]).strip()
            long = np.pad(y16, (0, max(0, 9 * 16000 + 160 - len(y16))), mode="wrap") if len(y16) else y16
            m = dnsmos.run(np.clip(long, -1, 1), 16000)
            have[k] = dict(wrong=round(wrong(l["say"], said), 3), mos=round(float(m["ovrl_mos"]), 2), sig=round(float(m["sig_mos"]), 2), alike=round(float(np.dot(own[l["voice"]], who(y16))), 3), secs=round(len(y) / sr, 2), pace=round(len(l["say"]) / (len(y) / sr), 1), heard=said)
        except Exception as e:
            have[k] = dict(wrong=1, mos=0, sig=0, alike=0, secs=0, pace=0, heard="could not be judged: %s" % e)
        if i % 20 == 19 or i == len(todo) - 1:
            json.dump(have, open(file, "w", encoding="utf-8")); print("judged %d of %d" % (i + 1, len(todo)), flush=True)


def worth(h, l):          # one number for a take: the words first, then the voice, then how clean it sounds
    slow = max(0, 7 - h["pace"]) * .12 if len(l["say"]) > 25 else 0
    return -4 * h["wrong"] + 2.2 * h["alike"] + .8 * h["mos"] + .4 * h["sig"] - slow


def choose(out, path, final):
    import numpy as np, soundfile as sf
    os.makedirs(final, exist_ok=True)
    have, best, again = read(os.path.join(out, "judged.json")), {}, []
    for l in read(path):
        takes = [("%s.%d" % (l["id"], n), have["%s.%d" % (l["id"], n)]) for n in range(6) if "%s.%d" % (l["id"], n) in have]
        if not takes: again.append(l["id"]); continue
        k, h = max(takes, key=lambda t: worth(t[1], l))
        best[l["id"]] = dict(take=k, **h)
        if h["wrong"] > .13 or h["alike"] < .6 or h["mos"] < 2.4: again.append(l["id"])
        y, sr = sf.read(os.path.join(out, k + ".wav")); y = y if y.ndim == 1 else y.mean(1)
        e = np.convolve(np.abs(y), np.ones(sr // 100) / (sr // 100), "same"); on = np.nonzero(e > max(.004, e.max() * .018))[0]          # (quiet at either end cut away)
        if len(on): y = y[max(0, on[0] - sr // 20):on[-1] + sr // 8]
        f = min(len(y) // 4, sr // 100); y[:f] *= np.linspace(0, 1, f); y[-f:] *= np.linspace(1, 0, f)
        b = np.array([np.mean(y[i:i + sr // 10] ** 2) for i in range(0, max(1, len(y) - sr // 10), sr // 20)] or [np.mean(y ** 2)]); b = b[b > b.max() * .03]
        y = y * (.085 / np.sqrt(b.mean())); p = np.abs(y).max(); y = y * min(1, .89 / p)          # (all as loud as each other, never clipped)
        sf.write(os.path.join(final, l["id"] + ".flac"), y, sr, subtype="PCM_16")
    json.dump(dict(best=best, again=again), open(os.path.join(final, "chosen.json"), "w", encoding="utf-8"))
    print(len(best), "lines chosen,", len(again), "to record again")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["design"]: design(a[1], a[2], a[3:])
    elif a[:1] == ["lines"]: lines(a[1], a[2], a[3], int(a[4]) if len(a) > 4 else 0)
    elif a[:1] == ["judge"]: judge(a[1], a[2])
    elif a[:1] == ["choose"]: choose(a[1], a[2], a[3])
    else: print(__doc__)
