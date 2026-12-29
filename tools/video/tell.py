"""The facts of measure.py in plain words: what stands out and at which second to look, then everything else as a list. No program of its own."""
from measure import CLEAR


def at_once(ms):
    return "at once" if ms < 60 else "quickly" if ms < 160 else "softly"


def several(times, most=6):
    return ", ".join(f"{t:.2f}" for t in times[:most]) + (f" and {len(times) - most} more" if len(times) > most else "") + " s"


def evenness(percent):
    return "smooth" if percent < 5 else "nearly smooth" if percent < 12 else "uneven" if percent < 30 else "very jerky"


def change(c, who):
    turned = " (one direction into another)" if c["kind"] == "turns round" else ""
    return f"{who} {c['kind']} {at_once(c['within_ms'])} at {c['time']:.2f} s: from {c['from_speed']:.2f} to {c['to_speed']:.2f} w/s within {c['within_ms']:.0f} ms{turned}"


def what_stands_out(f):
    """[(how bad 0..10, sentence, second to look at)], the worst first."""
    out = []
    say = lambda bad, words, at=None: out.append((bad, words, at))      # noqa: E731
    p = f["whole_picture"]
    for o in f["odd_frames"][:6]:
        how = [f"everything stands {100 * o['out_of_line_by']:.1f} % of the width out of line" if o["out_of_line_by"] else "", f"{abs(o['brighter_by']):.0f} levels {'brighter' if o['brighter_by'] > 0 else 'darker'}" if abs(o["brighter_by"]) > 3 else ""]
        how = ", ".join(h for h in how if h) or "something is there, or gone, for one frame"
        say(9, f"at {o['time']:.3f} s one single frame (number {o['frame'] + f['first_number']}) is unlike both of its neighbours ({o['where']}: {how})", o["time"])
    jumps = [(j["time"], f"the whole picture jumps by {100 * j['way']:.1f} % of its width", j["way"]) for j in p["jumps"]]
    jumps += [(j["time"], f"a thing jumps by {100 * j['way']:.1f} % of the width", j["way"]) for t in f["things"] if (t["unevenness_percent"] or 0) < CLEAR for j in t["jumps"]]
    for t, words, way in sorted(jumps, key=lambda j: -j[2])[:5]:
        say(8 if way > 0.02 else 6, f"at {t:.3f} s {words} from one frame to the next, unlike before and after", t)
    for j in f["leaps"][:5]:
        say(4.5, f"at {j['time']:.3f} s something jumps far, appears or goes away from one frame to the next ({j['where']})", j["time"])
    r = f["repeated"]
    combs = f["combs"] if not r["every"] else []
    for who in dict.fromkeys(c["what"] for c in combs):
        c = [c for c in combs if c["what"] == who]
        say(8.5, f"{who} moves on only in every second frame, or much more in every second one, as if there were {f['rate'] / 2:g} pictures a second: " + ", ".join(f"{q['from']:.2f} to {q['to']:.2f}" for q in c[:6]) + " s", (c[0]["from"] + c[0]["to"]) / 2)
    in_combs = [t for t in r["times"] if any(c["from"] - 0.05 <= t <= c["to"] + 0.05 for c in f["combs"])]
    alone = [t for t in r["times"] if t not in in_combs]
    if r["every"]:
        say(7, f"one frame in {r['every']} only repeats the one before: there are {f['new_pictures_per_second']:g} new pictures a second, not {f['rate']:g}", r["times"][0])
    elif alone:
        say(min(8, 4 + len(alone) / 3), f"{len(alone)} frame{'s' if len(alone) > 1 else ''} in the middle of movement repeat{'s' if len(alone) == 1 else ''} the one before (it hangs): {several(alone)}", alone[0])
    late = f["frame_times"]
    if late["late_count"]:
        say(min(8, 4 + late["longest_ms"] / 40), f"{late['late_count']} frame{'s come' if late['late_count'] > 1 else ' comes'} late, the longest gap is {late['longest_ms']:.0f} ms instead of {late['usual_ms']:.1f}: {several([q['time'] for q in late['late']])}", late["late"][0]["time"])
    if f["torn"]:
        say(7, f"{len(f['torn'])} frame{'s are' if len(f['torn']) > 1 else ' is'} torn (part of the picture is still the old one): {several([q['time'] for q in f['torn']])}", f["torn"][0]["time"])
    for g in f["flicker"][:3]:
        say(min(8, 2 + g["percent"] / 10 * (0.3 + g["share"])) if g["share"] > 0.03 else 2, f"{g['where']} flickers evenly, {g['hertz']:g} times a second by {g['percent']:.0f} %, from {g['from']:.1f} to {g['to']:.1f} s" + ("" if g["share"] > 0.6 else f" ({100 * g['share']:.0f} % of the picture)"), (g["from"] + g["to"]) / 2)
    for b in f["blinks"][:3]:
        say(7 if b["share"] > 0.04 else 4, f"something blinks ({b['where']}, {100 * b['share']:.0f} % of the picture): it goes on and off at once, {b['changes']} changes from {b['from']:.2f} to {b['to']:.2f} s", (b["from"] + b["to"]) / 2)
    for c in f["cuts"][:6]:
        say(5, f"a cut at {c['time']:.3f} s" + (f", behind {c['frames_between']} {c['between_is'] if c['between_is'] != 'something else' else 'other'} frame{'s' if c['frames_between'] > 1 else ''}" if c["frames_between"] else ""), c["time"])
    for who, m in [("the picture", p)] + [("a thing", t) for t in f["things"] if (t["unevenness_percent"] or 0) < CLEAR]:
        for c in sorted(m["changes"], key=lambda c: c["within_ms"] / (0.2 + abs(c["to_speed"] - c["from_speed"])))[:3 if m is p else 1]:
            if c["within_ms"] < 120:
                say((5 if c["within_ms"] < 60 else 3) - (0 if m is p else 1), change(c, who), c["time"])
        if m["unevenness_percent"] is not None and m["unevenness_percent"] >= 12 and not (f["combs"] or r["every"]):
            say(min(6, 3 + m["unevenness_percent"] / 20), f"{who} moves {'unevenly' if m['unevenness_percent'] < 30 else 'very jerkily'}: from frame to frame its speed is {m['unevenness_percent']:.0f} % off", m.get("from"))
    for q in sorted(f["flashes"], key=lambda q: -q["levels"] * q["share"] ** 0.5)[:3]:
        big = q["share"] > 0.3
        say(4 if big else 2, f"{'a flash' if q['falls_back'] else 'light goes on'} at {q['time']:.3f} s ({'the whole picture' if q['share'] > 0.6 else q['where']}, {q['levels']:.0f} levels brighter)", q["time"])
    for q in (f["sound"] or {}).get("pairs", []):
        ms = q["sound_later_by_ms"]
        if ms > 60 or ms < -35:                                 # sound may lag a little, as it does in nature, but hardly lead
            say(6 if ms > 120 or ms < -60 else 4, f"the sound at {q['sound']:.3f} s comes {abs(ms):.0f} ms {'after' if ms > 0 else 'before'} what it seems to belong to ({q['what']}, {q['picture']:.3f} s)", q["picture"])
    return sorted(out, key=lambda o: -o[0])


