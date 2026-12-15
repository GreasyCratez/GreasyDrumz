"""bent_spec.py - GreasyDrumz BENT page. A voice board after a circuit bender got into the pattern RAM.

Copper mask, a raccoon at a crate-drum in the pour, REV GC-80.

Q-Links in columns: left Wobble, Crush, Ring, Slip; right Dirt, Echo, Route, Bend.
The layout is registered here so bent_board.py stays the shared file.
"""

import bent_board as bb

bb.MASKS.setdefault("copper", dict(sub=(42, 24, 14), pour=(128, 74, 40), hi=(156, 98, 54), hi2=(184, 124, 74),
                                   hatch=(148, 90, 48), panel=(18, 12, 8), line=(245, 224, 196),
                                   dim=(214, 186, 156), edge=(14, 8, 6), bevel=(168, 104, 58)))

_mascot_mask = bb.mascot_mask


def _raccoon(kind, x, y, s=1.0):
    """A raccoon on its haunches, mask across the eyes, striped tail, a little drum and two sticks."""
    if kind != "raccoon drummer":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    extras, dots = [], []

    def T(px, py):
        return (x + px * s, y + py * s)

    def ell(cx, cy, rx, ry, fill=255):
        ax, ay = T(cx, cy)
        bb._ell(d, ax, ay, rx * s, ry * s, fill)

    def poly(points, fill=255):
        d.polygon(bb.pts([T(*q) for q in points]), fill=fill)

    ell(96, 128, 40, 32)                               # body
    ell(58, 78, 30, 26)                                # head
    poly([(40, 62), (28, 28), (54, 52)])               # ears
    poly([(78, 58), (96, 24), (90, 58)])
    ell(58, 80, 22, 9, 0)                              # the eye mask, a hole in the copper
    ell(48, 80, 4, 4)
    ell(68, 80, 4, 4)
    ell(58, 96, 7, 4)                                  # snout
    poly([(118, 112), (188, 138), (196, 118), (140, 96)])   # tail
    poly([(150, 112), (190, 122), (188, 128), (148, 120)], 0)
    poly([(146, 124), (186, 136), (184, 142), (144, 132)], 0)
    ell(96, 162, 26, 11)                               # drum
    ell(96, 158, 18, 6, 0)
    ell(96, 158, 14, 4)
    poly([(24, 48), (78, 150), (90, 144), (36, 42)])   # sticks, kept thick so they survive the pour
    poly([(168, 46), (112, 148), (124, 154), (180, 52)])
    dots.append((T(48, 80)[0], T(48, 80)[1], 2.0 * s))
    dots.append((T(68, 80)[0], T(68, 80)[1], 2.0 * s))
    return m, extras, dots


bb.mascot_mask = _raccoon

COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


U1 = (620, 118)     # kick VCO
Y1 = (820, 108)     # clock
U2 = (560, 270)     # noise
U3 = (800, 250)     # metal divider
U4 = (600, 440)     # pattern RAM
U5 = (820, 430)     # VCA


def parts(d, lyr):
    _ = lyr
    bb.dip(d, U1[0], U1[1], 14, 120, 40, ["VCO", "BODY"], print_size=13)
    bb.silk_text(d, (U1[0] - 78, U1[1] + 8), "U1", 13)
    bb.crystal(d, Y1[0], Y1[1], "16.000")
    bb.silk_text(d, (Y1[0] - 8, Y1[1] + 22), "Y1", 12)
    bb.dip(d, U2[0], U2[1], 8, 90, 36, ["NOISE"], print_size=13)
    bb.silk_text(d, (U2[0] - 64, U2[1] + 6), "U2", 13)
    bb.dip(d, U3[0], U3[1], 16, 130, 40, ["METAL", "DIV"], print_size=12)
    bb.silk_text(d, (U3[0] - 80, U3[1] + 8), "U3", 13)
    bb.dip(d, U4[0], U4[1], 28, 160, 48, ["SRAM", "16x8"], print_size=12)
    bb.silk_text(d, (U4[0] - 96, U4[1] + 10), "U4", 13)
    bb.dip(d, U5[0], U5[1], 16, 110, 40, ["VCA"], print_size=13)
    bb.silk_text(d, (U5[0] + 70, U5[1] + 8), "U5", 13)
    bb.film_box(d, 640, 200, 36, 16, "1n")
    bb.electrolytic(d, 820, 200, 11, "47u")
    bb.led(d, 860, 150, 7, (230, 150, 60))
    bb.silk_text(d, (872, 150), "CLK", 11, anchor="lm")


