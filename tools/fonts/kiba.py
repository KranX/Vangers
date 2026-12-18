"""Hand-drawn Kiba outlines for Vangers Menu, independent of the Noto fallback.

Draw each filled stroke in a 46-unit square, y down. The first pair is a move,
subsequent pairs are lines, Q takes a quadratic control and an endpoint.
Strokes close implicitly. The final contour shaping is baked into the font.
"""
import math

from fontTools.pens.reverseContourPen import ReverseContourPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib.tables._g_l_y_f import flagOverlapSimple


def dot(x, y, k=1):
    return f"{x} {y} Q {x+7*k} {y} {x+6*k} {y+7*k} Q {x+k} {y+5*k} {x} {y}"


def voiced(x, y):
    return [dot(x, y, 1.1), dot(x+7, y-3)]


def to(x):
    return [
        f"{x} 1 Q {x+12} 2 {x+9} 11 {x+8} 22 Q {x+7} 33 {x+9} 40 {x+5} 46 "
        f"Q {x-1} 43 {x+1} 25 {x-1} 22 {x+1} 20 Q {x+4} 7 {x} 1",
        f"{x+6} 15 Q {x+32} 19 {x+26} 31 Q {x+19} 24 {x+6} 22",
    ]


def h(x, b, y, t=4.3, rise=1.1):
    w = b - x
    return (f"{x} {y-.64*t} Q {x+.2*w} {y-.2*t} {b-.35*w} {y-.5*t-rise} "
            f"Q {b-1} {y-.7*t-rise} {b} {y+.41*t-rise} "
            f"Q {b-.18*w} {y+.17*t-rise} {x+.37*w} {y+.51*t} "
            f"Q {x} {y+.8*t} {x} {y-.64*t}")


def v(x, y, b, t=5.8):
    a, z = x-t/2, x+t/2
    return (f"{a-1} {y} Q {z+.8} {y} {z} {y+5} Q {z-1.9} {(y+b)/2} {z} {b-3} "
            f"{x} {b} Q {a-1} {b-1} {a} {b-6} Q {a+1.4} {y+6} {a-1} {y}")


def box(x, y, b, c, t=4.8):
    return [
        h(x, b-1, y+2, t, .6),
        f"{x} {y} Q {x+t+1} {y+1} {x+t} {y+8} {x+t} {c-1} {x+2} {c+1} Q {x+1} {c-2} {x} {y}",
        f"{b-t} {y+1} Q {b-2} {y-1} {b+1} {y+3} Q {b-1} {y+6} {b-1} {c-2} "
        f"{b-5} {c+1} Q {b-6} {c-4} {b-t} {y+1}",
        h(x+3, b-1, c-3, t, .7),
    ]


# Hiragana and katakana. Keep the two voicing marks and the ring clear of the body.
ring = ("39 .5 Q 45 .5 45 7 Q 45 14 39 14 Q 32 14 32 7 Q 32 .5 39 .5 "
        "39 4 Q 36 4 36 7 Q 36 10 39 10 Q 42 10 42 7 Q 42 4 39 4")