def in_words(f):
    """The first paragraph."""
    p = f["whole_picture"]
    if f["frames"] < 3:
        return f"{f['frames']} frame{'s' if f['frames'] > 1 else ''}, too few to say anything about motion."
    even = p["unevenness_percent"]
    parts = []
    if p["peak_speed"] > 0.03:
        parts.append(f"The whole picture moves, at up to {p['peak_speed']:.2f} widths a second" + (f"; {evenness(even)}" if even is not None else ""))
    elif f["still_share"] > 0.95:
        parts.append("Nothing moves")
    else:
        parts.append("The picture as a whole rests")
    steady = [t for t in f["things"] if (t["unevenness_percent"] or 0) < CLEAR]
    if steady:
        t = max(steady, key=lambda t: t["to"] - t["from"])
        parts.append(f"a thing in it moves from {t['from']:.2f} to {t['to']:.2f} s, at up to {t['peak_speed']:.2f} w/s" + (f"; {evenness(t['unevenness_percent'])}" if t["unevenness_percent"] is not None else ""))
    found = what_stands_out(f)
    text = ". ".join(q[0].upper() + q[1:] for q in parts) + ". "
    if not found:
        return text + "Nothing jumps, repeats, flickers, tears or starts abruptly."
    text += "What stands out: " + "; ".join(q[1] for q in found[:5]) + (f"; and {len(found) - 5} smaller things" if len(found) > 5 else "") + "."
    look = []
    for _, _, t in found:
        if t is not None and all(abs(t - u) > 0.25 for u in look):
            look.append(t)
    return text + (f" Look closer with --at {', '.join(f'{t:.2f}' for t in look[:4])}." if look else "")


