"""Who is in the streets of our town, and what they do: writes assets/models/town/people.txt (base/people.h).

    python3 tools/people/street.py                 writes the file
    python3 tools/people/street.py plan <tracks dry> <tracks rain>     when does each of those who walk begin, so that nobody meets? Changes street.json
    python3 tools/people/street.py cast <pairs dry> <pairs rain>       who has which body, so that nobody is seen twice? Changes street.json

The numbers for both come from check_people (tracks=, pairs=). After a change to this file: write, plan, write, cast, write, and in the end check_people.
"""
import json
import math
import random
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHOICES = Path(__file__).with_name("street.json")       # {"begins": {name: seconds}, "bodies": {name: [body, look]}}
KERB = 0.112
WHOLE = 150                                             # seconds: every round fits into that, and so does the 30 s of the one in the raincoat. So check_people sees every meeting there will ever be

# ---- What they wear -------------------------------------------------------------------------------------
# Each body as the library made it, and the same person once or twice more: another jacket, other trousers, other hair, so many times as bright in red, green and blue.
LOOKS = {
    "man_hood": [{}, dict(tint=(.42, .52, .80), trousers=(1.9, 1.7, 1.4)), dict(tint=(.95, .55, .42))],
    "man_curls": [{}, dict(tint=(2.2, 1.2, .8), trousers=(.7, .8, 1.1)), dict(tint=(1.5, 1.6, 2.6))],
    "man_jacket": [{}, dict(tint=(1.5, 1.2, .8), trousers=(.55, .5, .5)), dict(tint=(.6, .75, 1.3), trousers=(1.6, 1.3, .9))],
    "man_vest": [{}, dict(tint=(.50, .70, .60), trousers=(.6, .7, .9)), dict(tint=(.75, .45, .38))],
    "man_suit": [{}, dict(tint=(2.0, 1.5, 1.0), trousers=(1.9, 1.45, 1.0), hair=(1.6, 1.3, 1.1)), dict(tint=(1.5, 1.6, 1.5), trousers=(.5, .5, .5))],
    "man_beard": [{}, dict(tint=(.42, .48, .55), trousers=(.55, .5, .5)), dict(tint=(1.0, .85, .55), trousers=(1.3, 1.1, .8))],
    "man_denim": [{}, dict(tint=(.40, .38, .36), trousers=(.38, .38, .42)), dict(tint=(1.6, 1.15, .75), trousers=(.7, .7, .8))],
    "man_old": [{}, dict(tint=(.65, .75, 1.05), trousers=(2.4, 2.1, 1.7)), dict(tint=(1.25, 1.0, .7))],
    "man_anorak": [{}, dict(tint=(.95, .40, .30), trousers=(.6, .6, .6)), dict(tint=(.55, .90, .50), trousers=(1.4, 1.2, .9))],
    "man_jumper": [{}, dict(tint=(.38, .48, .62), trousers=(1.2, 1.1, 1.0)), dict(tint=(.62, .28, .24), trousers=(2.2, 1.9, 1.4))],
    "man_track": [{}, dict(tint=(.22, .8, 1.5)), dict(tint=(.30, .9, .6), trousers=(1.6, 1.6, 1.7))],
    "man_black": [{}, dict(tint=(2.2, 2.3, 2.6), trousers=(2.2, 2.3, 2.6)), dict(tint=(2.6, 1.9, 1.3), trousers=(1.2, 1.1, 1.0))],
    "man_bald": [{}, dict(tint=(1.5, 1.1, .75), trousers=(1.7, 1.5, 1.2)), dict(tint=(.65, .9, 1.5))],
    "man_cap": [{}, dict(tint=(.85, .50, .38), trousers=(.6, .55, .5)), dict(tint=(.50, .62, .42), trousers=(1.3, 1.1, .8))],
    "man_works": [{}, dict(tint=(2.2, 1.1, .30), trousers=(2.0, 1.1, .35)), dict(tint=(1.1, .9, .5), trousers=(1.1, .9, .5))],
    "woman_leather": [{}, dict(tint=(.35, .45, .60), trousers=(.55, .6, .75), hair=(.38, .30, .24)), dict(tint=(1.6, 1.5, 1.3), hair=(.62, .42, .30))],
    "woman_coat": [{}, dict(tint=(1.5, .75, .60), trousers=(1.5, 1.5, 1.7), hair=(.45, .4, .4)), dict(tint=(.60, .85, .90), hair=(1.7, 1.4, .9))],
    "woman_knit": [{}, dict(tint=(.60, .70, 1.05), trousers=(1.5, 1.2, .9), hair=(.40, .36, .34)), dict(tint=(.95, .50, .42), hair=(1.6, 1.4, 1.0))],
    "woman_boots": [{}, dict(tint=(.65, 1.5, 1.5), trousers=(.55, .5, .55), hair=(1.7, 1.2, .8)), dict(tint=(2.6, 2.2, 1.7), hair=(.45, .4, .4))],
    "woman_glasses": [{}, dict(tint=(.35, 1.1, 1.5), trousers=(1.5, 1.5, 1.7), hair=(.75, .75, .8)), dict(tint=(1.15, 1.35, .85), hair=(.45, .33, .25))],
    "woman_skirt": [{}, dict(tint=(.45, .62, .95), hair=(2.0, 1.5, 1.1)), dict(tint=(1.25, .75, .65))],
    "woman_cook": [{}, dict(tint=(.45, .55, .75))],
    "woman_pink": [{}, dict(tint=(.45, .85, 1.0), trousers=(.40, .40, .45), hair=(2.0, 1.4, .9)), dict(tint=(.85, .95, .55), trousers=(1.5, 1.35, 1.1))],
    "woman_jumper": [{}, dict(tint=(.62, .28, .26), hair=(1.8, 1.4, 1.0)), dict(tint=(.45, .62, .52))],
    "woman_shorts": [{}, dict(tint=(2.6, 1.2, 1.2), hair=(.5, .45, .45)), dict(tint=(1.6, 2.0, 3.0))],
    "woman_blouse": [{}, dict(tint=(1.6, 1.2, .55), hair=(.45, .5, .6)), dict(tint=(1.7, .75, .55), hair=(1.4, 1.5, 1.6))],
    "woman_black": [{}, dict(tint=(3.2, 1.0, 1.1), trousers=(1.2, 1.1, 1.1)), dict(tint=(1.7, 2.2, 3.0), trousers=(1.7, 2.2, 3.0))],
    "woman_scarf": [{}, dict(tint=(.50, .55, .95), trousers=(.5, .55, .95)), dict(tint=(1.2, .55, .55), trousers=(.6, .5, .5))],
    "girl": [{}, dict(tint=(.55, .80, .75), trousers=(.5, .55, .7), hair=(.45, .35, .28))],
    "boy": [{}, dict(tint=(2.4, .8, .35), trousers=(1.2, 1.0, .75), hair=(1.8, 1.4, 1.0))],
}
NOTICED = 2                                             # seconds: for so long both have to be within 12 metres, where one knows a face again in other clothes and with other hair
SAME_FACE = {"man_cap": "man_anorak", "man_black": "man_jumper"}      # one face below two caps, and with two kinds of hair
BIG_HAIR = ["man_curls", "man_anorak", "man_cap", "man_works"]        # an umbrella does not fit over it, nor over the peak of a cap
BARE_LEGS = ["woman_jumper", "woman_skirt", "woman_shorts", "woman_blouse"]      # a dye for the skirt would colour their skin
assert not any("trousers" in look for b in BARE_LEGS for look in LOOKS[b])
MEN = [b for b in LOOKS if b.startswith("man_")]
WOMEN = [b for b in LOOKS if b.startswith("woman_") and b != "woman_cook"]


