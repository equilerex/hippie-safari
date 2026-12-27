# Draws the animals of the waiting screen and writes src/Menagerie.h.
# Run after a change: python scripts/draw-menagerie.py [preview.png]   Needs Pillow.
#
# White shapes with black engraving in them, at the real size of the screen. All look to the left,
# where they go, and stand on the bottom row.
import math
import pathlib
import sys

from PIL import Image, ImageDraw

HEIGHT = 34
FINE = 8  # Drawn this much larger, then reduced
WHITE, BLACK = 255, 0


def smooth(points, closed):
    n = len(points)
    out = []
    for i in range(n if closed else n - 1):
        a, b, c, d = (points[(i + k) % n] if closed else points[min(max(i + k, 0), n - 1)] for k in (-1, 0, 1, 2))
        for step in range(8):
            t = step / 8
            out.append(tuple(0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t ** 3)
                             for p, q, r, s in zip(a, b, c, d)))
    return out if closed else out + [points[-1]]


class Drawing:
    def __init__(self, width):
        self.width = width
        self.image = Image.new('L', (width * FINE, HEIGHT * FINE), BLACK)
        self.pen = ImageDraw.Draw(self.image)

    def shape(self, *points, color=WHITE, sharp=False):
        points = points if sharp else smooth(points, True)
        self.pen.polygon([(x * FINE, y * FINE) for x, y in points], fill=color)

    def line(self, *points, width=1.3, color=WHITE, sharp=False):
        points = [(x * FINE, y * FINE) for x, y in (points if sharp else smooth(points, False))]
        self.pen.line(points, fill=color, width=round(width * FINE), joint='curve')
        r = width * FINE / 2
        for x, y in (points[0], points[-1]):
            self.pen.ellipse((x - r, y - r, x + r, y + r), fill=color)

    def cut(self, *points, width=1.1, sharp=False):
        self.line(*points, width=width, color=BLACK, sharp=sharp)

    def oval(self, x, y, rx, ry=None, color=WHITE):
        ry = ry or rx
        self.pen.ellipse(((x - rx) * FINE, (y - ry) * FINE, (x + rx) * FINE, (y + ry) * FINE), fill=color)

    def ring(self, x, y, rx, ry=None, width=1.1, color=WHITE):
        ry = ry or rx
        self.line(*[(x + rx * math.cos(a * math.pi / 16), y + ry * math.sin(a * math.pi / 16)) for a in range(33)], width=width, color=color, sharp=True)

    def eye(self, x, y, r=1.1):
        self.oval(x, y, r, color=BLACK)

    def legs(self, y, *xs, width=3.4, foot=1.2):
        for x in xs:
            self.line((x, y), (x, HEIGHT - 1.6), width=width, sharp=True)
            self.line((x - foot, HEIGHT - 1), (x + 1, HEIGHT - 1), width=2, sharp=True)

    def pixels(self):
        small = self.image.resize((self.width, HEIGHT), Image.BOX)
        return small.point(lambda v: 255 if v > 118 else 0)


def lion():
    d = Drawing(56)
    d.line((44, 13), (51, 12), (53, 5), (50, 3), width=1.5)
    d.oval(50, 3.2, 2.8, 2.4)
    d.shape((18, 9), (34, 11), (45, 11), (48, 17), (45, 23), (32, 22), (20, 25))
    d.legs(21, 21, 27, 40, 45)
    d.cut((38, 15), (42, 18), (41, 23))
    spikes = []
    for i in range(36):
        a, r = i * math.pi / 18, (14, 11)[i % 2]
        spikes.append((15 + r * math.cos(a), 14.2 + r * math.sin(a)))
    d.shape(*spikes, sharp=True)
    for i in range(18):
        a = i * math.pi / 9 + 0.17
        d.cut((14 + 8.6 * math.cos(a), 14 + 8.6 * math.sin(a)), (15 + 12.2 * math.cos(a), 14 + 12.2 * math.sin(a)), width=0.9, sharp=True)
    d.oval(12.5, 14.5, 8, 8, color=BLACK)
    d.oval(12.5, 14.5, 7, 7)
    d.cut((7.5, 11), (10, 11.6), width=1)
    d.cut((13.8, 11.6), (17, 11), width=1)
    d.eye(9, 13.4), d.eye(15, 13.4)
    d.shape((9.8, 16), (14.2, 16), (12, 18.4), color=BLACK, sharp=True)
    d.cut((12, 18), (12, 19.4), (9, 20))
    d.cut((12, 19.4), (15, 20))
    return d


def tiger():
    d = Drawing(62)
    d.line((48, 13), (55, 14), (58, 8), (55, 3), width=2.6)
    for x, y in ((53, 14), (57.6, 10), (57, 5.6)):
        d.cut((x - 2, y - 1), (x + 2, y + 1), width=1)
    d.shape((14, 10), (26, 10), (40, 9), (50, 12), (52, 19), (46, 23), (32, 22), (18, 24), (13, 18))
    d.legs(20, 18, 25, 43, 49, width=4)
    for x in (22, 26.5, 31, 35.5, 40, 44.5):
        d.shape((x - 1, 8), (x + 1.4, 8), (x + 1.8, 15 + x % 3), sharp=True, color=BLACK)
        d.shape((x + 1, 25), (x + 3, 25), (x + 2.6, 18.6), sharp=True, color=BLACK)
    for x in (18, 25, 43, 49):
        d.cut((x - 2, 26), (x + 1, 26.6)), d.cut((x - 1, 29.2), (x + 2, 29.6))
    d.oval(11, 13, 10.6, 9.8, color=BLACK)
    d.oval(4.4, 5.4, 3), d.oval(17.6, 5.4, 3)
    d.oval(4.6, 5.8, 1.3, color=BLACK), d.oval(17.4, 5.8, 1.3, color=BLACK)
    d.oval(11, 13, 9.4, 8.8)
    for x in (8.6, 11, 13.4):
        d.cut((x, 4.5), (x + (11 - x) * 0.2, 8), width=1)
    for side in (-1, 1):
        d.cut((11 + side * 10, 12), (11 + side * 6.8, 12.8)), d.cut((11 + side * 10, 15.6), (11 + side * 6.4, 15.4))
        d.eye(11 + side * 3.6, 11.6, 1.3)
    d.shape((8.8, 14.4), (13.2, 14.4), (11, 17), color=BLACK, sharp=True)
    d.cut((11, 16), (11, 18), (8, 18.8)), d.cut((11, 18), (14, 18.8))
    return d