strokes = {
    "し": ["8 1 Q 22 4 18 12 16 21 Q 12 42 29 35 Q 36 32 43 23 Q 40 40 26 44 "
           "Q 8 49 8 28 6 26 9 23 Q 12 12 9 10 7 9 Q 12 7 8 1"],
    "く": ["30 0 Q 42 5 32 12 17 22 Q 38 34 36 41 31 46 Q 26 34 9 27 "
           "Q 4 24 8 19 Q 22 12 26 7 25 5 28 5 Q 30 4 30 0"],
    "め": [
        "3 6 Q 10 5 12 13 Q 16 30 25 33 20 38 Q 12 33 6 15 Q 7 10 3 6",
        "23 1 Q 34 -1 31 9 Q 28 28 14 39 Q 5 46 2 35 Q -1 23 10 15 Q 22 5 36 12 "
        "Q 47 18 43 32 Q 40 43 27 44 31 39 Q 44 24 32 17 Q 22 11 11 21 "
        "Q 6 27 8 34 Q 15 31 20 21 Q 27 7 23 1",
    ],
    "る": ["6 4 Q 12 6 29 1 Q 36 1 35 7 21 18 Q 40 13 43 26 Q 46 41 25 44 "
           "Q 10 46 11 35 Q 14 26 23 31 Q 28 34 29 39 24 40 Q 18 32 16 36 "
           "Q 16 42 28 38 Q 40 33 34 25 Q 28 18 15 26 6 35 Q 0 31 6 25 24 9 Q 8 17 6 4"],
    "ロ": [
        "1 6 Q 11 7 26 4 Q 38 2 44 7 Q 39 13 39 22 41 23 39 25 Q 38 35 40 40 "
        "33 43 Q 29 33 35 11 Q 32 9 25 11 Q 5 17 1 6",
        "3 7 Q 14 10 13 18 14 39 10 44 Q 6 42 6 25 4 23 Q 7 22 6 15",
        "10 34 Q 20 36 34 31 37 38 Q 30 37 19 40 11 40",
    ],
    "ー": ["1 18 Q 7 22 20 20 Q 38 17 45 23 Q 42 24 40 27 Q 35 25 26 27 "
           "Q 14 30 10 27 8 29 Q 2 27 1 18"],
    "ト": to(10),
    "ド": to(8) + voiced(27, 4),
    "マ": [
        "1 7 Q 6 9 23 6 Q 40 2 45 10 Q 40 20 24 31 19 27 Q 31 17 33 12 Q 22 12 15 15 Q 2 19 1 7",
        "9 22 Q 20 20 31 33 Q 37 42 29 44 Q 25 33 9 22",
    ],
    "ル": [
        "8 9 Q 20 11 17 23 19 26 16 27 Q 13 41 0 44 Q 13 29 8 9",
        "21 1 Q 31 2 30 11 28 33 Q 38 29 45 18 Q 44 33 26 43 Q 18 42 21 32 "
        "22 19 20 16 23 14 Q 24 7 21 1",
    ],
    "チ": [
        "29 0 Q 40 5 32 11 Q 19 17 4 12 Q 24 7 29 0",
        "1 17 Q 7 20 28 17 Q 43 15 45 24 Q 39 21 17 25 Q 4 28 1 17",
        "17 11 26 9 Q 32 41 9 45 Q 20 37 20 26 17 24 20 21 Q 20 15 17 11",
    ],
    "プ": ["1 10 Q 8 13 24 8 Q 30 6 31 14 35 16 Q 34 19 32 23 34 25 30 26 "
           "Q 24 39 5 45 Q 20 33 24 17 Q 5 24 1 10", ring],
    "レ": ["6 2 Q 18 4 16 14 14 33 Q 31 27 44 12 Q 42 29 17 41 Q 8 47 5 39 "
           "Q 9 33 8 24 5 21 8 18 Q 10 9 6 2"],
    "イ": [
        "32 0 Q 45 5 32 16 Q 18 28 1 26 Q 23 16 30 5 29 4 32 4",
        "20 18 28 14 Q 26 28 29 38 25 46 Q 18 43 20 32 18 30 20 29 Q 22 23 20 18",
    ],
    "ク": [
        "15 0 Q 30 6 15 20 Q 9 26 1 26 Q 15 14 15 0",
        "16 10 Q 23 11 33 7 Q 39 6 43 12 Q 39 18 38 24 40 25 36 27 Q 28 43 4 45 "
        "Q 28 32 32 15 Q 19 20 16 15",
    ],
    "ジ": [
        "6 4 Q 17 2 22 12 17 16 Q 13 10 6 4",
        "1 17 Q 17 17 17 26 10 27 Q 7 21 1 17",
        "3 34 Q 14 40 43 14 Q 37 33 19 40 17 44 14 42 Q 4 47 3 34",
    ] + voiced(28, 4),
    "ッ": [
        "4 16 Q 17 15 14 28 9 29 Q 9 21 4 16",
        "15 12 Q 26 10 25 24 20 25 Q 21 20 15 12",
        "33 12 Q 45 13 38 25 Q 30 43 12 44 Q 31 32 33 12",
    ],
    "新": [
        dot(8, 0, .96), h(2, 23, 9, 4.7), dot(4, 12, .91), "16 10 21 12 Q 20 17 12 19",
        h(.4, 24, 21, 4.4), h(1, 23, 29, 4.3), v(12, 21, 46, 5.3),
        "8 28 12 30 Q 7 41 0 42", "14 30 Q 21 30 21 37 18 38",
        "38 0 Q 49 6 28 10 25 7 Q 36 3 38 0",
        "23 6 Q 31 5 30 14 30 24 Q 29 41 17 45 Q 26 33 24 16 22 13 25 12",
        h(26, 46, 18, 5.2, 1.7), v(38, 17, 46, 6.1),
    ],
    "始": [
        "1 14 Q 10 16 18 12 20 17 Q 10 20 5 20 Q 1 20 1 14",
        "10 0 Q 18 0 15 7 9 26 Q 24 32 20 41 Q 13 34 3 29 Q 11 9 10 0",
        "16 12 Q 23 12 21 21 Q 18 40 1 45 Q 15 34 16 12",
        "30 0 Q 41 3 27 16 40 14 41 18 Q 33 18 24 22 20 16 Q 26 14 30 0",
        "34 7 Q 45 11 45 21 40 22 Q 39 15 34 7",
    ] + box(22, 24, 44, 44, 5.7),
    "設": [
        h(4, 18, 4, 4, .3), h(0, 21, 11, 4.6, .9),
        "3 16 Q 6 17 13 15 Q 18 14 19 19 Q 15 18 11 19 Q 3 21 3 16", h(4, 18, 24, 4, .6),
    ] + box(3, 28, 19, 44, 4.6) + [
        "23 2 Q 30 4 35 1 40 4 Q 37 18 44 9 Q 48 19 38 18 Q 32 18 34 7 30 8 Q 29 17 19 19 Q 25 12 23 2",
        "20 21 Q 27 22 37 19 43 22 Q 35 42 16 45 Q 31 35 35 25 Q 19 30 20 21",
        "22 26 Q 27 26 29 30 Q 36 37 46 38 41 45 Q 29 41 22 26",
    ],
    "定": [
        dot(19, 0, 1.08), "5 4 Q 13 11 5 19 1 16 Q 5 10 5 4",
        "6 7 Q 12 9 37 5 Q 43 5 45 10 38 17 36 11 Q 9 15 6 12",
        h(8, 38, 19, 5.4, 1.45), v(24, 18, 40, 6.8), h(23, 40, 28, 5, 1.3),
        "10 23 Q 20 25 14 35 Q 10 43 0 46 Q 9 36 10 23",
        "12 32 Q 16 31 20 34 Q 27 40 46 37 41 45 Q 19 45 12 32",
    ],
    "終": [
        "9 0 Q 19 1 7 13 13 17 10 21 1 13 Q 7 7 9 0",
        "17 7 Q 25 12 8 24 18 22 19 26 3 30 0 24 Q 9 20 17 7",
        "15 18 Q 23 21 22 28 18 29", v(12, 25, 46, 5.3),
        "4 31 Q 11 33 1 43", "16 31 Q 23 31 21 40 18 40",
        "28 0 Q 40 1 22 17 19 16 Q 27 8 28 0", "27 6 39 3 44 7 Q 36 23 20 28 19 26 Q 34 15 35 9 26 11",
        "25 11 29 10 Q 35 17 46 20 42 26 Q 28 19 25 11",
        "27 26 Q 36 24 39 31 36 33 Q 33 30 27 26", "22 34 Q 40 34 43 43 39 46 Q 30 39 22 34",
    ],
    "了": [
        "1 2 Q 8 6 33 1 Q 40 0 44 6 Q 39 14 25 21 22 17 Q 28 12 31 8 Q 17 10 10 12 Q 2 12 1 2",
        "15 15 Q 27 13 27 24 27 36 Q 26 47 16 45 9 37 Q 23 42 19 29 17 26 19 24 Q 19 18 15 15",
    ],
    "ィ": [
        "31 10 Q 43 15 30 23 Q 19 33 5 31 Q 24 23 29 15 27 14 30 14",
        "21 24 28 20 Q 26 30 29 39 25 46 Q 19 43 21 35 19 33 21 31",
    ],
    "ウ": [
        "16 0 Q 30 1 26 13 18 14 Q 21 6 16 0",
        "2 9 Q 11 11 36 7 44 12 Q 37 42 9 45 Q 29 34 33 16 Q 22 19 6 17",
        "2 9 Q 13 10 12 19 11 26 7 28 Q 4 25 5 20",
    ],
    "グ": [
        "14 0 Q 27 4 17 17 Q 8 26 0 26 Q 13 14 14 0",
        "17 11 Q 23 12 29 11 37 16 35 21 37 23 34 24 Q 28 42 3 46 Q 24 35 29 18 14 19",
    ] + voiced(29, 4),
    "サ": [
        "1 12 Q 9 15 31 12 Q 43 10 46 18 Q 29 16 15 20 Q 1 22 1 12",
        "7 3 Q 16 2 16 11 Q 14 23 17 26 12 31 Q 8 28 9 17 Q 11 8 7 3",
        "24 0 Q 37 2 34 12 33 21 35 23 32 24 Q 30 42 9 46 Q 26 35 26 19 Q 29 8 24 0",
    ],
    "タ": [
        "15 0 Q 28 4 16 16 Q 9 24 0 25 Q 12 13 15 0",
        "17 8 Q 25 9 36 5 43 10 Q 33 42 3 46 Q 24 33 32 14 Q 18 18 15 14",
        "11 19 Q 20 18 34 27 39 34 34 38 Q 24 27 11 19",
    ],
    "ネ": [
        "13 0 Q 26 -1 31 7 24 11 Q 21 6 13 0",
        "4 10 Q 12 12 35 8 41 13 Q 26 32 1 33 Q 17 26 28 16 13 19 Q 5 19 4 10",
        "19 24 27 21 26 33 28 39 24 46 Q 18 44 19 35 17 32 20 31",
        "28 22 Q 43 23 45 32 40 35 Q 35 29 28 22",
    ],
    "バ": [
        "10 7 Q 22 9 18 19 16 24 18 26 14 27 Q 10 39 0 43 Q 13 24 10 7",
        "23 8 Q 32 6 41 31 45 39 37 43 Q 32 25 23 8",
    ] + voiced(30, 4),
    "フ": ["2 5 Q 9 9 36 3 44 10 Q 38 17 37 24 39 26 35 27 Q 25 44 5 45 "
           "Q 27 32 32 12 Q 24 12 14 15 Q 2 16 2 5"],
    "ポ": [
        "2 12 Q 9 15 29 11 36 18 Q 29 16 12 20 Q 3 21 2 12",
        "15 1 Q 29 1 26 12 25 23 27 35 Q 28 47 17 45 11 37 Q 21 41 19 30 17 27 19 25 Q 20 5 15 1",
        "9 22 Q 15 21 15 26 Q 9 38 0 39 Q 8 29 9 22",
        "30 22 Q 40 22 45 36 38 39 Q 35 27 30 22", ring,
    ],
    "ラ": [
        "6 2 Q 11 3 29 1 Q 37 0 39 7 Q 31 6 16 10 Q 8 11 6 2",
        "1 14 Q 11 17 37 12 44 17 Q 39 23 38 28 35 29 Q 26 44 5 45 "
        "Q 26 34 32 21 Q 23 21 14 23 Q 3 25 1 14",
    ],
    "ン": [
        "4 3 Q 18 4 22 14 15 19 Q 10 9 4 3",
        "3 33 Q 11 38 26 26 Q 38 16 44 6 Q 42 27 21 38 20 42 17 40 Q 4 48 3 33",
    ],
    "作": [
        "12 0 Q 22 2 13 13 Q 6 23 0 25 Q 11 10 12 0", v(10, 15, 46, 6.6),
        "24 0 Q 34 2 25 13 Q 19 22 14 22 Q 22 11 24 0", h(23, 46, 11, 5.6),
        v(29, 10, 46, 6.5), h(28, 44, 22, 5.1), h(28, 44, 33, 5.5),
    ],
    "意": [
        dot(19, 0, .8), h(5, 41, 6, 3.8, .5), dot(11, 7, .9),
        "31 6 36 8 Q 34 13 26 13", h(1, 45, 14, 4.3, .5),
        "7 17 38 17 36 20 13 20 13 33 9 33 Q 10 23 7 17",
        "32 18 39 17 38 32 33 33", h(11, 36, 25, 3.4, .6), h(10, 36, 31, 3.5, .7),
        "7 34 Q 10 42 1 45 0 41", "12 34 Q 18 33 17 39 Q 23 44 33 36 Q 36 47 17 45 Q 11 45 12 34",
        dot(21, 33, .8), "34 34 Q 43 34 45 42 40 44",
    ],
    "成": [
        "4 7 Q 17 8 7 36 Q 5 42 0 46 Q 6 29 4 7",
        h(6, 45, 11, 5.8, 1.7),
        "8 19 21 17 Q 24 38 16 38 10 34 Q 17 34 16 23 8 24",
        "22 0 28 1 Q 28 26 39 37 44 28 Q 47 43 41 46 Q 25 42 22 0",
        "35 15 42 18 Q 34 38 15 46 Q 31 31 35 15", dot(32, 0, .94),
    ],
    "操": [
        h(0, 15, 13, 4.9), "4 1 Q 13 0 10 13 11 40 Q 11 49 1 41 6 40 6 11",
        "0 26 Q 9 25 16 20 Q 11 29 1 32",
        "21 1 39 1 38 11 21 11 21 1 26 4 26 8 34 8 34 4 26 4",
        "16 13 29 13 28 23 16 23 16 13 20 16 20 20 25 20 25 16 20 16",
        "31 13 44 12 44 23 31 23 31 13 35 16 35 20 40 20 40 16 35 16",
        h(13, 46, 29, 4.9, .8), v(30, 23, 46, 5.5),
        "25 29 30 31 Q 23 41 11 44", "31 31 35 29 Q 40 36 46 37 43 44",
    ],
    "検": [
        h(0, 16, 13, 5.3), v(9, 1, 46, 5.2), "6 14 10 18 Q 6 30 0 35",
        "10 18 Q 17 19 16 26 13 27", "28 0 34 2 Q 25 14 14 16 Q 24 9 28 0",
        "30 5 32 1 Q 39 9 46 10 43 16 Q 38 15 30 5", h(20, 40, 15, 4.2, .8),
        "17 19 43 19 42 31 18 32 17 19 22 23 22 28 37 27 37 22 22 23",
        "27 14 33 14 32 28 Q 31 42 12 46 Q 31 35 27 14",
        "29 33 34 30 Q 37 37 46 40 42 46 Q 34 43 29 33",
    ],
    "注": [
        "4 1 Q 15 1 17 8 13 12", "0 14 Q 12 14 14 21 9 23",
        "2 38 Q 9 35 15 24 Q 14 37 7 46", "20 0 Q 32 -1 34 8 29 11",
        h(15, 45, 14, 5.9), v(29, 13, 43, 6.6), h(17, 42, 27, 5.6), h(12, 46, 42, 6.5, 1.6),
    ],
    "索": [
        h(5, 41, 6, 4.7, .8), v(23, 0, 14, 5.5),
        "3 11 43 10 Q 46 13 41 21 38 20 38 14 9 15 6 22 1 21",
        "20 13 26 16 17 22 22 26 18 28 9 22", "30 16 37 19 20 28 36 27 38 31 "
        "Q 16 33 4 33 3 28 11 28 Q 21 25 30 16",
        "32 23 Q 41 23 45 32 40 35", "20 30 26 30 26 42 Q 25 49 15 42 20 41",
        "13 34 18 37 Q 12 44 1 45", "30 35 Q 41 35 44 43 39 45",
    ],
}