SPEC = dict(
    mask="copper",
    title="DRUMZ",
    rev="REV GC-80",
    mascot=("raccoon drummer", 348, 188, 0.92),
    seed=80,
    top=[
        dict(kind="knob", param="Wobble", name="Wobble", pad_dx=LPAD, to=(U1[0] - 40, U1[1] - 16),
             path=bb.route_hv(lpad(0), (U1[0] - 40, U1[1] - 16))),
        dict(kind="knob", param="Crush", name="Crush", pad_dx=LPAD, to=(U5[0] - 50, U5[1] - 10),
             path=bb.route_hv(lpad(1), (U5[0] - 50, U5[1] - 10))),
        dict(kind="knob", param="Ring", name="Ring", pad_dx=LPAD, to=(U3[0] - 60, U3[1]),
             path=bb.route_hv(lpad(2), (U3[0] - 60, U3[1]))),
        dict(kind="knob", param="Slip", name="Slip", pad_dx=LPAD, to=(U4[0] - 70, U4[1] - 8),
             path=bb.route_hv(lpad(3), (U4[0] - 70, U4[1] - 8))),
    ],
    bottom=[
        dict(kind="knob", param="Dirt", name="Dirt", pad_dx=RPAD, to=(U2[0] + 50, U2[1] - 16),
             path=bb.route_hv(rpad(0), (U2[0] + 50, U2[1] - 16))),
        dict(kind="knob", param="Echo", name="Echo", pad_dx=RPAD, to=(U4[0] + 70, U4[1] - 20),
             path=bb.route_hv(rpad(1), (U4[0] + 70, U4[1] - 20))),
        dict(kind="seg", param="Route", name="Route", options=["Stock", "Cross", "Feed"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(Y1[0] - 20, Y1[1]), (U1[0] + 50, U1[1])],
        [(U1[0], U1[1] + 24), (U2[0], U2[1] - 22)],
        [(U2[0] + 46, U2[1]), (U3[0] - 66, U3[1])],
        [(U4[0], U4[1] - 26), (U3[0], U3[1] + 24)],
        [(U4[0] + 80, U4[1]), (U5[0] - 56, U5[1])],
        [(U5[0], U5[1] - 22), (U3[0] + 40, U3[1] + 22)],
    ],
    parts=parts,
    tape=[(430, 360, 90, 22, -6, 75)],
    wires=[
        ((U1[0] - 20, U1[1] + 18), (430, 200), (430, 250), (U2[0] - 20, U2[1] - 16), (80, 200, 90)),
        ((U3[0] + 40, U3[1] + 18), (800, 360), (700, 400), (U4[0] + 40, U4[1] - 20), (240, 180, 60)),
    ],
    leads=[((Y1[0] + 20, Y1[1] + 8), (U4[0] + 20, U4[1] - 24), 40, 140, (220, 50, 40), 40)],
    glue=[(640, 200, 16, 8)],
    kapton=[(760, 400, 40, 14, 8, 12)],
    sticker=(860, 500),
    notes=[
        (500, 70, "pitch wanders", 18, -2),
        (700, 200, "lose the bits", 18, 2),
        (480, 360, "ring the snare", 17, -2),
        (700, 520, "slip the clock", 18, 2),
        (860, 70, "dust in the hit", 17, -3),
        (900, 200, "slap it", 18, 2),
        (880, 540, "flip it", 20, -4),
    ],
    arrows=[],
    skulls=[(900, 90, 9)],
    stars=[(520, 78)],
    tag=(800, 330),
    legend=(430, 568),
    mark_w=100,
)
SPEC["notes"] = [n for n in SPEC["notes"] if n[2]]

PRODUCT = "GreasyDrumz"
TABS = ["LOW", "HIGH", "GRID", "BODY", "EDGE", "BENT"]
ACTIVE = 5
DEMO = {"Wobble": (0.35, "35 %"), "Crush": (0.2, "20 %"), "Ring": (0.45, "45 %"), "Slip": (0.3, "30 %"),
        "Dirt": (0.25, "25 %"), "Echo": (0.4, "40 %"), "Route": (1, ""), "Bend": (1, "")}