def elephant():
    d = Drawing(60)
    # A howdah with a parasol
    d.line((38.5, 9), (38.5, 2), width=1.2, sharp=True)
    d.shape((28, 4), (32, 1), (38.5, 0), (45, 1), (49, 4), sharp=True)
    d.cut((33.4, 1.4), (32.4, 4), width=0.9, sharp=True), d.cut((43.6, 1.4), (44.6, 4), width=0.9, sharp=True)
    d.line((55, 15), (58, 19), (57, 24), width=1.3)
    d.shape((22, 12), (34, 10.5), (48, 11), (56, 16), (55, 25), (42, 26), (26, 26))
    d.legs(23, 27, 34, 47, 53, width=5.2, foot=1.6)
    d.cut((30.6, 26), (30.6, 34)), d.cut((50, 26), (50, 34))
    d.shape((29.6, 7.6), (47.4, 7.6), (46, 15.6), (31, 15.6), color=BLACK, sharp=True)
    d.shape((31, 8.6), (46, 8.6), (44.8, 14.4), (32.2, 14.4), sharp=True)
    for x in (34.6, 38.5, 42.4):
        d.cut((x, 10), (x, 13.4), width=1, sharp=True)
    d.shape((10, 10), (17, 5.4), (25, 9), (25, 18), (18, 22), (11, 19))
    d.line((11.4, 14), (8.6, 21), (8, 27), (4.6, 30), (2, 27.6), width=4)
    for y in (19, 21.6, 24.2, 26.8):
        d.cut((5.6, y), (9.4, y + 0.5), width=0.8)
    d.line((13.4, 20), (9.4, 24.4), (5, 23.4), width=1.8)
    d.shape((18, 6.4), (27, 5.6), (30, 13), (27, 21), (21, 18), color=BLACK)
    d.shape((19.4, 7.8), (26.2, 7.2), (28.6, 13), (26, 19), (21.6, 16.6))
    d.cut((22.6, 10), (25.4, 13), (24.6, 16), width=0.9)
    d.eye(14.2, 12.6, 1.2)
    d.cut((12.4, 10.2), (15.8, 10), width=0.8)
    return d


def giraffe():
    d = Drawing(46)
    d.line((40, 17), (43.6, 21), (43, 26), width=1.2)
    d.oval(43, 26.4, 1.6, 2)
    d.shape((9, 5), (13, 4), (17, 9), (22, 15), (36, 15.4), (41, 18), (40, 24), (27, 24), (18, 24), (13, 13), (10, 9))
    for x, end in ((18.6, 17.6), (23.4, 23), (35.4, 35), (39.4, 40)):
        d.line((x, 22), (end, HEIGHT - 1), width=2.3, sharp=True)
    d.shape((1.4, 7.6), (6, 3.6), (12, 2.6), (13.4, 7), (8, 9), (2.6, 10))
    d.line((9.6, 3), (9, 0.6), sharp=True), d.line((12.4, 3), (13, 0.6), sharp=True)
    d.oval(9, 0.9, 1), d.oval(13, 0.9, 1)
    d.line((13, 4.6), (17, 3.4), width=1.8)
    d.eye(8, 5.6), d.cut((1.6, 8.6), (5, 8), width=0.8)
    for x, y, r in ((13.6, 9.4, 1.2), (16.2, 13, 1.4), (18.8, 17.2, 1.7), (23.2, 18, 1.8), (21, 21.6, 1.4), (27.8, 17.6, 1.7), (26.6, 21.8, 1.6),
                    (32.2, 18.6, 1.9), (31, 22.4, 1.2), (36.8, 19, 1.6), (36.2, 22.8, 1.2)):
        d.shape((x - r, y - r * 0.4), (x, y - r), (x + r, y - r * 0.2), (x + r * 0.5, y + r), (x - r * 0.7, y + r * 0.8), color=BLACK, sharp=True)
    return d


def rhino():
    d = Drawing(58)
    d.line((52, 14), (56, 17), (55.4, 21), width=1.4)
    d.shape((12, 14), (20, 8), (34, 8), (48, 8), (54, 14), (53, 23), (40, 26), (24, 26), (15, 23))
    d.legs(22, 24, 30.6, 44, 50, width=5, foot=1.4)
    d.shape((2.6, 22), (5, 17.4), (12, 13), (20, 11.4), (22, 19), (16, 24), (8, 26), (3.4, 25.6))
    d.shape((2.8, 19.4), (0.6, 8), (7.8, 16.4), sharp=True)
    d.shape((8.8, 15), (9, 9.6), (12.8, 13.6), sharp=True)
    d.shape((16, 12), (17, 5.6), (21, 11), sharp=True)
    d.eye(12, 17.4, 1.2), d.cut((10, 15.6), (13.6, 15.4), width=0.8), d.eye(5, 21.4, 0.8), d.cut((3.4, 24), (8.6, 23.2), width=0.9)
    d.cut((23, 9), (21.4, 15), (24, 22), (20, 25))  # Plates
    d.cut((40, 8), (38, 15), (41, 24)), d.cut((24, 21), (32, 22.6), (39.6, 21))
    for x, y in ((28, 12), (32, 13), (35, 11), (29, 16.4), (34, 17), (45, 12), (49, 13), (44, 16), (48, 17.4)):
        d.eye(x, y, 0.62)
    return d


def crocodile():
    d = Drawing(64)
    d.shape((22, 19), (34, 16), (46, 18), (56, 23), (63, 32), (52, 29.6), (42, 30), (24, 30))
    for x in range(26, 60, 4):
        y = 17.6 - 1.4 * math.sin((x - 22) / 7) + max(0, x - 44) * 0.62
        d.shape((x - 2, y + 2), (x + 0.6, y - 2.8), (x + 2.4, y + 2.4), sharp=True)
    d.shape((22, 15), (27, 18), (26, 24), (16, 23), (4, 20.4), (0.8, 17), (4, 15.8), (14, 17), (18, 14), sharp=False)
    d.shape((26, 23), (16, 26), (3, 29), (2, 31.4), (16, 31), (28, 29))
    for x in (4, 8, 12, 16):
        d.shape((x - 1.3, 19.6), (x + 1.3, 20), (x, 24), sharp=True)
        d.shape((x + 0.8, 29), (x + 3.4, 28.4), (x + 2, 24.8), sharp=True)
    d.oval(19.6, 14.4, 2.8), d.eye(19, 14.4, 1.3)
    d.eye(3.6, 17.4, 0.8)
    for x in (29, 44):
        d.line((x, 28), (x - 2, 31), (x - 4.4, 33), width=2.8)
    for x in (30, 34, 38, 42, 46):
        d.cut((x, 21.4), (x + 1.6, 23), width=1), d.cut((x + 1.4, 25.4), (x + 3, 27), width=1)
    return d