def midpoint(a, b):
    return (a[0]+b[0])/2, (a[1]+b[1])/2


def subdivide(a, b, c):
    # Short quadratic sections let the bend follow the stroke, not just its ends.
    if max(math.dist(a, b), math.dist(b, c)) <= 3.7:
        yield b, c
    else:
        left, right = midpoint(a, b), midpoint(b, c)
        mid = midpoint(left, right)
        yield from subdivide(a, left, mid)
        yield from subdivide(mid, right, c)


def line(a, c):
    if math.dist(a, c) > 6:
        yield from subdivide(a, midpoint(a, c), c)
    else:
        yield None, c


def contour(stroke):
    tokens = iter(stroke.split())
    start = a = float(next(tokens)), float(next(tokens))
    for token in tokens:
        if token == "Q":
            b = float(next(tokens)), float(next(tokens))
            c = float(next(tokens)), float(next(tokens))
            yield from subdivide(a, b, c)
        else:
            c = float(token), float(next(tokens))
            yield from line(a, c)
        a = c
    yield from line(a, start)


def shape(char, point):
    # A fixed phase per glyph, with less movement in dense kanji.
    x, y = point
    seed = ord(char) % 47
    dense = char in "始設新終定作意成操検注索"
    k = .51 if dense else 1
    u = 23 + (x-23)*.992 + k*(.043*(21-y) + .98*math.sin(.285*y+seed*.7+.033*x)
                                + .42*math.sin(x*.59+y*.31+seed))
    v = 23.35 + (y-23)*(1.056 if dense else 1.077) + k*(
        .84*math.cos(.306*x+seed*.55+.057*y) + .38*math.sin(.45*y-.52*x+seed*.3))
    if char in "ドジプグバポ" and y < 14 and x > 26:
        u, v = x-.2, y*1.05-1
    return round(max(.05, min(45.95, u)), 3), round(max(-1.8, min(48.25, v)), 3)