# ---- How long it takes ----------------------------------------------------------------------------------
# Seconds of each recording, for men (and the boy) and for women (and the girl).
RECORDED = {
    "cell_phone_talk_02": (28.47, 34.4),
    "cell_phone_textmessage": (34.47, 20.53),
    "gestic_laugh_low": (11.23, 12),
    "gestic_listen_accept_01": (3.7, 2.03),
    "gestic_listen_neutral_01": (32.53, 21.43),
    "gestic_listen_neutral_02": (24.53, 23.4),
    "gestic_listen_relaxed_01": (35.83, 29),
    "gestic_talk_excited_01": (26.53, 29.03),
    "gestic_talk_neutral_01": (35.57, 27.33),
    "gestic_talk_neutral_02": (44.4, 27.67),
    "gestic_talk_neutral_03": (64.77, 34.73),
    "gestic_talk_relaxed_01": (32.33, 27.5),
    "gestic_thoughtful_01": (13.5, 9.43),
    "idle_look_around_01": (4.63, 4.47),
    "idle_look_around_02": (4.5, 3.67),
    "idle_look_around_03": (11.87, 4.13),
    "idle_neutral_02": (15.5, 11.23),
    "idle_neutral_05": (34.53, 32.73),
    "idle_neutral_09": (21.67, 7.97),
    "idle_touch_face_01": (5.97, 5.57),
    "idle_touch_hair_01": (5, 4.83),
    "idle_waiting_02": (34.13, 51.8),
    "newspaper_hand_idle": (31.4, 34.57),
    "sit_chair_idle_neutral_01": (36.1, 33.23),
    "sit_chair_idle_relaxed_01": (36.4, 37.43),
    "sit_table_idle_neutral_01": (45.7, 26.23),
    "sit_table_idle_relaxed_01": (44.33, 27.67),
    "take_picture": (8.5, 8.43),
    "work_mid": (11.63, 22.53),
    "work_table": (11.3, 28.3),
}