def cobra():
    d = Drawing(44)
    d.line((38, 24), (42.4, 20), (42, 15), width=1.8)
    for y, rx, x in ((29.6, 17, 25), (24.4, 13.4, 26), (20, 9.4, 26.6)):
        d.oval(x, y, rx + 1, 4.8, color=BLACK)
        d.oval(x, y, rx, 3.8)
        for i in range(-int(rx) + 3, int(rx) - 1, 5):
            d.shape((x + i, y - 2.2), (x + i + 1.7, y), (x + i, y + 2.2), (x + i - 1.7, y), color=BLACK, sharp=True)
    d.shape((9, 7), (13, 3), (18, 7), (20.4, 13), (18, 19), (22, 24), (15, 25.4), (10.8, 19), (7, 13), color=BLACK)
    d.shape((9.6, 7), (13, 4), (17, 7.6), (19, 13), (16.6, 18.6), (20, 23.6), (15.6, 24.4), (12, 18.6), (8, 13))
    for y in (13, 15.4, 17.8, 20.2, 22.6):
        d.cut((11.4 + (y - 13) * 0.35, y), (15.4 + (y - 13) * 0.3, y + 0.3), width=0.9)
    d.shape((4.4, 6), (9, 2), (15, 2), (17, 6), (13, 9), (7, 9.4))
    d.eye(10, 5, 1.3)
    d.cut((4.6, 7.4), (9, 7.2), width=0.8)
    d.line((5, 7.8), (2.4, 8.6), (0.6, 7.4), width=1), d.line((2.4, 8.6), (0.6, 10.4), width=1)
    d.ring(13.4, 11.2, 1.6, width=0.9, color=BLACK)
    return d


def pig():
    d = Drawing(52)
    # It is Danish
    d.line((31, 12), (31, 0.6), sharp=True)
    d.shape((32, 0.4), (46, 0.4), (43.6, 4), (46, 7.8), (32, 7.8), sharp=True)
    d.cut((36.4, 0), (36.4, 8.4), width=1.7, sharp=True), d.cut((31.8, 4.1), (45, 4.1), width=1.7, sharp=True)
    d.line((46, 18), (49, 15.4), (51, 18), (48.6, 20), (47.6, 16.6), (50.6, 13.4), width=1.1)
    d.shape((14, 14), (24, 10.4), (38, 10.6), (47, 17), (46, 25), (36, 29), (22, 29), (14, 26))
    for x in (20.6, 26, 38, 43):
        d.line((x, 26), (x, 31), width=4, sharp=True)
        d.shape((x - 2.2, 31), (x + 2.2, 31), (x + 1.6, 34), (x - 2.6, 34), sharp=True)
        d.cut((x - 0.2, 31.6), (x - 0.6, 34), width=0.9, sharp=True)
    d.oval(12.6, 19, 10.2, 9.4, color=BLACK)
    d.oval(12.6, 19, 9.2, 8.4)
    d.shape((13, 12.6), (18.4, 7.4), (21, 16), (17, 15.4), color=BLACK, sharp=True)
    d.shape((14.4, 12.6), (17.8, 9.4), (19.6, 14.6), (16.8, 14), sharp=True)
    d.shape((5, 13.4), (4, 7.8), (9.6, 11.4), sharp=True)
    d.oval(5, 20.6, 5, 4.2, color=BLACK), d.oval(4.6, 20.6, 4.2, 3.5)
    d.oval(3.4, 20.6, 0.8, 1.3, color=BLACK), d.oval(6.2, 20.6, 0.8, 1.3, color=BLACK)
    d.eye(6.8, 15, 1.1), d.eye(12.6, 15.4, 1.2)
    d.cut((9, 25), (12.4, 25.2), (15, 23))
    for x in range(26, 44, 4):  # Bristles
        d.cut((x, 25.6), (x + 2, 23.4), width=0.8), d.cut((x + 1, 15.8), (x + 3, 14), width=0.8)
    return d


def cat():
    d = Drawing(48)
    # Bottle brush, straight up
    tail = [(40, 18), (43.4, 11), (41.6, 4), (44, 1)]
    d.line(*tail, width=3)
    for x, y in ((42.6, 13), (43.2, 10), (42.4, 7), (42, 4.4)):
        d.line((x - 4, y - 2), (x, y), (x + 4, y - 2), width=1.1, sharp=True)
    back = [(13, 16), (18, 10), (25, 6.4), (32, 7.6), (38, 12), (42, 18), (41, 23), (32, 20), (24, 19.6), (18, 24)]
    d.shape(*back)
    for x, y, dx, dy in ((16, 11.6, -1.4, -3.4), (19.4, 9, -1, -3.8), (23, 7, -0.6, -4), (26.6, 6.4, 0.4, -4), (30, 7, 1, -4), (33.4, 8.6, 2, -3.6), (36.6, 11, 2.4, -3)):
        d.shape((x - 1.4, y + 1.4), (x + dx, y + dy), (x + 1.4, y + 1.4), sharp=True)
    for top, foot in ((16.6, 13.6), (20.6, 20), (35.6, 34), (40, 41.4)):
        d.line((top, 20), (foot, HEIGHT - 1.4), width=2.8, sharp=True)
        d.line((foot - 1.6, HEIGHT - 1), (foot, HEIGHT - 1), width=2, sharp=True)
    d.oval(10.6, 17.4, 9.6, 8.2, color=BLACK)
    d.shape((2.6, 14), (2.4, 5.8), (8.6, 10.4), sharp=True), d.shape((12.4, 10.4), (18.6, 5.8), (18.6, 14), sharp=True)
    d.oval(10.6, 17.4, 8.6, 7.2)
    for x in (6.8, 14.2):
        d.oval(x, 15.6, 2.7, 2.9, color=BLACK), d.oval(x, 15.6, 1.7, 1.9), d.line((x, 14.4), (x, 16.8), width=0.8, color=BLACK, sharp=True)
    d.shape((7.4, 19.4), (13.8, 19.4), (12.6, 23), (8.6, 23), color=BLACK, sharp=True)
    for x in (8.6, 12.6):
        d.shape((x - 0.9, 19.2), (x + 0.9, 19.2), (x, 22), sharp=True)
    for y in (17.8, 20):
        d.line((3.6, y), (0.4, y - 0.6 + (y - 18.6)), width=0.9, sharp=True), d.line((18, y), (21.6, y - 0.6 + (y - 18.6)), width=0.9, color=BLACK, sharp=True)
    return d


