"""Two ways to order station and workshop, drawn over real pictures of the game. python3 sketch.py <folder of pictures> <fonts> <out>"""
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

SRC, FONTS, OUT = sys.argv[1:4]
S = 2
W, H = 1600, 900
WHITE, PALE, SOFT, CYAN, AMBER, GOOD, WARN = (236, 246, 255), (207, 227, 240), (150, 186, 208), (111, 198, 245), (255, 181, 71), (111, 224, 168), (255, 120, 96)
_f = {}


def font(size, face="SemiBold"):
    return _f.setdefault((size, face), ImageFont.truetype(f"{FONTS}/Rajdhani-{face}.ttf", int(size * S)))


class Sheet:
    def __init__(self, picture, dim=0.0, box=None):
        im = Image.open(f"{SRC}/{picture}").convert("RGB")
        if box:
            im = im.crop(box)
        self.im = im.resize((W * S, H * S), Image.LANCZOS)
        if dim:
            self.im = Image.blend(self.im, Image.new("RGB", self.im.size, (4, 10, 18)), dim)

    def over(self, draw):
        layer = Image.new("RGBA", self.im.size, (0, 0, 0, 0))
        draw(ImageDraw.Draw(layer))
        self.im.paste(layer, (0, 0), layer)

    def shape(self, x, y, w, h, cut):
        return [(a * S, b * S) for a, b in ((x, y), (x + w - cut, y), (x + w, y + cut), (x + w, y + h), (x + cut, y + h), (x, y + h - cut))]

    def panel(self, x, y, w, h, on=False, fill=None, cut=20, strong=232):
        p = self.shape(x, y, w, h, cut)
        self.over(lambda d: (d.polygon(p, fill=fill or ((58, 40, 14, strong) if on else (8, 21, 34, strong))), d.line(p + [p[0]], fill=(*(AMBER if on else CYAN), 255 if on else 110), width=(4 if on else 2) * S // 2, joint="curve")))

    def shade(self, y0, y1, up):
        """Darker towards an edge of the picture, so that letters can be read there."""
        layer = Image.new("L", (1, 256))
        layer.putdata([int(215 * ((255 - i if up else i) / 255) ** 1.3) for i in range(256)])
        layer = layer.resize((W * S, (y1 - y0) * S))
        self.im.paste(Image.new("RGB", layer.size, (3, 9, 16)), (0, y0 * S), layer)

    def text(self, x, y, words, size=28, c=PALE, face="SemiBold", anchor="lm"):
        self.over(lambda d: (d.text((x * S + 2, y * S + 2), words, font=font(size, face), fill=(0, 0, 0, 150), anchor=anchor), d.text((x * S, y * S), words, font=font(size, face), fill=(*c, 255), anchor=anchor)))
        return font(size, face).getlength(words) / S

    def lines(self, x, y, words, size, wide, c=PALE, step=1.24, face="Medium"):
        line = ""
        for word in words.split():
            if font(size, face).getlength(line + " " + word) / S > wide:
                self.text(x, y, line.strip(), size, c, face)
                line, y = "", y + size * step
            line += " " + word
        self.text(x, y, line.strip(), size, c, face)
        return y + size * step

    def button(self, x, y, w, words, h=64, on=True):
        p = self.shape(x, y, w, h, 14)
        self.over(lambda d: (d.polygon(p, fill=(*AMBER, 255) if on else (20, 44, 64, 240)), d.line(p + [p[0]], fill=(*(AMBER if on else CYAN), 255), width=S)))
        self.over(lambda d: d.text(((x + w / 2) * S, (y + h / 2) * S), words, font=font(31, "Bold"), fill=(27, 18, 4, 255) if on else (*PALE, 255), anchor="mm"))

    def key(self, x, y, name, words):
        w = font(24, "Bold").getlength(name) / S + 22
        self.over(lambda d: (d.rounded_rectangle((x * S, (y - 18) * S, (x + w) * S, (y + 18) * S), 6 * S, fill=(8, 21, 34, 235), outline=(*SOFT, 255), width=S), d.text(((x + w / 2) * S, y * S), name, font=font(24, "Bold"), fill=(*WHITE, 255), anchor="mm")))
        return x + w + 12 + self.text(x + w + 12, y, words, 26, PALE, "Medium") + 34

    def line(self, pts, c=AMBER, wide=2):
        self.over(lambda d: (d.line([(x * S, y * S) for x, y in pts], fill=(*c, 255), width=wide * S), d.ellipse([(pts[-1][0] - 6) * S, (pts[-1][1] - 6) * S, (pts[-1][0] + 6) * S, (pts[-1][1] + 6) * S], fill=(*c, 255))))

    def pips(self, x, y, has, of, c=AMBER, wide=26):
        self.over(lambda d: [d.rectangle([(x + i * (wide + 7)) * S, (y - 7) * S, (x + i * (wide + 7) + wide) * S, (y + 7) * S], fill=(*c, 255) if i < has else (70, 100, 124, 150)) for i in range(of)])

    def head(self, title, back=None, money="4,542 credits"):
        self.shade(0, 150, True)
        x = 60
        if back:
            x = self.key(60, 58, "Esc", back) + 6
        self.text(x, 58, title, 50, WHITE, "Bold")
        self.text(1540, 58, money, 34, AMBER, "Bold", "rm")

    def foot(self, *keys):
        self.shade(800, 900, False)
        x = 60
        for k, w in keys:
            x = self.key(x, 862, k, w)

    def save(self, name):
        self.im.resize((W, H), Image.LANCZOS).save(f"{OUT}/{name}.png")


HALL, LASER, GUN, KIN, PETREL = "l_st9.png", "l_ws1.png", "l_ws2.png", "10-kin.png", "10-petrel.png"
FOES = (("Two Skuas", 1, "Beginners in old ships."), ("Three Skuas", 2, "What waits on the way to the mine."), ("Lancer", 2, "One fast pass, one hard hit. Step aside."), ("Six Gnats", 2, "Tiny and quick, never alone."), ("Bulwark", 4, "Thick armour in front. Get behind it."), ("Their best", 5, "Four of them, and they can fly."))


def a():
    # A: rooms. Each screen asks one question, and answers are large cards.
    s = Sheet(HALL)
    s.head("KESTREL")
    s.shade(520, 900, False)
    s.text(60, 588, "Where to?", 40, WHITE, "Bold")
    for i, (name, says) in enumerate((("Jobs", "3 new offers"), ("Trade", "your hold is empty"), ("Bar", "2 people to talk to"), ("Hangar", "ships and training"), ("Take off", "tank is full"))):
        x = 60 + 299 * i
        s.panel(x, 630, 284, 150, i == 3)
        s.text(x + 26, 682, name, 44, WHITE, "Bold"), s.text(x + 26, 734, says, 26, PALE if i == 3 else SOFT, "Medium")
    s.foot(("A D", "choose"), ("Enter", "go there"))
    s.save("a1")

    s = Sheet(HALL, 0.45)
    s.head("HANGAR", "back to the station")
    for i, (name, says, pic, box) in enumerate((("Workshop", "Weapons and upgrades for the ship you fly.", LASER, (300, 60, 1300, 660)), ("Your ships", "Sparrow and Petrel. Change ships, or buy one.", PETREL, (300, 120, 1000, 540)), ("Training", "Practise against raiders. Free, nothing can be lost.", KIN, (300, 220, 940, 604)))):
        x = 60 + 500 * i
        s.panel(x, 170, 480, 560, i == 0)
        im = Image.open(f"{SRC}/{pic}").convert("RGB").crop(box).resize((448 * S, 280 * S), Image.LANCZOS)
        s.im.paste(im, ((x + 16) * S, 200 * S))
        s.text(x + 28, 530, name, 48, WHITE, "Bold"), s.lines(x + 28, 584, says, 30, 420)
    s.foot(("A D", "choose"), ("Enter", "go in"))
    s.save("a2")

    s = Sheet(LASER)
    s.head("WEAPONS", "back")
    s.text(560, 60, "Upgrades", 34, SOFT, "SemiBold"), s.key(706, 58, "Tab", "")
    for name, has, x, y, to, on in (("Laser", "Beam laser", 1010, 150, (900, 330), True), ("Gun", "Autocannon", 640, 420, (560, 560), False), ("Missiles", "Seekers", 1190, 560, (1130, 480), False)):
        s.line([(x + 20, y + (76 if y < to[1] else 0)), to], AMBER if on else CYAN)
        s.panel(x, y, 270, 78, on, cut=12), s.text(x + 20, y + 26, name, 24, AMBER if on else CYAN), s.text(x + 20, y + 54, has, 31, WHITE, "Bold")
    s.shade(560, 900, False)
    for i, (name, says, price, state) in enumerate((("Beam laser", "Steady light. Strong on shields.", "yours", 0), ("Pulse laser", "Reaches farther, stays cool, hits softer.", "2,560", 1), ("Lance", "Charge up, then one huge hit.", "6,960", 2))):
        x = 60 + 380 * i
        s.panel(x, 640, 364, 150, state == 1)
        s.text(x + 22, 676, name, 36, WHITE, "Bold"), s.text(x + 342, 676, price, 30, (GOOD, AMBER, WARN)[state], "Bold", "rm"), s.lines(x + 22, 718, says, 27, 320, PALE)
    s.panel(1212, 640, 328, 66, True, cut=10), s.text(1234, 673, "Aims for you", 30, WHITE, "Bold")
    s.panel(1212, 716, 328, 74, False, cut=10), s.text(1234, 739, "You aim", 30, WHITE, "Bold"), s.text(1234, 768, "hits 40 % harder", 24, SOFT, "Medium")
    s.button(1212, 818, 328, "Buy for 2,560", 58)
    x = 60
    for k, w in (("W S", "which weapon"), ("A D", "choose"), ("Q", "how it aims"), ("Enter", "buy")):
        x = s.key(x, 850, k, w)
    s.save("a3")

    s = Sheet(KIN, 0.35)
    s.head("TRAINING", "back")
    s.text(60, 140, "Who do you want to fight? It is free, and nothing can be lost.", 32, PALE, "Medium")
    for i, (name, hard, says) in enumerate(FOES):
        x, y = 60 + 500 * (i % 3), 200 + 250 * (i // 3)
        s.panel(x, y, 480, 226, i == 2)
        s.text(x + 28, y + 50, name, 42, WHITE, "Bold"), s.pips(x + 280, y + 50, hard, 5, AMBER if i == 2 else CYAN), s.lines(x + 28, y + 108, says, 30, 420)
    s.button(1240, 728, 300, "Fight")
    s.foot(("W A S D", "choose"), ("Enter", "fight"))
    s.save("a4")


def b():
    # B: one menu that never changes its place, everything one step away; what it is about stands beside it.
    def menu(s, on):
        s.panel(40, 110, 330, 700, cut=18)
        for i, (group, name) in enumerate((("STATION", "Jobs"), ("", "Trade"), ("", "Bar"), ("MY SHIP", "Weapons"), ("", "Upgrades"), ("", "Change ship"), ("PRACTICE", "Training"))):
            y = (176, 236, 296, 408, 468, 528, 640)[i]
            if group:
                s.text(68, y - 42, group, 22, CYAN, "Bold")
            if i == on:
                s.over(lambda d: (d.rectangle((44 * S, (y - 27) * S, 366 * S, (y + 27) * S), fill=(*AMBER, 60)), d.rectangle((44 * S, (y - 27) * S, 50 * S, (y + 27) * S), fill=(*AMBER, 255))))
            s.text(68, y, name, 38, WHITE if i == on else PALE, "Bold" if i == on else "SemiBold")
        s.button(64, 716, 282, "Take off", 62, False)

    s = Sheet(HALL)
    s.head("KESTREL"), menu(s, 0)
    s.panel(400, 110, 1160, 700, cut=24)
    s.text(440, 164, "Jobs", 50, WHITE, "Bold")
    for i, (name, says, pay) in enumerate((("5 t of parts to Rook", "9 km, safe", "610"), ("Take Joren Okoro to Plover", "16 km, safe, he is in a hurry", "813"), ("Shoot 3 raiders", "near Kestrel, medium danger", "870"), ("The raiders' corvette", "very dangerous", "9,000"))):
        y = 216 + 112 * i
        s.panel(436, y, 1088, 98, i == 0, cut=14)
        s.text(464, y + 34, name, 35, WHITE, "Bold"), s.text(464, y + 70, says, 27, SOFT, "Medium"), s.text(1496, y + 49, pay, 40, AMBER, "Bold", "rm")
    s.button(1224, 716, 300, "Take this job")
    s.foot(("W S", "choose"), ("Enter", "take it"), ("Tab", "next page"))
    s.save("b1")

    s = Sheet(LASER)
    s.head("KESTREL"), menu(s, 3)
    for i, (slot, has) in enumerate((("Laser", "Beam laser"), ("Gun", "Autocannon"), ("Missiles", "Seekers"))):
        x = 400 + 236 * i
        s.panel(x, 110, 224, 84, i == 0, cut=12), s.text(x + 18, 138, slot, 25, AMBER if i == 0 else CYAN), s.text(x + 18, 168, has, 30, WHITE, "Bold")
    s.panel(1130, 110, 430, 700, cut=22)
    for i, (name, note, c) in enumerate((("Beam laser", "yours", GOOD), ("Pulse laser", "2,560", AMBER), ("Lance", "6,960", WARN))):
        y = 150 + 62 * i
        if i == 1:
            s.over(lambda d: (d.rectangle((1134 * S, (y - 27) * S, 1556 * S, (y + 27) * S), fill=(*AMBER, 60)), d.rectangle((1134 * S, (y - 27) * S, 1140 * S, (y + 27) * S), fill=(*AMBER, 255))))
        s.text(1158, y, name, 35, WHITE, "Bold"), s.text(1532, y, note, 30, c, "Bold", "rm")
    y = s.lines(1158, 356, "Short pulses that reach farther. For long fights.", 29, 380)
    s.text(1158, 452, "Against your beam laser", 25, CYAN, "Bold")
    for i, (what, says, c, up) in enumerate((("Range", "much longer", GOOD, 1), ("Heat", "much cooler", GOOD, 1), ("Damage", "a little less", WARN, 0))):
        y = 496 + 48 * i
        s.over(lambda d: d.polygon([(1160 * S, (y + 8) * S), (1180 * S, (y + 8) * S), (1170 * S, (y - 9) * S)] if up else [(1160 * S, (y - 8) * S), (1180 * S, (y - 8) * S), (1170 * S, (y + 9) * S)], fill=(*c, 255)))
        s.text(1194, y, what, 30, PALE, "SemiBold"), s.text(1532, y, says, 30, c, "Bold", "rm")
    s.text(1158, 652, "Aims for you", 28, WHITE, "Bold"), s.key(1420, 652, "Q", "change")
    s.button(1158, 716, 374, "Buy for 2,560")
    s.foot(("A D", "which weapon"), ("W S", "choose"), ("Enter", "buy"), ("Tab", "next page"))
    s.save("b2")

    s = Sheet(LASER, 0.25)
    s.head("KESTREL"), menu(s, 4)
    s.panel(400, 110, 1160, 700, cut=24)
    s.text(440, 164, "Upgrades", 50, WHITE, "Bold")
    for i, (name, now, then, level, price) in enumerate((("Engines", "Faster bursts", "", 0, "1,800"), ("Shield", "Shield comes back sooner", "", 1, "2,900"), ("Missile racks", "Two more missiles", "", 0, "1,400"), ("Fuel tank", "Fly farther without filling up", "", 0, "900"), ("Hold", "Room for 8 t more", "", 2, "done"))):
        y = 212 + 98 * i
        s.panel(436, y, 1088, 86, i == 0, cut=14)
        s.text(464, y + 43, name, 36, WHITE, "Bold"), s.text(740, y + 43, now, 30, PALE, "Medium"), s.pips(1200, y + 43, level, 2, GOOD, 34), s.text(1496, y + 43, price, 36, GOOD if price == "done" else AMBER, "Bold", "rm")
    s.button(1224, 716, 300, "Buy for 1,800")
    s.foot(("W S", "choose"), ("Enter", "buy"), ("Tab", "next page"))
    s.save("b3")

    s = Sheet(KIN)
    s.head("KESTREL"), menu(s, 6)
    s.panel(400, 110, 420, 700, cut=22)
    s.text(436, 162, "Training", 46, WHITE, "Bold")
    for i, (name, hard, _) in enumerate(FOES):
        y = 236 + 76 * i
        if i == 4:
            s.over(lambda d: (d.rectangle((404 * S, (y - 32) * S, 816 * S, (y + 32) * S), fill=(*AMBER, 60)), d.rectangle((404 * S, (y - 32) * S, 410 * S, (y + 32) * S), fill=(*AMBER, 255))))
        s.text(436, y, name, 36, WHITE, "Bold"), s.pips(690, y, hard, 5, AMBER if i == 4 else CYAN, 15)
    s.panel(1060, 520, 500, 290, cut=22)
    s.text(1094, 570, "Bulwark", 46, WHITE, "Bold"), s.lines(1094, 622, "Thick armour in front. Get behind it. Free, and nothing can be lost.", 29, 440)
    s.button(1094, 720, 430, "Fight")
    s.foot(("W S", "choose"), ("Enter", "fight"), ("Tab", "next page"))
    s.save("b4")


a(), b()
for which in "ab":
    sheet = Image.new("RGB", (W * 2 + 30, H * 2 + 30), (30, 34, 40))
    for i in range(4):
        sheet.paste(Image.open(f"{OUT}/{which}{i + 1}.png"), ((W + 30) * (i % 2), (H + 30) * (i // 2)))
    sheet.resize(((W * 2 + 30) // 2, (H * 2 + 30) // 2), Image.LANCZOS).save(f"{OUT}/{which}_all.jpg", quality=92)
