"""What look.py and compare.py share: any video, or a folder of pictures, as frames of a chosen size with the time of each, one after the other. No program of its own. ffmpeg, numpy and Pillow.

Frames never lie in memory together: `Film.frames` hands them on one at a time. The times are those in the file, not calculated from a rate, so uneven recordings stay uneven.
"""
import json
import math
import os
import pathlib
import re
import subprocess
import sys
import threading

import numpy as np
from PIL import Image

sys.path.append(str(pathlib.Path(__file__).resolve().parents[1] / "sound"))
import hear                                                     # noqa: E402  (what is outside gets the same limits here as there)

Unreadable = hear.Unreadable
LONGEST, MOST = 300.0, 20000                                    # seconds and frames that are looked at
LARGEST = 32 << 30                                              # bytes; a long recording of a screen has some
WIDEST, MOST_PIXELS = 16384, 64_000_000
SAFE = ["-protocol_whitelist", "file,pipe", "-format_whitelist", hear.FORMATS + ",gif,ivf,h264,hevc,yuv4mpegpipe"]
PICTURES = {".png", ".jpg", ".jpeg", ".bmp", ".ppm", ".webp", ".tif", ".tiff"}
KINDS = ["PNG", "JPEG", "BMP", "PPM", "WEBP", "TIFF"]
BRIGHT = {"smpte2084": "HDR (PQ)", "arib-std-b67": "HDR (HLG)"}
Image.MAX_IMAGE_PIXELS = MOST_PIXELS


def even(v):
    return max(2, round(v / 2) * 2)


def fraction(words):
    try:
        a, b = (float(w) for w in str(words).split("/"))
        return a / b if b > 0 and 0 < a / b < 10000 else None
    except ValueError:
        return None


def number(v):
    try:
        return float(v) if math.isfinite(float(v)) else None
    except (TypeError, ValueError):
        return None