def disc(d, x, y, rx):
    """A robot vacuum cleaner, seen from the front and a bit from above"""
    d.oval(x, y + 5, rx, 5.4)
    d.pen.rectangle(((x - rx) * FINE, y * FINE, (x + rx) * FINE, (y + 5) * FINE), fill=WHITE)
    d.oval(x, y, rx + 0.1, 5.4, color=BLACK)
    d.oval(x, y - 0.6, rx - 0.6, 4.8)
    d.cut((x - rx, y + 4.4), (x - rx * 0.6, y + 8), (x, y + 9), (x + rx * 0.6, y + 8), (x + rx, y + 4.4), width=0.9)
    for side in (-1, 1):  # Brushes
        for dx, dy in ((5, 0.6), (4.4, 2.6), (2, 3.4)):
            d.line((x + side * (rx - 4), HEIGHT - 3.6), (x + side * (rx - 4 + dx), HEIGHT - 4 + dy), width=0.9, sharp=True)


def roomba():
    d = Drawing(48)
    disc(d, 24, 21, 20)
    d.ring(24, 20.2, 14, 3.2, width=0.8, color=BLACK)
    d.oval(24, 20, 5.4, 2.2, color=BLACK), d.oval(24, 20, 3, 1.1)
    # It is thinking
    for r in (4, 7.4, 10.8):
        d.line(*[(24 + r * math.cos(a), 15.4 + r * math.sin(a)) for a in (-2.3, -2, -1.57, -1.14, -0.84)], width=1.1)
    return d


def cat_on_roomba():
    d = Drawing(48)
    d.line((34, 21), (40, 19), (42, 12), (38.4, 8.6), width=2.4)
    disc(d, 24, 23, 20)
    d.shape((15, 25), (14.6, 16), (19, 10), (29, 12), (35, 19), (35, 25), color=BLACK)
    d.shape((16.2, 24), (16, 16), (20, 11), (28, 13), (33.6, 19), (33.6, 24))
    d.cut((27.4, 24), (28, 19.4), (31.4, 18.6)), d.cut((19.6, 24), (19.6, 20)), d.cut((22.8, 24), (22.8, 20))
    for x in (29, 31, 33):
        d.cut((x - 1, 14.6 + (x - 29) * 0.6), (x - 2.6, 17 + (x - 29) * 0.4), width=0.8)
    d.oval(17, 9.4, 8.6, 7.2, color=BLACK)
    d.shape((9.8, 7), (9.8, 0), (15, 3.4), sharp=True), d.shape((19, 3.4), (24.2, 0), (24.2, 7), sharp=True)
    d.oval(17, 9.4, 7.6, 6.2)
    # Not impressed
    for x in (13.8, 20.2):
        d.cut((x - 2, 7.6), (x + 2, 7.6), width=1, sharp=True), d.eye(x, 8.8, 1.1)
    d.shape((15.8, 10.8), (18.2, 10.8), (17, 12.2), color=BLACK, sharp=True)
    d.cut((14.6, 14), (17, 12.8), (19.4, 14), width=0.8)
    return d


def wolpertinger():
    d = Drawing(48)
    # Hare, antlers, wings, fangs. Stuffed in Bavaria
    d.oval(42, 26, 3.4)
    d.shape((16, 20), (24, 17), (34, 17), (41, 23), (40, 31), (28, 32), (17, 30))
    d.line((18, 28), (17, 33), width=3), d.line((33, 32), (24, 33), width=2.6)
    d.cut((30, 31), (30, 25), (35, 23), (38, 26))
    wing = [(23, 22), (25, 10), (32, 4), (46, 2), (43, 7), (45, 9), (40, 12), (41, 15), (35, 16), (34, 20)]
    d.shape((21.6, 23), (24, 9), (31, 2.6), (47.6, 0.6), (44.6, 7), (47, 9.4), (42, 12.6), (43, 16), (37, 17.4), (35.4, 22), color=BLACK, sharp=True)
    d.shape(*wing, sharp=True)
    for a, b in (((29, 10), (42, 5.6)), ((28.6, 13), (39.4, 10)), ((27.6, 16), (35, 14.2))):
        d.cut(a, b, width=0.9, sharp=True)
    d.shape((4, 20), (8, 15.4), (15, 15), (19, 20), (16, 25.6), (8, 25.6))
    d.shape((14, 16), (17.4, 7), (21.6, 7.6), (19, 17.4)), d.cut((17, 15), (19.4, 9.6), width=0.9)
    d.line((10, 16), (8.6, 10), (4.4, 6.4), (4.6, 2), width=1.5), d.line((7.6, 8.8), (2, 9.4), (0.8, 6), width=1.3), d.line((9, 11), (12, 6.4), (11, 2.4), width=1.4)
    d.line((11.4, 8), (14.6, 4.6), width=1.2)
    d.eye(10, 19, 1.5), d.oval(9.6, 18.6, 0.6)
    d.eye(4.4, 21, 0.8), d.cut((5.4, 23.6), (10, 23.6), width=0.9)
    d.shape((5.6, 23.6), (7.4, 23.6), (6.4, 28.4), sharp=True), d.shape((8.4, 23.6), (10.2, 23.6), (9.2, 28.4), sharp=True)
    return d


