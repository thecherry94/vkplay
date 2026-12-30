"""Where the marks and windows lie on their sheets. Read by paint_hull.py, which paints them, and by whatever puts them on a hull."""
SHEET = 2048
MARKS = {}


def _row(y, high, names):
    x = 0
    for name, wide in names:
        MARKS[name] = (x, y, wide, high)
        x += wide + 8
    assert x <= SHEET + 8, (y, x)


_row(0, 200, [("word:CARACARA", 1000), ("word:OSPREY", 700)])
_row(208, 200, [("word:GOSHAWK", 860), ("word:WATCH", 560), ("word:KESTREL", 600)])
_row(416, 180, [(f"word:{n:02}", 160) for n in range(1, 13)])
_row(604, 120, [("stripes", 1100), ("bar", 200), ("arrow", 200)])
_row(732, 90, [("notice:DANGER", 330), ("notice:VENT", 330), ("notice:RESCUE", 330), ("notice:NO STEP", 330), ("notice:HIGH VOLTAGE", 330), ("notice:FUEL", 330)])
_row(830, 260, [("skull", 260), ("wing", 700), ("word:AW-14", 520), ("word:KC-3", 440)])
_row(1098, 90, [("word:AIRLOCK 1", 420), ("word:AIRLOCK 2", 420), ("word:BRIDGE", 330), ("word:REACTOR", 380), ("word:ENGINES", 380)])
_row(1196, 200, [("word:PETREL", 700), ("word:TK-31", 520)])
_row(1404, 200, [("word:MERIDIAN", 960), ("word:AW-01", 520)])
WINDOWS_ACROSS, WINDOWS_DOWN = 8, 8


def mark(name, inset=1.0):
    """u0, v0, u1, v1 on the sheet, v from its top."""
    x, y, w, h = MARKS[name]
    return ((x + inset) / SHEET, (y + inset) / SHEET, (x + w - inset) / SHEET, (y + h - inset) / SHEET)


def window(number, inset=0.002):
    i, j = number % WINDOWS_ACROSS, number // WINDOWS_ACROSS % WINDOWS_DOWN
    return (i / WINDOWS_ACROSS + inset, j / WINDOWS_DOWN + inset, (i + 1) / WINDOWS_ACROSS - inset, (j + 1) / WINDOWS_DOWN - inset)