class Film:
    """`frames(w, h)` yields (number, picture); after all of them `times` says when each is shown, in seconds from the beginning of the file. Numbers count from `begin`, and stay the same from one call to the next."""

    def __init__(self, path, begin=0.0, end=None, fps=None):
        self.path, self.begin, self.times, self.notes = pathlib.Path(path), begin, None, []
        if not (math.isfinite(begin) and begin >= 0 and (end is None or math.isfinite(end) and end > begin)):
            raise Unreadable("--from and --to must be seconds, the second later than the first")
        if not self.path.exists():
            raise Unreadable("there is no such file")
        self.longest = (end - begin) if end is not None else LONGEST
        self.asked = end is not None
        self.folder = self.path.is_dir()
        self._folder(fps, end) if self.folder else self._file()
        if not (8 <= self.width <= WIDEST and 8 <= self.height <= WIDEST and self.width * self.height <= MOST_PIXELS):
            raise Unreadable(f"its pictures are {self.width} x {self.height}; 8 to {WIDEST} a side and {MOST_PIXELS // 1000000} million pixels are the limit")

    def _folder(self, fps, end):
        rows = {}
        for f in self.path.iterdir():                           # one folder may hold several films: the longest is taken
            if f.suffix.lower() in PICTURES and f.is_file():
                digits = re.search(r"(\d{1,15})\D*$", f.stem)
                rows.setdefault((f.stem[:digits.start()] if digits else "", f.suffix.lower()) if digits else ("", "?"), []).append((int(digits.group(1)) if digits else 0, f.name, f))
        if not rows:
            raise Unreadable("there are no pictures in that folder")
        found = sorted(max(rows.values(), key=len))
        if len(rows) > 1:
            self.notes.append(f"{sum(map(len, rows.values())) - len(found)} other pictures in that folder were left out")
        missing = found[-1][0] - found[0][0] + 1 - len(found)
        if 0 < missing < len(found):
            self.notes.append(f"{missing} numbers are missing between {found[0][1]} and {found[-1][1]}")
        self.rate, self.first = fps or 60.0, found[0][0]
        if not 0.1 <= self.rate <= 1000:
            raise Unreadable("--fps must be between 0.1 and 1000")
        a, b = round(self.begin * self.rate), round(end * self.rate) if end is not None else len(found)
        self.files = [f for _, _, f in found[a:b]]
        if not self.files:
            raise Unreadable(f"there are only {len(found) / self.rate:.2f} s of it")
        most = min(MOST, len(self.files) if self.asked else int(LONGEST * self.rate))
        if len(self.files) > most:
            self.notes.append(f"only the first {most} of its {len(self.files)} pictures were looked at")
            self.files = self.files[:most]
        self.width, self.height = self._open(self.files[0]).size
        self.whole, self.sound, self.late, self.codec, self.colours = len(found) / self.rate, False, 0.0, "pictures", None

    @staticmethod
    def _open(file):
        try:
            p = Image.open(file, formats=KINDS)
            if p.size[0] * p.size[1] > MOST_PIXELS:
                raise ValueError("too many pixels")
            p.load()
            return p
        except Exception as why:                                # Pillow raises many kinds of errors for damaged pictures
            raise Unreadable(f"{file.name} cannot be read ({type(why).__name__})") from None

    def _file(self):
        if not self.path.is_file():
            raise Unreadable("that is neither a file nor a folder")
        size = self.path.stat().st_size
        if size == 0 or size > LARGEST:
            raise Unreadable("the file is empty" if size == 0 else f"the file is larger than {LARGEST >> 30} GB")
        self.name = "file:" + os.path.abspath(self.path)
        probe = hear.run(["ffprobe", "-v", "error", *SAFE, "-show_entries",
                          "stream=index,codec_type,codec_name,width,height,avg_frame_rate,r_frame_rate,start_time,color_transfer,sample_aspect_ratio:stream_side_data=rotation:stream_disposition=attached_pic:format=duration,start_time",
                          "-of", "json", self.name], 60)
        if probe.returncode:
            raise Unreadable(f"ffmpeg cannot read it ({hear.said(probe)})")
        found = json.loads(probe.stdout or b"{}")
        streams = found.get("streams", [])
        films = [s for s in streams if s.get("codec_type") == "video" and not s.get("disposition", {}).get("attached_pic")]
        if not films:
            raise Unreadable("there are no moving pictures in it" + (" (for sounds: tools/sound/look.py)" if any(s.get("codec_type") == "audio" for s in streams) else ""))
        s = films[0]
        self.index, self.codec = int(s["index"]), str(s.get("codec_name"))
        self.width, self.height = int(s.get("width") or 0), int(s.get("height") or 0)
        shape = fraction(str(s.get("sample_aspect_ratio")).replace(":", "/"))
        if shape and shape != 1 and 0.1 < shape < 10:           # pixels that are not square
            self.width = round(self.width * shape)
        turned = next((number(d.get("rotation")) for d in s.get("side_data_list", []) if "rotation" in d), 0) or 0
        if round(turned / 90) % 2:                              # ffmpeg turns it upright by itself, only the size must be known
            self.width, self.height = self.height, self.width
        if turned:
            self.notes.append(f"it is stored turned by {turned:g} degrees and was turned upright")
        self.rate = fraction(s.get("avg_frame_rate")) or fraction(s.get("r_frame_rate")) or 30.0
        self.whole = number(found.get("format", {}).get("duration"))
        self.colours = BRIGHT.get(s.get("color_transfer"))
        start = number(found.get("format", {}).get("start_time")) or 0.0
        sounds = [q for q in streams if q.get("codec_type") == "audio"]
        self.sound = bool(sounds)
        self.late = max(0.0, (number(sounds[0].get("start_time")) or 0.0) - start - self.begin) if sounds else 0.0     # a sound track may begin after the pictures
        if self.whole is not None and self.begin >= self.whole:
            raise Unreadable(f"it is only {self.whole:.2f} s long")

    def fit(self, longest):
        """The size of its pictures if the longer side has so many pixels; never larger than they are."""
        f = min(1.0, longest / max(self.width, self.height))
        return even(self.width * f), even(self.height * f)

    def work_size(self, longest):
        """The same for measuring, where nothing may be narrower than what is counted in it: a tiny film is enlarged, a very long and thin one is widened."""
        f = max(min(1.0, longest / max(self.width, self.height)), min(72 / min(self.width, self.height), 2 * longest / max(self.width, self.height)))
        return max(72, even(self.width * f)), max(72, even(self.height * f))

    def frames(self, w, h, picks=None):
        """All frames in w x h pixels, or only those with the numbers `picks` (sorted)."""
        if self.folder:
            yield from self._from_folder(w, h, picks)
        else:
            yield from self._from_ffmpeg(w, h, picks)

    def _from_folder(self, w, h, picks):
        for i in range(len(self.files)) if picks is None else picks:
            p = self._open(self.files[i])
            if p.mode in ("RGBA", "LA", "P"):
                p = p.convert("RGBA").convert("RGB")
            if p.mode.startswith("I") or p.mode == "F":         # 16 bits
                v = np.asarray(p, np.float32)
                p = Image.fromarray(np.clip(v / (257 if v.max() > 255 else 1), 0, 255).astype(np.uint8))
            yield i, np.asarray(p.convert("RGB").resize((w, h), Image.BOX if w < p.size[0] else Image.BILINEAR))
        if picks is None:
            self.times = self.begin + np.arange(len(self.files)) / self.rate

    def _from_ffmpeg(self, w, h, picks):
        steps = [f"scale={w}:{h}:flags=area"]
        if self.colours:                                        # brought into what a usual screen can show; without this it would be grey and dim
            steps = [f"zscale=w={w}:h={h}:t=linear:npl=203,format=gbrpf32le,tonemap=mobius:desat=0,zscale=p=bt709:t=bt709:m=bt709:r=full"]
        many = MOST if picks is None else len(picks)
        if picks is not None:
            steps.insert(0, "select='" + "+".join(f"eq(n\\,{int(i)})" for i in picks) + "'")
        steps += ["format=rgb24", "showinfo=checksum=0"]
        where = (["-ss", f"{self.begin:.6f}"] if self.begin else []) + ["-t", f"{self.longest:.6f}"]
        command = ["ffmpeg", "-nostdin", "-hide_banner", "-nostats", "-v", "info", "-hwaccel", "none", "-threads", "2", *SAFE, *where, "-i", self.name, "-map", f"0:{self.index}", "-an", "-sn", "-dn",
                   "-vf", ",".join(steps), "-fps_mode", "passthrough", "-frames:v", str(many), "-f", "rawvideo", "-pix_fmt", "rgb24", "pipe:1"]
        times, last, size, got = [], [""], w * h * 3, 0

        def listen(pipe):
            for line in pipe:                                   # showinfo says when each frame is shown
                at = re.search(rb"\] n: *\d+ .*?pts_time:(\S+)", line)
                if at:
                    times.append(number(at.group(1).decode(errors="replace")))
                elif b"showinfo" not in line and re.search(rb"[Ee]rror|[Ii]nvalid|corrupt|[Ff]ail|missing", line):
                    last[0] = "".join(c for c in line.decode(errors="replace").strip()[-160:] if c.isprintable())

        try:
            p = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=max(size, 1 << 16))
        except FileNotFoundError:
            raise Unreadable("ffmpeg is not installed") from None
        ear = threading.Thread(target=listen, args=(p.stderr,), daemon=True)
        watch = threading.Timer(1800, p.kill)                   # a file that makes ffmpeg hang must not hang us
        ear.start(), watch.start()
        try:
            while got < many:
                data = p.stdout.read(size)
                if len(data) < size:
                    break
                yield (got if picks is None else picks[got]), np.frombuffer(data, np.uint8).reshape(h, w, 3)
                got += 1
            p.stdout.close()
            p.wait(60), ear.join(10)
        finally:
            watch.cancel()
            if p.poll() is None:
                p.kill(), p.wait()
        if picks is not None:
            return
        if not got:
            raise Unreadable(f"no pictures came out of it ({last[0] or 'no reason given'})")
        if last[0]:
            self.notes.append(f"it is damaged in places, or something in it is unusual ({last[0]})")
        at = np.array([math.nan if t is None else t for t in (times + [None] * got)[:got]]) + self.begin
        gone = np.isnan(at)
        if gone.all():
            at = self.begin + np.arange(got) / self.rate
        elif gone.any():
            at[gone] = np.interp(np.flatnonzero(gone), np.flatnonzero(~gone), at[~gone])
        self.backwards = int((np.diff(at) <= 0).sum())
        if self.backwards:
            self.notes.append(f"{self.backwards} frames are not later than the one before; their times were corrected")
            for i in range(1, got):
                at[i] = max(at[i], at[i - 1] + 1e-4)
        self.times = at
        if got == MOST:
            self.notes.append(f"only the first {MOST} frames were looked at, up to {at[-1]:.1f} s (the rest: --from)")
        elif not self.asked and self.whole and self.whole - self.begin > LONGEST + 1:
            self.notes.append(f"only {LONGEST:.0f} s of its {self.whole:.0f} s were looked at (the rest: --from)")

    def heard(self):
        """Its sound as (samples in one row, how many a second), so that sample 0 belongs to the time `begin`; None without one."""
        if not self.sound:
            return None
        lasts = float(self.times[-1] - self.begin) + 1.0
        try:
            x, rate, _ = hear.read(self.path, self.begin, self.begin + lasts)
        except Unreadable as why:
            self.notes.append(f"its sound could not be read: {why}")
            return None
        x = hear.one(x)
        return np.concatenate([np.zeros(int(self.late * rate), np.float32), x])[:int(lasts * rate)], rate


def picked(film, w, h, numbers):
    """Some frames of it by number, as Pillow pictures."""
    numbers = sorted(set(int(n) for n in numbers))
    out = {}
    for k in range(0, len(numbers), 60):
        out.update((i, Image.fromarray(p)) for i, p in film.frames(w, h, numbers[k:k + 60]))
    return out


def folder_for(film_path, begin, end):
    """The name of the folder for what is found: that of the file, and which part of it."""
    path = pathlib.Path(os.path.abspath(film_path))
    name = path.name if path.is_dir() else path.stem
    name = "".join(c if c.isprintable() and c not in '/\\:*?"<>|' else "_" for c in name) or "video"
    if begin or end is not None:
        name += f" from {begin:g}" + (f" to {end:g}" if end is not None else "")
    return name


def bare(folder, patterns):
    """Takes away what an earlier look left there, and nothing else."""
    folder.mkdir(parents=True, exist_ok=True)
    for p in patterns:
        for f in folder.glob(p):
            f.unlink()