def mermaid():
    d = Drawing(62)
    # Barnum's: half an ape, half a fish, very cross
    d.shape((17, 14), (25, 14), (34, 20), (44, 24.6), (52, 23), (55, 26), (46, 31.4), (32, 31), (20, 27))
    d.shape((50, 25), (54, 16), (61, 11), (59, 19), (61.6, 24), (58, 27), (61, 32.6), (53, 30), sharp=True)
    for a, b in (((55, 23), (59.4, 15)), ((56, 25), (60, 23.6)), ((55, 27.4), (59, 30.6))):
        d.cut(a, b, width=0.8, sharp=True)
    d.shape((33, 20), (38, 12), (44, 16), (45, 24), sharp=True)
    for a, b in (((36.6, 21), (38.8, 15)), ((40, 22.6), (42, 17))):
        d.cut(a, b, width=0.8, sharp=True)
    for x in (31, 35.4, 39.8, 44.2, 48.6):  # Scales
        for y in (24.6, 28.2):
            dx = 0 if y < 26 else 2.2
            d.cut((x + dx + 1.6, y - 1.6 + (x - 31) * 0.05), (x + dx, y + (x - 31) * 0.05), (x + dx + 1.6, y + 1.6 + (x - 31) * 0.05), width=0.8)
    for y in (17.4, 20, 22.6):  # Ribs
        d.cut((19.6, y), (23, y + 1.2), (27, y + 0.6), width=0.9)
    d.line((19, 17), (13, 23), (12, 31), width=2.4), d.line((12, 31.6), (8, 32.6), width=1.6)
    d.line((26, 19), (24.6, 25), (21, 32), width=2.6, color=BLACK), d.line((26, 19), (23.6, 25), (19.6, 31.6), width=2), d.line((19.6, 32), (15.6, 32.8), width=1.4)
    d.oval(12, 9.4, 9.6, 9, color=BLACK), d.oval(12, 9, 8.6, 8)
    d.oval(21, 9, 2.4, 2.8), d.eye(21.2, 9, 1)
    for i in range(7):
        x = 5 + i * 2.4
        d.line((x, 3.4 - 2 * math.sin(i / 2)), (x + 0.8, 0.6), width=0.9, sharp=True)
    for x in (8, 14):
        d.oval(x, 7.8, 2.4, 2.2, color=BLACK), d.oval(x, 8, 0.9)
        d.cut((x - 2.6, 4.4 + (x > 10)), (x + 2.6, 5.4 - (x > 10)), width=0.8, sharp=True)
    d.eye(10, 10.6, 0.7), d.eye(12, 10.6, 0.7)
    d.shape((5.6, 12.4), (16.4, 12.4), (15, 16), (7, 16), color=BLACK, sharp=True)
    for x in (7.4, 10, 12.6, 15):
        d.line((x, 12.6), (x, 13.6), width=1.1, sharp=True), d.line((x - 0.8, 15.4), (x - 0.8, 14.9), width=1, sharp=True)
    return d


def crocostrich():
    d = Drawing(54)
    # Neither half was asked
    d.shape((26, 13), (36, 8), (46, 9), (52, 4), (50, 10), (53.6, 11), (49, 14), (51, 17.6), (45, 21), (34, 22), (26, 19))
    for x, y in ((31, 14), (36, 12), (41, 12), (34, 17.6), (39.4, 17), (44.6, 16)):
        d.cut((x - 1.6, y - 1), (x, y + 1.4), (x + 2.6, y - 0.6), width=0.9)
    d.line((35, 20), (36.6, 26), (33, 33), width=2, sharp=True), d.line((40, 20), (44, 25.6), (42, 33), width=2, sharp=True)
    for x in (33, 42):
        d.line((x, 33), (x - 4, 33), width=1.8, sharp=True)
    d.line((29, 16), (24, 17.4), (22, 12), (23, 6), width=3)
    d.shape((26, 3), (25, 7.6), (18, 8), (6, 8), (0.8, 6), (2, 4), (12, 4.2), (17, 2), (22, 0.8))
    d.shape((25, 7), (18, 11), (6, 13.4), (4, 15.6), (17, 14.4), (26, 9.4))
    for x in (4, 7.6, 11.2, 14.8):
        d.shape((x - 1.1, 7.6), (x + 1.1, 7.6), (x, 10.8), sharp=True), d.shape((x + 1.4, 13.4), (x + 3.4, 12.8), (x + 2.2, 10.2), sharp=True)
    d.eye(19, 3.6, 1.2), d.eye(3.6, 5.2, 0.7)
    d.shape((22.6, 1.6), (25.4, 0), (25.8, 3), sharp=True)
    return d


def snailephant():
    d = Drawing(60)
    d.shape((16, 26), (28, 25), (48, 27), (59, 32), (58, 33.8), (16, 33.8), (13, 31))
    d.oval(40, 16.6, 16.4, 16.4, color=BLACK), d.oval(40, 16.6, 15.4, 15.6)
    d.line(*[(40 + (0.6 + a * 0.73) * math.cos(a), 17 + (0.6 + a * 0.73) * math.sin(a)) for a in [i * 0.3 for i in range(57)]], width=1.5, color=BLACK, sharp=True)
    for i in range(14):  # Growth lines
        a = 11.6 + i * 0.4
        r = 0.6 + a * 0.73
        d.cut((40 + (r - 1.4) * math.cos(a), 17 + (r - 1.4) * math.sin(a)), (40 + (r - 3) * math.cos(a), 17 + (r - 3) * math.sin(a)), width=0.8, sharp=True)
    d.shape((7, 11), (13, 4.4), (22, 5), (28, 12), (28, 24), (24, 33), (14, 33), (10, 20), color=BLACK)
    d.shape((8, 11), (13.4, 5.4), (21.6, 6), (26, 12), (26, 24), (24, 33), (15, 33), (12, 21))
    d.line((10, 11), (7.6, 18), (7.4, 25), (4.4, 28.6), (1.8, 26), width=4)
    for y in (16.4, 19, 21.6, 24.2):
        d.cut((5, y), (9.4, y + 0.4), width=0.8)
    d.line((12.6, 18.6), (9.4, 23), (5, 22), width=2.8, color=BLACK), d.line((13, 18), (9.8, 22.4), (5, 21.4), width=1.6)
    d.shape((16.6, 7), (27, 4.6), (32, 12), (29.4, 22), (22, 19.6), color=BLACK), d.shape((18, 8.4), (26.4, 6), (30.6, 12.4), (28.2, 20.2), (22.8, 18))
    d.cut((22, 10), (25.8, 12.6), (25.4, 16), width=0.9)
    d.eye(13.4, 11, 1.2), d.cut((11.4, 8.4), (15, 8.6), width=0.8)
    return d


def explorer():
    d = Drawing(44)
    # A pith helmet that went on alone, with a net
    d.line((26, 24), (39, 7), width=1.2, sharp=True)
    d.ring(38.6, 4.6, 4.4, 3.6, width=1.1)
    d.shape((36, 7), (42.6, 5), (43.4, 15), sharp=True)
    for a, b in (((37.6, 8), (43, 13)), ((39.6, 7), (43, 10)), ((42, 6.4), (39, 10.6)), ((43, 9.6), (41, 12.8))):
        d.cut(a, b, width=0.8, sharp=True)
    for x in (13, 21):
        d.line((x, 24), (x, 31), width=1.8, sharp=True)
        d.shape((x - 4.4, 34), (x - 3.6, 31), (x - 1.4, 30), (x + 1.8, 30), (x + 1.8, 34), sharp=True)
    d.shape((9, 17), (25, 17), (24, 24), (17, 27.4), (10, 24), sharp=True)
    d.oval(13, 19.6, 2.1, 1.7, color=BLACK), d.oval(20, 19.6, 2.1, 1.7, color=BLACK), d.oval(12.6, 19.6, 0.8), d.oval(19.6, 19.6, 0.8)
    d.shape((16.6, 22), (12, 21.8), (7.6, 24.6), (13, 25), (16.6, 23.6), (20, 25), (26, 24.6), (21, 21.8), color=BLACK)
    d.shape((6.6, 14.4), (8.4, 6.4), (14, 2.4), (20, 2.4), (25.4, 6.6), (27.4, 14.4), sharp=False)
    d.shape((0.4, 17.4), (6, 12.6), (17, 11.6), (28, 12.6), (33.6, 17.4), (27, 17), (17, 16), (7, 17), color=BLACK)
    d.shape((0.8, 17.2), (6.4, 13.6), (17, 12.8), (27.6, 13.6), (33, 17.2), (27, 16.4), (17, 15.4), (7, 16.4))
    d.cut((7.6, 9.6), (17, 8.4), (26.4, 9.6), width=1), d.cut((7, 11.4), (17, 10.2), (27, 11.4), width=1)
    d.oval(17, 1.6, 1.8, 1.4)
    d.cut((17, 4), (17, 8), width=0.9), d.cut((12.6, 4.4), (11, 8), width=0.9), d.cut((21.4, 4.4), (23, 8), width=0.9)
    return d