def takes_for(does, body):
    """The part of WHOLE that is closest to how long that takes by itself: everything is played a little faster or slower for it."""
    by_itself = sum(RECORDED[d][body.startswith("woman") or body == "girl"] for d in does.split())
    best = min((WHOLE / k for k in range(1, 40)), key=lambda t: abs(math.log(t / by_itself)))
    assert 0.77 < by_itself / best < 1.3, f"{does}: {by_itself:.1f} s fit into nothing"
    return best


# ---- Who does what --------------------------------------------------------------------------------------

class One:
    """name: as in the file. who: "m", "f", "any" (whoever is free) or a body. lines: what they do. takes: seconds for a round of those who walk."""
    def __init__(self, name, who, lines, takes, walks=False, begins=None, comes=None, umbrella=None, bag=None, drenched=False, tall=None, gait=None, talks=None, feet=None, spaced=None, does=None):
        self.__dict__.update({k: v for k, v in locals().items() if k != "self"})


ALL = []


# What they do: words, or two of them, for men and for women.
def stands(name, who, x, z, yaw, does, y=0.0, **more):
    ALL.append(One(name, who, [f"from {x:g} {y:g} {z:g} {yaw:g}"], None, does=does, **more))


def towards(x, z, to_x, to_z):
    """The yaw of somebody at x, z who looks there."""
    return round(math.degrees(math.atan2(-(to_x - x), -(to_z - z))), 1)


def stool(name, who, x, z, to_x, to_z, does, ground=0.0, **more):
    """On one of the high stools, 0.655 m; the recordings were made on a chair of 0.45. The ring for the feet is 0.23 m up and 0.165 from the middle."""
    ALL.append(One(name, who, [f"from {x:g} {ground + 0.2:g} {z:g} {towards(x, z, to_x, to_z):g}"], None, does=does, feet=(0.10, 0.03), **more))


def walks(name, who, points, takes, dx=0.0, dz=0.0, **more):
    def text(p):
        return f"{p[0] + dx:.2f} {p[2] if len(p) > 2 else 0:g} {p[1] + dz:.2f}"
    ALL.append(One(name, who, ["round " + "  ".join(text(p) for p in points)], takes, walks=True, **more))


# ---- Ways. x, z, and the height of the ground if it is not 0.
# `street` keeps three pieces of kerb free for vehicles, 4 metres each: x 40.8, z -70 to -66 and -112 to -108; x 35.2, z -88 to -84.
# Down the long street, and out of the gate around the old tree, and back.
STREET = [(40.2, -35.5), (40.2, -100.0), (39.4, -103.0), (36.4, -103.0), (35.6, -100.0), (35.6, -34.5), (35.0, -31.5), (33.9, -28.0), (33.4, -24.0), (34.6, -22.9), (37.2, -23.1), (38.7, -25.0), (38.9, -28.0), (39.9, -31.5)]
# The same street, in the middle of it, for those who stroll.
MIDDLE = [(38.9, -34.0), (38.9, -97.0), (38.4, -98.3), (37.4, -98.3), (36.9, -97.0), (36.9, -34.0), (37.4, -32.7), (38.4, -32.7)]
# From the west end of the street before the lane over the square into the street behind it, and back. The cart stands in the way: one way before it, the other behind it on the far pavement.
CROSSING = [(-36, -18.2), (-5.4, -18.2), (-3.0, -16.95), (2, -16.95), (5, -17.9), (14, -18.0), (24, -17.7), (32, -16.7), (40, -16.7), (47, -18.4), (52, -20.0), (57, -20.0),
            (58.2, -20.5), (58.2, -21.3), (57, -21.8), (52, -21.8), (45, -22.4), (40, -22.9), (33.0, -21.9), (28.5, -21.2), (23.5, -20.0), (15, -19.9), (8.5, -19.6), (4.6, -20.34), (3.95, -20.99, KERB), (3.2, -21.18, KERB), (-3.2, -21.18, KERB), (-3.95, -20.99, KERB), (-4.6, -20.34),
            (-8.5, -19.5), (-36, -19.5), (-36.9, -19.2), (-36.9, -18.5)]