def text(f, name):
    """facts.txt"""
    p = f["whole_picture"]
    rows = [f"{name}: {f['words']}", "", "All of what stands out, the worst first:"]
    rows += [f"  {'-' if t is None else f'{t:.2f}':>7} s  {w}" for _, w, t in what_stands_out(f)] or ["  nothing"]
    ft = f["frame_times"]
    rows += ["", f"file: {f['width']} x {f['height']}, {f['codec']}{', ' + f['colours'] if f.get('colours') else ''}; looked at {f['from']:.2f} to {f['to']:.2f} s, {f['frames']} frames",
             f"rate: the file says {f['rate_said']:g}, usual time between frames {ft['usual_ms']:g} ms ({f['rate']:g} a second), longest {ft['longest_ms']} ms, spread {ft['spread_ms']} ms, late {ft['late_count']}",
             f"new pictures a second while something moves: {f['new_pictures_per_second']}; repeated frames: {f['repeated']['count']}" + (f" (numbers {', '.join(str(i + f['first_number']) for i in f['repeated']['frames'][:20])})" if f["repeated"]["count"] else "") + f"; nothing at all changes in {100 * f['still_share']:.0f} % of the frames"]
    rows += [f"note: {n}" for n in f["notes"]]
    rows += ["", "The whole picture (speeds in widths of the picture a second; right, down, larger, clockwise are positive):",
             f"  went {p['way_right']:+.2f} widths to the right and {p['way_down']:+.2f} down, grew {p['zoom']:.3g} times, turned by {p['turn_degrees']:+.1f} degrees; peak {p['peak_speed']:.2f} w/s; unevenness from frame to frame {p['unevenness_percent']} %; known in {100 * p['known_share']:.0f} % of the frames"]

    def moves(m):
        ms = lambda v: "-" if v is None else f"{v:.0f} ms"      # noqa: E731
        for e in m["events"][:15]:
            yield f"  {e['from']:7.2f} to {e['to']:6.2f} s: {e['speed']:.2f} w/s, rises in {ms(e['rises_in_ms'])}, falls in {ms(e['falls_in_ms'])}, went {e['way']:.2f} widths, peak acceleration {e['acceleration']:.1f} w/s2, jerk / speed {e['jerk_against_speed']:.0f} per s2"
        for c in m["changes"]:
            yield f"  {c['time']:7.2f} s: {c['kind']}, {c['from_speed']:.2f} to {c['to_speed']:.2f} w/s within {c['within_ms']:.0f} ms ({at_once(c['within_ms'])})"
    rows += moves(p)
    rows += [f"  {c['from']:7.2f} to {c['to']:6.2f} s: {c['what']} moves (mostly) in every second frame only" for c in f["combs"]]
    for i, t in enumerate(f["things"][:6], 1):
        rows += ["", f"Thing {i} (the largest that moves otherwise; it may be another one after a while), {t['from']:.2f} to {t['to']:.2f} s, from {t['at_first']} to {t['at_last']} (shares of width and height), peak {t['peak_speed']:.2f} w/s, unevenness {t['unevenness_percent']} %:"]
        rows += moves(t) if (t["unevenness_percent"] or 0) < CLEAR else ["  too restless to say more: probably many things, not one"]
    if f["flicker"]:
        rows += ["", "Flicker (from dark to bright, of the brightness there):"] + [f"  {g['from']:7.2f} to {g['to']:6.2f} s: {g['hertz']:5.1f} Hz, {g['percent']:.0f} %, {g['where']} at {g['at']}, {100 * g['share']:.0f} % of the picture" for g in f["flicker"]]
    if f["blinks"]:
        rows += ["", "Blinking, at no even beat:"] + [f"  {b['from']:7.2f} to {b['to']:6.2f} s: {b['changes']} changes of {b['levels']:.0f} levels, {b['where']}, {100 * b['share']:.0f} % of the picture" for b in f["blinks"]]
    if f["flashes"]:
        rows += ["", "Sudden light:"] + [f"  {q['time']:7.3f} s (frame {q['frame'] + f['first_number']}): {q['levels']:.0f} levels, {q['where']} at {q['at']}, {100 * q['share']:.0f} % of the picture, {'goes away again' if q['falls_back'] else 'stays'}" for q in f["flashes"][:25]]
    s = f["sound"]
    if s:
        rows += ["", f"Sound ({s['lufs']} LUFS; tools/sound/look.py says more), begins at: " + (", ".join(f"{o['at']:.3f}" for o in s["onsets"][:40]) or "-") + " s"]
        rows += [f"  {q['sound_later_by_ms']:+5.0f} ms: sound {q['sound']:.3f} s, picture {q['picture']:.3f} s ({q['what']})" for q in s["pairs"][:30]]
    else:
        rows += ["", "no sound"]
    return "\n".join(rows) + "\n"