def the_man():
    d = Drawing(36)
    # He burns on Saturday
    d.shape((18, 0.2), (21.2, 3.4), (20, 8.4), (16, 8.4), (14.8, 3.4), sharp=True)
    d.cut((18, 1.8), (18, 7), width=0.9, sharp=True)
    for side in (-1, 1):
        at = lambda x, y: (18 + side * x, y)
        d.line(at(0.6, 10), at(6.6, 10.6), at(11.4, 6.6), at(14, 0.8), width=2, sharp=True)
        d.line(at(6.4, 11), at(1.8, 20), width=1.6, sharp=True)
        d.line(at(1.4, 20), at(4.6, 25), at(7.4, 29.6), width=2.2, sharp=True)
        d.line(at(0.4, 12.6), at(4.4, 13.4), width=0.9, sharp=True)
        for x, top in ((10.4, 25), (13.4, 27), (16.4, 29)):  # Flames
            d.shape(at(x - 1.8, 34), at(x - 1.6, 30.6), at(x, top), at(x + 1.4, 31), at(x + 1.4, 34), sharp=True)
    d.line((18, 9), (18, 20), width=1.2, sharp=True)
    d.shape((9, 30), (27, 30), (29, 34), (7, 34), sharp=True)
    d.cut((9, 32), (27, 32), width=0.8, sharp=True)
    return d


def tortoiraffe():
    d = Drawing(50)
    # Slow, but sees it coming
    d.line((46, 28), (49, 30), width=1.8)
    d.line((21, 26), (14.4, 21), (12.4, 12), (11, 6), width=3.6)
    for x, y in ((12, 10), (13.4, 14.4), (15, 18.8)):
        d.eye(x, y, 1)
    d.shape((1.4, 6.8), (5, 3.2), (11, 1.6), (14, 5), (9, 8.6), (3, 9))
    d.line((9, 2.6), (8.4, 0.4), width=1.2, sharp=True), d.line((12, 2.6), (12.8, 0.4), width=1.2, sharp=True)
    d.eye(7.4, 5, 1), d.cut((1.6, 7.6), (5, 7), width=0.8)
    for x in (22, 28, 39, 44):
        d.line((x, 28), (x - 1, 32.8), width=3.8, sharp=True)
    d.shape((17, 28), (19, 20), (26, 14), (36, 14), (44, 20), (47, 28), color=BLACK), d.shape((18, 27.6), (20, 20.6), (26.6, 15), (35.6, 15), (43, 20.6), (46, 27.6))
    d.line((16, 28.6), (48, 28.6), width=2)
    d.cut((18, 27), (47, 27), width=0.9, sharp=True)
    d.shape((27, 18), (35, 18), (38, 22), (34.4, 26), (27.6, 26), (24, 22), color=BLACK, sharp=True), d.shape((27.8, 19.2), (34.4, 19.2), (36.6, 22), (33.8, 24.8), (28.2, 24.8), (25.4, 22), sharp=True)
    for a, b in (((27, 18), (25.6, 15)), ((35, 18), (36.6, 15)), ((24, 22), (19.6, 22)), ((38, 22), (43.4, 22)), ((27.6, 26), (26.6, 27.4)), ((34.4, 26), (35.4, 27.4))):
        d.cut(a, b, width=1, sharp=True)
    return d


def octopus():
    d = Drawing(54)
    # A gentleman
    for points in (((20, 22), (12, 23), (7, 28), (1.6, 26.6), (2.6, 22)), ((21, 24), (14, 28), (11, 32.4), (5, 32)), ((25, 25), (22, 31), (18, 33), (15, 31)),
                   ((29, 25), (31, 31), (36, 33), (39, 31)), ((33, 24), (40, 27), (43, 32.4), (49, 32)), ((34, 22), (42, 22), (47, 27), (52.4, 25), (51, 20.6))):
        d.line(*points, width=2.8)
        for i in (1, 2):
            d.oval(points[i][0], points[i][1] + 0.7, 0.6, color=BLACK)
    d.shape((17, 14), (20, 8), (34, 8), (37, 14), (36, 23), (30, 26.6), (24, 26.6), (18, 23))
    d.shape((20, 1), (34, 1), (33, 7.4), (21, 7.4), sharp=True), d.shape((16, 7), (38, 7), (38, 9.4), (16, 9.4), sharp=True)
    d.cut((21, 5.4), (33, 5.4), width=1, sharp=True), d.cut((17, 10), (37, 10), width=0.9, sharp=True)
    d.ring(22, 15.6, 3.6, color=BLACK), d.eye(21.4, 15.6, 1.4), d.cut((25, 18), (26.4, 24), width=0.8)
    d.eye(31.4, 15.6, 1.5), d.cut((29, 12.6), (34, 13), width=0.8)
    d.shape((21, 21.4), (24, 19.6), (27, 21), (30, 19.6), (33, 21.4), (30, 22.4), (27, 21.8), (24, 22.4), color=BLACK)
    return d