def draw(char, project):
    outline = TTGlyphPen(None)
    for stroke in strokes[char]:
        segments = list(contour(stroke))
        ends = [end for _, end in segments]
        # All strokes wind the same way so intersections stay filled.
        winding = sum(x*v - y*u for (x, y), (u, v) in zip(ends, ends[1:]+ends[:1]))
        pen = ReverseContourPen(outline) if winding < 0 else outline
        pen.moveTo(project(*shape(char, ends[-1])))
        for control, end in segments:
            target = project(*shape(char, end))
            if control:
                pen.qCurveTo(project(*shape(char, control)), target)
            else:
                pen.lineTo(target)
        pen.closePath()
    glyph = outline.glyph()
    glyph.flags[0] |= flagOverlapSimple  # Strokes intentionally intersect.
    return glyph


def add_menu_glyphs(font, generated):
    # Keep the 42px fallback advance plus Menu's five pixels of tracking.
    # Centre the taller Kiba strokes two pixels higher than the Noto baseline
    # so that their lower tips fit the 50px button, including during clicks.
    unit = font["head"].unitsPerEm / 50
    scale = 42 * unit / 1000

    def project(x, y):
        # Keep the original 1000-unit Kiba design grid.
        return round(round(x*21.74) * scale), round(round(858-y*22.85) * scale + 5*unit)

    for char in strokes:
        name = f"kiba{ord(char):04X}"
        glyph = draw(char, project)
        glyph.recalcBounds(font["glyf"])
        if not (0 <= glyph.xMin < glyph.xMax <= 42*unit and
                -6*unit <= glyph.yMin < glyph.yMax <= 44*unit):
            raise ValueError(f"{char} exceeds the restored Menu cell")
        font["glyf"][name] = glyph
        font["hmtx"].metrics[name] = (round(47*unit), 0)
        generated[ord(char)] = name