BEHIND = [(38.6, -94.2), (-44, -94.2), (-44.9, -94.8), (-44.9, -95.4), (-44, -96.0), (38.6, -96.0), (39.5, -95.4), (39.5, -94.8)]


# On a bench. Whoever sits at ease in sit_chair_idle_relaxed_01 shuffles with the feet.
BENCH = "sit_chair_idle_neutral_01"


def everybody():
    ALL.clear()
    # ---- The long street: alone, down one side and up the other.
    alone = dict(takes=150, drenched=True, spaced="street")
    walks("office", "any", STREET, gait="walk_neutral_02", umbrella="umbrella_black", bag="bag_black", **alone)
    walks("pink", "any", STREET, umbrella="umbrella_grey", **alone)
    walks("cap", "any", STREET, gait="walk_neutral_02", **alone)
    walks("coat", "any", STREET, umbrella="umbrella_mustard", tall=0.98, **alone)
    walks("anorak", "any", STREET, gait="walk_neutral_01", **alone)
    walks("lawyer", "any", STREET, umbrella="umbrella_teal", bag="bag_black", **alone)
    walks("denim", "any", STREET, tall=1.03, gait="walk_neutral_01", **alone)
    walks("boots", "any", STREET, gait="walk_neutral_01", umbrella="umbrella_red", **alone)
    walks("shopper", "any", STREET, gait="walk_neutral_02", bag="bag_canvas", tall=1.02, **alone)
    walks("hood", "any", STREET, gait="walk_neutral_02", **alone)
    walks("late", "any", STREET, gait="walk_neutral_01", bag="bag_blue", **alone)
    # Two and two in the middle of it. Whoever is beside whom goes the same round, a little to the side.
    side = 0.66
    for a, b, who_a, who_b, says, hears, umbrella in (("mother", "daughter", "f", "girl", "gestic_talk_neutral_02", "gestic_listen_neutral_01", "umbrella_mustard"), ("he", "she", "m", "f", "gestic_listen_neutral_02", "gestic_talk_relaxed_01", None),
                                                      ("boss", "clerk", "m", "m", "gestic_listen_relaxed_01", "gestic_talk_neutral_03", "umbrella_navy"), ("aunt", "niece", "f", "f", "gestic_listen_relaxed_01", "gestic_talk_neutral_01", None)):
        two = dict(takes=150, drenched=True)
        gait = "walk_stroll_01"
        walks(a, who_a, MIDDLE, gait=gait, talks=(says, (-side, 0)), umbrella=umbrella, dx=side / 2, spaced="middle", **two)
        walks(b, who_b, MIDDLE, gait="walk_neutral" if who_b == "girl" else gait, talks=(hears, (side, 0)), dx=-side / 2, begins=a, **two)
    # Before the shops, and on the pavement.
    p = dict(y=KERB)
    stands("fruit", "any", 34.38, -58.0, 140, "idle_look_around_01 gestic_thoughtful_01 idle_neutral_02 idle_touch_hair_01 idle_look_around_02", **p)
    stands("grocer", "man_vest", 34.28, -55.2, 5, "gestic_listen_neutral_01 idle_neutral_02", **p)
    stands("tells", "m", 41.75, -56.9, 170, "gestic_talk_neutral_01 gestic_talk_excited_01", **p)
    stands("listens", "f", 41.80, -55.7, -5, "gestic_listen_neutral_01 gestic_listen_accept_01 gestic_listen_neutral_02", **p)
    stands("laughs", "m", 41.12, -56.35, -92, "gestic_laugh_low gestic_listen_relaxed_01", **p)
    stands("texts", "any", 34.75, -76.0, 150, "cell_phone_textmessage idle_look_around_03", **p)
    stands("books", "any", 34.32, -72.0, 158, "idle_neutral_09 gestic_thoughtful_01 idle_look_around_01", tall=0.97, **p)
    stands("laundry", "any", 32.0, -48.4, -130, "idle_waiting_02 idle_neutral_02", **p)
    stands("calls", "any", 41.3, -69.3, 75, "cell_phone_talk_02", tall=0.98, **p)
    stands("old", "man_old", 34.55, -82.6, 185, "gestic_talk_neutral_02 gestic_listen_relaxed_01", **p)
    stands("scarf", "f", 34.62, -81.45, 5, "gestic_listen_neutral_02 gestic_talk_neutral_03", **p)
    stands("reads", "any", 41.6, -46.0, 80, "newspaper_hand_idle", **p)
    stands("delivers", "man_works", 34.45, -50.9, 85, "work_mid idle_neutral_02", **p)
    stands("smokes", "any", 41.5, -79.6, 100, "idle_look_around_03 idle_neutral_05", **p)
    stool("sits64", "any", 33.70, -64.35, 38, -64.6, "sit_chair_idle_neutral_01", ground=KERB)
    # ---- The square.
    stands("cook", "woman_cook", 42.28, -29.62, 150, "work_table idle_look_around_02 work_mid")
    stands("eats", "any", 41.94, -27.45, -8, "gestic_listen_neutral_02 idle_neutral_02")
    stands("waits", "any", 40.75, -28.25, -52, "gestic_listen_neutral_02 idle_look_around_03")
    stands("bench", "woman_skirt", 35.875, -25.52, -160, BENCH, umbrella="umbrella_navy")
    dry = dict(comes="dry")
    stands("bench1b", "any", 35.22, -25.28, -160, BENCH, **dry)
    stands("bench2a", "any", 39.93, -14.12, 20, BENCH, **dry)
    stands("bench2b", "any", 39.27, -13.88, 20, BENCH, **dry)
    stands("bench3", "any", 31.97, -18.35, -85, BENCH, **dry)
    stands("photo", "any", 46.8, -24.6, 40, "take_picture", **dry)
    first, second = ((31.7, -30.0), (44.9, -27.2)), ((46.4, -14.1), (30.0, -13.0))
    stool("stool0", "any", 31.68, -28.54, *first[0], "sit_table_idle_relaxed_01")
    stool("stool1", "any", 43.86, -26.31, *first[1], "sit_table_idle_neutral_01")
    stool("stool2", "any", 44.06, -25.73, *first[1], "sit_table_idle_relaxed_01")
    stool("stool3", "any", 44.9, -14.65, *second[0], "sit_table_idle_neutral_01")
    stands("tree1", "any", 39.65, -20.55, -45, "gestic_talk_relaxed_01 idle_neutral_02")
    stands("tree2", "any", 40.30, -21.20, 135, "gestic_listen_neutral_02 gestic_listen_accept_01 gestic_listen_neutral_01")
    stands("trio1", "any", 45.0, -19.9, -60, "gestic_talk_neutral_03 gestic_laugh_low", **dry)
    stands("trio2", "any", 46.0, -20.3, 75, "gestic_listen_relaxed_01 gestic_talk_neutral_02", **dry)
    stands("trio3", "any", 45.65, -19.15, 170, "gestic_listen_neutral_01 gestic_laugh_low", **dry)
    stands("mama", "f", 31.2, -23.6, -150, "gestic_talk_neutral_01 idle_look_around_01", **dry)
    stands("son", "boy", 31.55, -24.35, 20, "gestic_listen_neutral_01 idle_look_around_01 idle_neutral_02", **dry)
    # ---- In the lane, and across it.
    stool("bar1", "any", -1.74, -3.30, -4, -3.30, "sit_table_idle_relaxed_01", ground=KERB)
    stool("bar2", "any", -1.76, -4.13, -4, -4.13, "sit_table_idle_neutral_01", ground=KERB)
    stool("noodles", "any", -0.46, -17.78, -0.70, -19.0, "sit_table_idle_neutral_01")
    stands("ramen", "any", -0.75, -19.95, 187, "work_table idle_look_around_02 work_mid")
    across = dict(takes=150, drenched=True, spaced="crossing")
    walks("lane1", "any", CROSSING, gait="walk_neutral_01", **across)
    walks("lane2", "any", CROSSING, bag="bag_paper", umbrella="umbrella_red", **across)
    walks("lane3", "any", CROSSING, gait="walk_neutral_02", umbrella="umbrella_grey", **across)
    walks("lane4", "any", CROSSING, gait="walk_neutral_01", **across)
    walks("lane5", "any", CROSSING, gait="walk_neutral_02", **across)
    walks("lane6", "any", CROSSING, gait="walk_neutral_01", umbrella="umbrella_teal", **across)
    walks("lane7", "any", CROSSING, gait="walk_neutral_02", bag="bag_canvas", **across)
    back = dict(takes=150, drenched=True, spaced="behind")
    walks("back1", "any", BEHIND, gait="walk_neutral_02", **back)
    walks("back2", "any", BEHIND, umbrella="umbrella_mustard", **back)
    walks("back3", "any", BEHIND, gait="walk_neutral_01", umbrella="umbrella_black", **back)
    # Two errands: from the bookshop in the east to a wall in the west and back; between a stall and a machine that sells drinks.
    ALL.append(One("errand", "any", ["from 65.2 0 -19.4 180", "stands idle_look_around_01 idle_neutral_02", "walks 60 0 -20.2  52 0 -20.4  50.4 0 -18.3  44 0 -17.8  36 0 -17.3  28 0 -17.05  23 0 -18.6  17 0 -19.6  14.6 0 -20.45  14.4 0.112 -20.85  14.2 0.112 -21.05",
                                   "stands idle_look_around_03 idle_neutral_09", "walks 15.6 0.112 -21.0  17.2 0.112 -20.80  17.6 0 -20.50  20 0 -19.0  28 0 -17.6  36 0 -17.7  44 0 -18.5  50.4 0 -19.0  52 0 -20.9  62 0 -20.7  65.2 0 -19.4"], 150, walks=True, umbrella="umbrella_teal", spaced="errand"))
    ALL.append(One("drinks", "any", ["from 44.4 0 -15.7 -126", "stands idle_look_around_01", "walks 42.6 0 -16.6  36 0 -15.6  30.0 0 -15.6  27.6 0 -15.0  25.75 0 -14.85", "stands gestic_thoughtful_01 idle_neutral_02",
                                   "walks 28.4 0 -15.2  30.4 0 -15.5  36 0 -15.5  42.6 0 -16.8  44.4 0 -15.7"], 75, walks=True, umbrella="umbrella_grey", spaced="drinks"))
    return ALL