def dragon():
    d = Drawing(64)
    d.line((42, 25), (52, 27), (58, 22), (56, 16), width=3), d.shape((56, 9), (60.6, 16.4), (52.4, 17), sharp=True)
    wing = ((26, 19), (29, 3), (44, 0.6), (53, 5), (47, 8), (48.6, 13), (42, 12.4), (41, 18), (36, 16), (35, 21))
    d.shape(*wing, sharp=True)
    for end in ((44, 1.6), (47, 8), (42, 12.4)):
        d.cut((29, 8), end, width=0.9, sharp=True)
    d.shape((20, 20), (28, 17.6), (38, 18), (46, 24), (42, 30), (28, 30), (20, 27))
    for x in (25, 40):
        d.line((x, 28), (x + 1, 32), (x - 3, 33), width=3)
    d.line((22, 24), (17, 19), (18, 12), (14, 8), width=4.4)
    for x, y in ((21.6, 17), (21.4, 13), (19.6, 8.6)):
        d.shape((x - 1.6, y - 1.6), (x + 3.4, y - 0.4), (x - 0.6, y + 2.2), sharp=True)
    d.shape((4, 9), (8, 5), (15, 4), (18, 8), (13, 10.4), (5, 11)), d.shape((14, 5), (20.6, 0.6), (18, 6.6), sharp=True)
    d.shape((13, 11), (6, 14), (8.6, 15), (15, 13), sharp=True)
    d.eye(12, 6.8, 1.1), d.eye(6, 8.2, 0.7)
    for x, y, r in ((3.4, 15, 1.4), (1.6, 19, 1.1), (5, 19.6, 0.9)):  # It smokes
        d.ring(x, y, r, width=0.9)
    for x in range(25, 41, 4):
        d.cut((x, 22), (x + 1.4, 24), (x + 3, 22), width=0.9), d.cut((x + 2, 25.6), (x + 3.4, 27.6), (x + 5, 25.6), width=0.9)
    return d


def unicorn():
    d = Drawing(56)
    d.line((44, 15), (51, 14), (52, 21), (55, 27), width=3.4), d.cut((46, 15.4), (50.6, 17), (51.6, 24), width=0.9)
    d.shape((19, 14), (30, 13.6), (42, 12.6), (47, 17), (45, 23), (32, 22.4), (21, 24))
    for a, b, c in (((22, 21), (15, 24.6), (17, 30)), ((25, 22), (25, 28), (24, 33)), ((41, 21), (44, 27), (41, 33)), ((44.6, 20), (48, 26), (46, 33))):
        d.line(a, b, c, width=2.6)
    d.shape((13, 6), (19, 5), (26, 12), (25, 21), (18, 18), (15, 12), (8, 15.6), (4, 13.6), (6, 10.6))
    d.shape((14, 5), (15, 2), (17.4, 5.4), sharp=True)
    d.shape((9.4, 7.6), (1, 0.2), (12.4, 5.4), sharp=True), d.cut((6.4, 3.4), (5.4, 5.4), width=0.8, sharp=True), d.cut((8.8, 4.2), (8, 6.8), width=0.8, sharp=True)
    for x, y in ((19, 5), (22.4, 8), (25, 11.6), (26.6, 15.6)):  # Mane
        d.shape((x - 3, y), (x + 1, y - 2), (x + 5, y + 1), (x + 2, y + 4.4)), d.cut((x - 1, y + 1), (x + 3, y + 1), width=0.9)
    d.eye(11.4, 9, 1.2), d.eye(6, 12.6, 0.7), d.cut((5, 14.4), (8.4, 13.4), width=0.8)
    # A star where it matters
    star = [(39 + (3.8, 1.7)[i % 2] * math.sin(i * math.pi / 5), 17.4 - (3.8, 1.7)[i % 2] * math.cos(i * math.pi / 5)) for i in range(10)]
    d.shape(*star, sharp=True, color=BLACK)
    return d


def dinosaur():
    d = Drawing(58)
    d.shape((22, 14), (32, 14), (40, 20), (50, 23), (57.6, 20), (52, 28), (40, 28), (28, 28), (20, 22))
    d.shape((26, 22), (36, 21), (37, 28), (33, 30), (34, 34), (26, 34), (28, 30)), d.shape((37, 23), (43, 24), (41, 30), (43, 34), (36, 34), (38, 29))
    d.shape((20, 6), (26, 10), (30, 18), (22, 22), (17, 14))
    d.shape((1, 6), (5, 2), (16, 0.6), (24, 4), (24, 10), (14, 10.4), (3, 9.6)), d.shape((23, 9), (14, 13), (4, 15), (5, 17.4), (17, 17), (25, 13))
    for x in (4, 7, 10, 13, 16):
        d.shape((x - 1, 9.2), (x + 1, 9.4), (x, 12), sharp=True), d.shape((x + 1.6, 15.4), (x + 3.4, 15), (x + 2.4, 12.8), sharp=True)
    d.eye(14, 4.2, 1.3), d.cut((11.4, 2.4), (16.6, 2.6), width=0.9), d.eye(3.6, 5.6, 0.7)
    d.line((20, 19.4), (14.6, 21.4), (11.4, 20), width=1.8), d.line((14.6, 21.4), (11.6, 23.4), width=1.3, sharp=True)
    for x, y in ((28, 17), (33, 18.4), (38, 21.4), (44, 24), (31, 22), (36, 25)):
        d.cut((x, y), (x + 2.4, y + 1), width=1)
    return d


def peacock():
    d = Drawing(56)
    for i in range(9):
        a = -1.72 + i * 0.26
        x, y = 28 + 25 * math.cos(a), 28 + 25 * math.sin(a)
        d.line((28, 27), (x, y), width=1, sharp=True)
        for r in (13, 17):
            fx, fy = 28 + r * math.cos(a), 28 + r * math.sin(a)
            d.line((fx, fy), (fx + 2.6 * math.cos(a + 0.7), fy + 2.6 * math.sin(a + 0.7)), width=0.8, sharp=True)
            d.line((fx, fy), (fx + 2.6 * math.cos(a - 0.7), fy + 2.6 * math.sin(a - 0.7)), width=0.8, sharp=True)
        d.oval(x, y, 2.9), d.oval(x, y, 1.5, color=BLACK), d.oval(x, y, 0.6)
    d.shape((14, 20), (18, 15), (30, 21), (36, 27), (28, 31), (19, 29), color=BLACK), d.shape((15, 21), (18, 17), (28, 22), (34, 27), (27, 30), (19.6, 28))
    d.line((17, 23), (13.6, 17), (14, 10), width=3), d.oval(12.6, 8.6, 3.2), d.shape((10.4, 7.6), (6, 9.6), (10.6, 10.4), sharp=True), d.eye(12, 8, 1)
    for x in (9.8, 12.6, 15.4):
        d.line((12.8, 6), (x, 1.8), width=0.8, sharp=True), d.oval(x, 1.5, 0.9)
    d.cut((22, 24), (26, 26.6), (31, 26.6)), d.cut((21, 26.4), (25, 28.4), width=0.9)
    d.line((22, 29), (21, 33), (17.6, 33), width=1.2, sharp=True), d.line((26, 29), (26, 33), (22.8, 33), width=1.2, sharp=True)
    return d