CAT_BEGINS = 12                                         # as below
CATS = """# ---- And two who have time.
person cat cat
  takes 75
  begins 12
  from 41.55 0.112 -59.0 50
  stands sit_wash sit_look
  walks 40.80 0.112 -59.635  40.70 0 -59.72  37.6 0 -62.6  36.4 0 -65.1  35.25 0 -65.40  35.05 0.112 -65.43  34.25 0.112 -65.5
  stands sit_look
  walks 35.05 0.112 -65.5  35.25 0 -65.5  36.6 0 -65.3  39.6 0 -61.4  40.65 0 -61.3  40.88 0.112 -61.28  41.6 0.112 -61.2  41.55 0.112 -59.0
person bookcat cat
  tint 1.5 0.85 0.45
  from 33.75 0.112 -70.4 -100
  takes 25
  stands sit_look sit_wash sit_still
"""
HEAD = """# Who is in the streets, and what they do (src/base/people.h). Metres, seconds, degrees; yaw 0 looks along -z, 90 along -x.
# Written by tools/people/street.py: change that, not this. Switched on with --set people=1.
cast downloaded/people/people.gltf        # scripts/fetch-people.cmake; without it only the cats are there
cast models/cat/cat.gltf
# Where there is room beside their ways: written by check_people ground=, and anew whenever the town or a way changes.
ground free_ground.png -47 -105 0.2

"""


def body_of(one, choices, number):
    """(body, look): as chosen, or anybody."""
    if one.name in choices["bodies"]:
        return choices["bodies"][one.name]
    if one.who in LOOKS:
        return [one.who, 0]
    some = {"m": MEN, "f": WOMEN, "any": MEN + WOMEN}[one.who]
    return [some[number % len(some)], (number // len(some)) % 3]


def begins_of(one, choices, number, takes):
    if not one.walks:       # whoever does the same as somebody else does it at another time
        return round(takes * ((0.6180339887 * number) % 1), 1)
    return choices["begins"].get(one.begins if isinstance(one.begins, str) else one.name, one.begins if isinstance(one.begins, (int, float)) else 0)


def text(choices):
    out = [HEAD]
    for number, one in enumerate(everybody()):
        body, look = body_of(one, choices, number)
        woman = not body.startswith("man") and body != "boy"
        out.append(f"person {one.name} {body}\n")
        if one.comes:
            out.append(f"  comes {one.comes}\n")
        for word, by in LOOKS[body][look].items():
            out.append(f"  {word} " + " ".join(f"{x:g}" for x in by) + "\n")
        if one.drenched and not one.umbrella:
            out.append("  drenched\n")
        if one.tall:
            out.append(f"  tall {one.tall:g}\n")
        if one.umbrella:
            out.append(f"  carries {one.umbrella} hand_left umbrella_idle_0{1 if woman else 2} rain\n")
        if one.bag:
            out.append(f"  carries {one.bag} hand_left carries_left{' dry' if one.umbrella else ''}\n")
        if one.talks:
            out.append(f"  talks {one.talks[0]} {one.talks[1][0]:g} {one.talks[1][1]:g}\n")
        if one.feet:
            out.append(f"  feet {one.feet[0]:g} {one.feet[1]:g}\n")
        if one.gait:
            out.append(f"  gait {one.gait}\n")
        does = one.does if one.does is None or isinstance(one.does, str) else one.does[woman]
        takes = one.takes or takes_for(does, body)
        out.append(f"  takes {takes:.9g}\n")
        if begins := begins_of(one, choices, number, takes):
            out.append(f"  begins {begins:g}\n")
        out += [f"  {line}\n" for line in one.lines] + ([f"  stands {does}\n"] if does else [])
    return "".join(out) + "\n" + CATS


# ---- When does each begin? ------------------------------------------------------------------------------

def read_tracks(file):
    people = {}
    for line in Path(file).read_text().splitlines():
        name, length, umbrella, *numbers = line.split()
        n = [float(x) for x in numbers]
        people[name] = (float(length), umbrella == "1", list(zip(n[::2], n[1::2])))
    return people


def plan(files, choices):
    """Whoever walks begins at a moment at which they meet nobody: tried one after the other, those with the longest rounds first, and again until nobody has to move."""
    import numpy as np
    step, moments = 0.5, int(WHOLE / 0.5)
    everyone = {one.name: one for one in everybody()}
    weathers = [read_tracks(f) for f in files]

    def places(track, begins):
        length, _, at = track
        t = (np.arange(moments) * step + begins) % length      # whoever stands has one place, whenever they began
        i = np.minimum((t / step).astype(int), len(at) - 1)
        j = (i + 1) % len(at)
        f = ((t - i * step) / step).clip(0, 1)[:, None]
        a = np.array(at)
        return a[i] * (1 - f) + a[j] * f
    # A pair is planned as one: the second follows the first.
    leads = [n for n, one in everyone.items() if one.walks and not isinstance(one.begins, str)]
    follows = {n: [m for m, one in everyone.items() if one.begins == n] for n in leads}
    begins = {n: choices["begins"].get(n, 0) for n in leads}
    rng = random.Random(7)

    def cost(lead, at):
        """Metres that are missing, over all moments; and how unevenly those who share a way are spread over it."""
        missing, mine = 0.0, [lead, *follows[lead]]
        for tracks in weathers:
            own = {n: places(tracks[n], at) for n in mine if n in tracks}
            for other, track in tracks.items():
                if other in mine:
                    continue
                other_lead = everyone[other].begins if other in everyone and isinstance(everyone[other].begins, str) else other
                there = positions.setdefault((id(tracks), other, begins.get(other_lead, CAT_BEGINS if other == "cat" else 0)), None)
                if there is None:
                    there = positions[(id(tracks), other, begins.get(other_lead, CAT_BEGINS if other == "cat" else 0))] = places(track, begins.get(other_lead, CAT_BEGINS if other == "cat" else 0))
                for n, place in own.items():
                    apart = np.hypot(*(place - there).T)
                    wanted = 1.12 if track[1] and tracks[n][1] else 0.72
                    missing += np.clip(wanted - apart, 0, None).sum()
        uneven = 0.0
        same = [begins[n] for n in leads if n != lead and everyone[n].spaced == everyone[lead].spaced]
        takes = everyone[lead].takes
        for s in same:
            gap = abs((at - s + takes / 2) % takes - takes / 2)
            uneven += max(0.0, 0.75 * takes / (len(same) + 1) - gap) ** 2
        return missing * 100 + uneven * 0.02
    positions = {}
    for turn in range(6):
        changed = 0
        for lead in sorted(leads, key=lambda n: (-everyone[n].takes, n)):
            tries = sorted(rng.sample(range(int(everyone[lead].takes * 2)), min(60, int(everyone[lead].takes * 2))))
            now = cost(lead, begins[lead])
            if now < 1 and lead in choices["begins"]:       # good as it is: whoever moves is seen together with others
                continue
            best = min([(now - 0.5, begins[lead])] + [(cost(lead, t / 2), t / 2) for t in tries])
            changed += best[1] != begins[lead]
            begins[lead] = best[1]
        total = sum(cost(n, begins[n]) for n in leads)
        print(f"turn {turn}: {changed} moved, {total:.1f} left", flush=True)
        if turn and not changed:
            break
    for n in leads:
        if (c := cost(n, begins[n])) > 30:
            print(f"  {n}: {c:.0f}")
    choices["begins"] = {n: begins[n] for n in leads}


# ---- Who has which body? --------------------------------------------------------------------------------

def face(body):
    return SAME_FACE.get(body, body)


def cast(files, choices):
    """The same face never where it can be seen twice: colouring a graph. In each step whoever is in conflict gets the face that leaves the fewest conflicts, and may not go back for
    a while (tabu search). Then a body with that face, and clothes: other ones than those of everybody who can be seen from further away."""
    import numpy as np
    people = everybody()
    number = {one.name: i for i, one in enumerate(people)}
    count, faces = len(people), sorted({face(b) for b in LOOKS})
    near, further = np.zeros((count, count), int), np.zeros((count, count), bool)
    for file in files:
        for line in Path(file).read_text().splitlines():
            a, b, _, _, close = line.split()
            if a in number and b in number:
                i, j = number[a], number[b]
                further[i, j] = further[j, i] = True
                if float(close) >= NOTICED:
                    near[i, j] = near[j, i] = 1
    bodies = [[one.who] if one.who in LOOKS else [b for b in {"m": MEN, "f": WOMEN, "any": MEN + WOMEN}[one.who] if not (one.umbrella and b in BIG_HAIR)] for one in people]
    may = np.array([[any(face(b) == f for b in some) for f in faces] for some in bodies])
    rng = np.random.default_rng(11)
    best, fewest = None, 1e9
    for attempt in range(20):
        has = np.array([rng.choice(np.flatnonzero(row)) for row in may])
        if attempt == 0:           # as few changes as possible: another gait means other ways
            for name, (body, _) in choices["bodies"].items():
                if name in number and may[number[name], faces.index(face(body))]:
                    has[number[name]] = faces.index(face(body))
        table = np.stack([near[:, has == f].sum(1) for f in range(len(faces))], 1)     # conflicts of each with each face
        tabu = np.zeros(table.shape, int)
        for turn in range(40000):
            now = table[np.arange(count), has]
            total = now.sum() // 2
            if total < fewest:
                best, fewest = has.copy(), total
            if total == 0:
                break
            gain = np.where(may & (now[:, None] > 0) & ((tabu <= turn) | (total + table - now[:, None] < fewest)), table - now[:, None], 1000)
            gain[np.arange(count), has] = 1000
            moves = np.argwhere(gain == gain.min())
            i, f = moves[rng.integers(len(moves))]
            tabu[i, has[i]] = turn + rng.integers(10) + int(0.6 * (now > 0).sum())
            table[:, has[i]] -= near[:, i]
            table[:, f] += near[:, i]
            has[i] = f
        if fewest == 0:
            break
    # Clothes: whoever is hardest to dress first.
    dressed = {}
    for i in sorted(range(count), key=lambda i: -further[i].sum()):
        some = [(b, look) for b in bodies[i] if face(b) == faces[best[i]] for look in range(len(LOOKS[b]))]
        dressed[i] = min(some, key=lambda c: (c[0] != choices["bodies"].get(people[i].name, [""])[0], sum(further[i, j] and d == c for j, d in dressed.items()), sum(d == c for d in dressed.values()), sum(d[0] == c[0] for d in dressed.values()), c[1]))
    alike = [(people[i].name, people[j].name) for i in dressed for j in dressed if i < j and further[i, j] and dressed[i] == dressed[j]]
    twins = [(people[i].name, people[j].name) for i in range(count) for j in range(i) if near[i, j] and best[i] == best[j]]
    print(f"{len(set(best))} faces for {count} people, found after {attempt + 1} attempts; one face twice in sight: {twins or 'never'}; the same clothes twice in sight: {alike or 'never'}")
    choices["bodies"] = {people[i].name: list(dressed[i]) for i in range(count)}


def main():
    choices = json.loads(CHOICES.read_text()) if CHOICES.exists() else {"begins": {}, "bodies": {}}
    if len(sys.argv) == 4 and sys.argv[1] in ("plan", "cast"):
        (plan if sys.argv[1] == "plan" else cast)(sys.argv[2:], choices)
        CHOICES.write_text(json.dumps(choices, indent=1, sort_keys=True) + "\n")
    elif len(sys.argv) > 1 and sys.argv[1] != "--check":
        sys.exit(__doc__)
    file = ROOT / "assets/models/town/people.txt"
    if "--check" in sys.argv:
        sys.exit(0 if file.read_text() == text(choices) else f"{file} is not what this program writes")
    file.write_text(text(choices))
    people = everybody()
    print(f"{len(people)} people, {sum(1 for one in people if one.comes != 'dry')} of them by rain, and two cats")


if __name__ == "__main__":
    main()