def shield(d, x):
    """The board of a hunting trophy, with a small brass plate"""
    d.shape((x - 11, 12), (x + 11, 12), (x + 11, 24), (x + 6, 30.6), (x, 34), (x - 6, 30.6), (x - 11, 24), sharp=True)
    d.shape((x - 9.6, 13.4), (x + 9.6, 13.4), (x + 9.6, 23.4), (x + 5.2, 29.4), (x, 32.4), (x - 5.2, 29.4), (x - 9.6, 23.4), sharp=True, color=BLACK)


def stag_head():
    d = Drawing(40)
    shield(d, 20)
    for side in (-1, 1):
        at = lambda x, y: (20 + side * x, y)
        d.line(at(3, 11), at(7, 8), at(13, 7), at(17, 1), width=1.7)
        for a, b in ((at(7, 8), at(6, 1.6)), (at(11.6, 7.2), at(11.4, 1)), (at(14.8, 5), at(18.8, 6))):
            d.line(a, b, width=1.3, sharp=True)
        d.shape(at(4.6, 12), at(13, 10.6), at(9, 16), at(5, 15.6), sharp=True)
    d.shape((14.6, 12), (20, 9.6), (25.4, 12), (24, 20), (22.6, 26), (17.4, 26), (16, 20))
    d.eye(17, 15.4, 1.2), d.eye(23, 15.4, 1.2), d.shape((18, 22.6), (22, 22.6), (20, 25), color=BLACK, sharp=True)
    d.oval(20, 29, 1.6, 0.7)
    return d


def walrus_head():
    d = Drawing(34)
    shield(d, 17)
    d.oval(17, 12.6, 10.6, 10.4, color=BLACK), d.oval(17, 12, 9.6, 9.4)
    d.eye(12.6, 9.4, 1.3), d.eye(21.4, 9.4, 1.3), d.cut((10.4, 6.8), (14, 6), width=0.9), d.cut((20, 6), (23.6, 6.8), width=0.9)
    d.oval(12.6, 16, 5, 4, color=BLACK), d.oval(21.4, 16, 5, 4, color=BLACK), d.oval(12.8, 15.8, 4.2, 3.3), d.oval(21.2, 15.8, 4.2, 3.3)
    d.shape((15.4, 11.8), (18.6, 11.8), (17, 14), color=BLACK, sharp=True)
    for x in (10.6, 13, 15, 19, 21, 23.4):
        d.eye(x, 16, 0.6)
    for x in (12.6, 21.4):
        d.shape((x - 3, 18.6), (x + 3, 18.6), (x + 2, 32), (x - 2, 32), sharp=True, color=BLACK), d.shape((x - 1.8, 19.6), (x + 1.8, 19.6), (x + 0.6, 30.6), (x - 0.6, 30.6), sharp=True)
    return d


def ape_head():
    d = Drawing(34)
    shield(d, 17)
    d.oval(17, 16.4, 11.4, 10.6, color=BLACK), d.oval(17, 16, 10.4, 9.6), d.oval(6.4, 15, 2.8, 3), d.oval(27.6, 15, 2.8, 3), d.eye(6.4, 15, 1), d.eye(27.6, 15, 1)
    d.shape((9.4, 14), (13, 10.6), (17, 12.4), (21, 10.6), (24.6, 14), (23.4, 19), (24, 23), (17, 25), (10, 23), (10.6, 19), color=BLACK)
    d.shape((10.6, 14), (13, 11.8), (17, 13.6), (21, 11.8), (23.4, 14), (21.8, 18.6), (22.6, 22), (17, 23.8), (11.4, 22), (12.2, 18.6))
    d.eye(13.8, 14.6, 1.3), d.eye(20.2, 14.6, 1.3), d.eye(15.8, 18, 0.8), d.eye(18.2, 18, 0.8), d.cut((12.6, 21), (17, 20.2), (21.4, 21), width=1)
    # A fez
    d.shape((11.6, 7.4), (13.4, 0.4), (21.6, 0.4), (23.4, 7.4), color=BLACK, sharp=True), d.shape((12.6, 7), (14.2, 1), (20.8, 1), (22.4, 7), sharp=True)
    d.line((17.4, 0.8), (25, 1.6), (26, 5.4), width=1), d.oval(26, 6, 1, 1.4)
    return d


ANIMALS = [lion, tiger, elephant, giraffe, rhino, crocodile, cobra, pig, cat, roomba, cat_on_roomba, wolpertinger, mermaid, crocostrich,
           snailephant, tortoiraffe, explorer, the_man,
           octopus, dragon, unicorn, dinosaur, peacock, stag_head, walrus_head, ape_head]


def main():
    drawings = [(animal.__name__.upper(), animal().pixels()) for animal in ANIMALS]
    if len(sys.argv) > 1:
        sheet = Image.new('L', (5 * 68, math.ceil(len(drawings) / 5) * 40), 0)
        for i, (_, image) in enumerate(drawings):
            sheet.paste(image, (i % 5 * 68 + 2, i // 5 * 40 + 3))
        sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST).save(sys.argv[1])
    out = ['// Written by scripts/draw-menagerie.py. Change the drawings there.', '#ifndef MENAGERIE_H', '#define MENAGERIE_H', '', '#include <cstdint>', '',
           'namespace Menagerie {', '', f'constexpr uint8_t HEIGHT = {HEIGHT};', '',
           '// All look to the left', 'enum Kind : uint8_t {', '  ' + ', '.join(name for name, _ in drawings), '};', '', '// XBM: rows from the top, the lowest bit is on the left']
    for name, image in drawings:
        data = []
        for y in range(HEIGHT):
            for x in range(0, image.width, 8):
                data.append(sum((image.getpixel((x + bit, y)) > 0) << bit for bit in range(8) if x + bit < image.width))
        out.append(f'constexpr uint8_t {name}_BITS[] = {{')
        out += ['    ' + ', '.join(f'0x{byte:02x}' for byte in data[i:i + 20]) + ',' for i in range(0, len(data), 20)]
        out.append('};')
    out += ['', 'struct Drawing {', '  uint8_t width;', '  const uint8_t* bits;', '};', 'constexpr Drawing DRAWINGS[] = {']
    out += [f'    {{{image.width}, {name}_BITS}},' for name, image in drawings]
    out += ['};', '', '}  // namespace Menagerie', '', '#endif  // MENAGERIE_H', '']
    pathlib.Path(__file__).parent.parent.joinpath('src/Menagerie.h').write_text('\n'.join(out), encoding='utf-8', newline='\n')
    print(len(drawings), 'drawings')


main()
