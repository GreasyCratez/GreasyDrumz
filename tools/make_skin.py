#!/usr/bin/env python3
"""GreasyDrumz skin. Six voice editors, kit mixer, output, step grid and copper bend board.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

Q-Links run in columns, top to bottom. The grid's step keys are touch only; the four pattern macros
are the one Q-Link column on that page. BENT is the shared circuit board (GC-80).
"""
import json
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(SDK, "tools"))

import bent_spec  # noqa: E402  registers the column board and the raccoon before any bent_board call
import bent_board  # noqa: E402
from encoder_art import draw_encoder
import gc_mark  # noqa: E402
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action,  # noqa: E402
                    knob_filmstrip_data, button_data, knob_overlay_data, menu_overlay_data, overlay_component)

W, H = 1280, 628
KNOB = 72
FRAMES = 61
SWEEP_START = 135.0
SWEEP = 270.0

INK = (22, 25, 29)
BAY = (41, 44, 48)
BAY_EDGE = (75, 79, 82)
BONE = (239, 237, 227)
MUTED = (179, 185, 184)
AMBER = (235, 155, 100)
LANE = {"kick": (234, 134, 117), "snare": (226, 173, 120), "clap": (216, 191, 109),
        "hat": (117, 185, 204), "open": (138, 208, 216), "tom": (135, 196, 165),
        "ride": (184, 167, 207), "accent": (215, 122, 132), "bone": (213, 211, 193)}
MODULE = {"model": (220, 160, 121), "strike": (219, 189, 117),
          "wave": (126, 192, 174), "grain": (136, 173, 211)}
MARGIN, GAP = 14, 8
BAY_W = (W - 2 * MARGIN - 3 * GAP) // 4
BAY_X = [MARGIN + i * (BAY_W + GAP) for i in range(4)]
BAY_Y, BAY_H = 76, 542
CELL0, PITCH = BAY_Y + 41, 120
FONTS = os.path.join(HERE, "fonts")
FONT_NAME = "Titillium Web"
PARTS = [
    ("Kick", "C", ["Snap", "Drop", "Click"]),
    ("Snare", "D", ["Snap", "Body", "Noise"]),
    ("Clap", "E", ["Spread", "Band", "Tail"]),
    ("Hat", "F / G", ["Metal", "Open", "Chick"]),
    ("Tom", "A", ["Bend", "Attack", "Colour"]),
    ("Ride", "B", ["Wash", "Bell", "Size"]),
]
PAGES = []
for part, note, strike in PARTS:
    groups = [("model", ["Tune", "Decay", "Tone", "Pan Trim"]), ("strike", strike + ["Model"]),
              ("wave", ["Wave Shape", "Wave Pitch", "Wave Decay", "Wave Mix"]),
              ("grain", ["Alloy", "Grain Colour", "Grain Decay", "Texture Mix"])]
    PAGES.append((part.upper(), note, [(kind, [part + " " + par for par in pars]) for kind, pars in groups]))
PAGES.append(("MIX", "Kit output", [
    ("model", ["Level", "Drive", "Comp", "Room"]), ("strike", ["Punch", "Glue", "Width", "Tilt"]),
    ("wave", ["Human", "Flam", "Drift", "Choke"]), ("grain", ["Key", "Vel", "Pump", "Lim"])]))
KIT_COLUMNS = [
    ["Kick Level", "Kick Tune", "Snare Level", "Snare Tune"],
    ["Clap Level", "Clap Tune", "Hat Level", "Hat Tune"],
    ["Tom Level", "Tom Tune", "Ride Level", "Ride Tune"],
    ["Level", "Drive", "Comp", "Room"],
]
FADER_W, FADER_H = 264, 34
BIPOLAR = {"Key", "Tilt", "Swing"} | {p + " " + s for p, _, _ in PARTS for s in ("Tune", "Wave Pitch", "Pan Trim", "Atk Gain", "Sus Gain")}


GRID_LANES = [
    ("kick", "KICK", "Kick"),
    ("snare", "SNARE", "Snare"),
    ("clap", "CLAP", "Clap"),
    ("hat", "HAT", "Hat"),
    ("open", "OPEN", "Open"),
    ("tom", "TOM", "Tom"),
    ("ride", "RIDE", "Ride"),
    ("accent", "ACCENT", "Accent"),
]


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def argb(rgb, a=255):
    return "%02x%02x%02x%02x" % (a, rgb[0], rgb[1], rgb[2])


def tracked(d, xy, text, fnt, fill, track=1.4, anchor="mm"):
    widths = [d.textlength(ch, font=fnt) for ch in text]
    total = sum(widths) + track * (len(text) - 1)
    x, y = xy
    if anchor[0] == "m":
        x -= total / 2
    elif anchor[0] == "r":
        x -= total
    for ch, wch in zip(text, widths):
        d.text((x, y), ch, font=fnt, fill=fill, anchor="lm")
        x += wch + track


def chassis(title):
    im = Image.new("RGB", (W, H), INK)
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, W, 65), fill=(34, 37, 41))
    d.line((0, 65, W, 65), fill=(85, 88, 89))
    gc_mark.stamp(im, 20, 11, 116, BONE)
    d.text((145, 34), "DRUMZ", font=font("Barlow-BlackItalic.ttf", 28), fill=BONE, anchor="lm")
    d.line((247, 12, 247, 54), fill=BAY_EDGE)
    d.text((268, 32), title, font=font("BarlowSemiCondensed-SemiBold.ttf", 35), fill=BONE, anchor="lm")
    # Printed key map. The coloured stripe marks the editor and matches the grid lane.
    for i, (part, note, _) in enumerate(PARTS):
        x = 660 + i * 101
        colour = LANE[part.lower()]
        selected = title.upper() == part.upper()
        d.line((x, 50, x + 88, 50), fill=colour if selected else BAY_EDGE, width=4 if selected else 1)
        d.text((x, 21), part.upper(), font=font("BarlowSemiCondensed-SemiBold.ttf", 16),
               fill=colour if selected else MUTED, anchor="lm")
        d.text((x, 39), note, font=font("BarlowSemiCondensed-Medium.ttf", 14), fill=colour, anchor="lm")
    return im

def dial_art(t, role, colour, bipolar, hero):
    # The orbital trace responds to the dial. It illustrates its setting, not an audio scope.
    size = 300 if hero else 144
    im = Image.new("RGBA", (size, size))
    d = ImageDraw.Draw(im)
    c = size / 2
    def disk(rad, fill, outline=None):
        d.ellipse((c-rad,c-rad,c+rad,c+rad), fill=fill, outline=outline)
    if hero:
        disk(c-1, (26,29,32), (73,77,79))
        for rad in (c*.64,c*.79,c*.93):
            disk(rad, None, (57,62,65))
        points = []
        lobes = {"model": 4, "strike": 13, "wave": 7, "grain": 23}.get(role, 5)
        for i in range(361):
            a = math.radians(i)
            ripple = math.sin(lobes*a + 0.8*math.sin(3*a)) * (.03 + .095*t)
            ripple += math.sin((lobes+4)*a) * t*.037
            r = c*(.775 + ripple)
            points.append((c+math.cos(a)*r,c+math.sin(a)*r))
        d.line(points, fill=colour, width=3)
        for i in range(60):
            a=math.tau*i/60
            r=c*(.90 if i%5==0 else .94)
            d.line((c+math.cos(a)*r,c+math.sin(a)*r,c+math.cos(a)*c*.97,c+math.sin(a)*c*.97),
                   fill=(114,122,124),width=2)
    outer = c*(.57 if hero else .96)
    disk(outer,(21,23,25),(98,100,96))
    r=outer*.89
    box=(c-r,c-r,c+r,c+r)
    d.arc(box,135,405,fill=(63,67,69),width=5)
    ang=135+270*t
    start=270 if bipolar else 135
    if abs(ang-start)>1:
        d.arc(box,min(start,ang),max(start,ang),fill=colour,width=6)
    draw_encoder(im, c, outer, math.radians(ang), colour, hero)
    width=154 if hero else KNOB
    return im.resize((width,width),Image.Resampling.LANCZOS)


def knob_strip(colour, bipolar, role="", hero=False):
    side = 154 if hero else KNOB
    strip = Image.new("RGBA", (side, side * FRAMES))
    for frame in range(FRAMES):
        strip.paste(dial_art(frame/(FRAMES-1), role, colour, bipolar, hero), (0,frame*side))
    return strip


def step_key(on, colour, w, h):
    s = 3
    im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if on:
        d.rounded_rectangle([1, 1, w * s - 2, h * s - 2], radius=7 * s, fill=colour + (255,))
        d.rounded_rectangle([s * 3, s * 2, w * s - s * 3, int(h * s * 0.46)], radius=4 * s, fill=tuple(min(255, v+20) for v in colour)+(255,))
    else:
        d.rounded_rectangle([1, 1, w * s - 2, h * s - 2], radius=7 * s, fill=(26, 24, 22, 255), outline=(52, 46, 40, 255), width=s)
        d.line([(s * 5, s * 3), (w * s - s * 5, s * 3)], fill=(255, 255, 255, 28), width=s)
    return im.resize((w, h), Image.LANCZOS)


def segment(text, on, colour, w, h):
    s = 3
    im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    fill = colour if on else (34, 30, 26)
    ink = (18, 14, 10) if on else (176, 166, 152)
    d.rounded_rectangle([1, 1, w * s - 2, h * s - 2], radius=5 * s, fill=fill + (255,))
    fnt = font("BarlowSemiCondensed-SemiBold.ttf", 13 * s if len(text) < 7 else 11 * s)
    d.text((w * s / 2, h * s / 2), text.upper(), font=fnt, fill=ink + (255,), anchor="mm")
    return im.resize((w, h), Image.LANCZOS)


def lamp(on, colour, size=64):
    s = 3
    S = size * s
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([2, 2, S - 3, S - 3], radius=S * 0.18, fill=(28, 25, 22, 255), outline=(70, 62, 52, 255), width=s)
    c = S / 2
    r = S * 0.22
    col = colour if on else (48, 28, 22)
    if on:
        glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(glow).ellipse([c - r * 2.2, c - r * 2.2, c + r * 2.2, c + r * 2.2], fill=colour + (90,))
        im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(s * 3)))
        d = ImageDraw.Draw(im)
    d.ellipse([c - r, c - r, c + r, c + r], fill=col + (255,), outline=(20, 14, 10, 255), width=s)
    d.ellipse([c - r * 0.45, c - r * 0.55, c - r * 0.05, c - r * 0.15], fill=(255, 255, 255, 160 if on else 40))
    return im.resize((size, size), Image.LANCZOS)


def load_params(path):
    data = json.load(open(path, encoding="utf-8"))
    table = {}
    for p in data["params"]:
        table[p["name"]] = p
    return table


def bay_page(name, subtitle, columns):
    im = chassis(name.title() if name != "MIX" else subtitle)
    d = ImageDraw.Draw(im)
    titles = ["DRUM BODY", "EXCITER", "WAVE / FM", "GRAIN"] if name != "MIX" else ["MASTER", "BUS SHAPE", "FEEL", "OUTPUT"]
    label_font = font("BarlowSemiCondensed-SemiBold.ttf", 22)
    widgets = []
    for col, (role, params) in enumerate(columns):
        x = BAY_X[col]
        colour = MODULE[role]
        d.rectangle((x,BAY_Y,x+BAY_W-1,616),fill=BAY,outline=BAY_EDGE)
        d.rectangle((x+1,BAY_Y+1,x+BAY_W-2,BAY_Y+51),fill=(48,52,55))
        d.rectangle((x+1,BAY_Y+1,x+BAY_W-2,BAY_Y+4),fill=colour)
        tracked(d,(x+16,BAY_Y+28),titles[col],font("BarlowSemiCondensed-SemiBold.ttf",22),colour,1.9,"lm")
        for row, param in enumerate(params):
            label = param if name == "MIX" else param.split(" ",1)[1]
            label = {"Grain Colour":"Colour","Grain Decay":"Decay","Texture Mix":"Grain mix",
                     "Level":("Voice level" if name != "MIX" else "Level"),"Wave Mix":"Wave mix","Wave Shape":"FM shape","Wave Decay":"Decay","Wave Pitch":"Pitch"}.get(label,label)
            if not row:
                d.rectangle((x+1,130,x+BAY_W-2,325),fill=(35,39,42))
                wd = dict(kind="knob", hero=True, size=154, x=x+9, y=150)
                lx, ly = x+174, 201
            else:
                y = 332 + (row-1)*94
                d.line((x+11,y,x+BAY_W-12,y),fill=(66,71,74))
                lx, ly = x+109, y+30
                wd = dict(kind="knob", size=KNOB, x=x+16, y=y+11)
                if param.endswith("Model"):
                    wd = dict(kind="model", cx=x+BAY_W/2, y=y+42, bay=x)
                    lx, ly = x+15,y+21
                if param == "Choke":
                    wd = dict(kind="lamp",x=x+20,y=y+15)
            d.text((lx,ly),label,font=label_font,fill=BONE,anchor="lm")
            widgets.append(dict(**wd,param=param,lane=role,bipolar=param in BIPOLAR,
                                value_x=lx,value_y=ly+28,side_label=True))
    return im, widgets


VOICE_WIDTH = 214
VOICE_X = [14 + i * (VOICE_WIDTH+7) for i in range(4)]
CHANNEL_X = VOICE_X[-1]+VOICE_WIDTH+7
CHANNEL_W = 278
LEVEL_X = CHANNEL_X+CHANNEL_W+7
LEVEL_W, LEVEL_H, LEVEL_FRAMES = 74, 360, 45
FILTER_INK = (157, 188, 201)
SHAPER_INK = (217, 155, 135)


def voice_page(part, columns, table):
    im = chassis(part)
    d = ImageDraw.Draw(im)
    widgets = []
    heading = font("BarlowSemiCondensed-SemiBold.ttf", 20)
    caption = font("BarlowSemiCondensed-SemiBold.ttf", 19)
    def panel(x, width, top, bottom, label, colour):
        d.rectangle((x, top, x+width-1, bottom),fill=BAY,outline=BAY_EDGE)
        d.rectangle((x+1, top+1, x+width-2, top+39),fill=(48,52,55))
        d.line((x+1,top+2,x+width-2,top+2),fill=colour,width=3)
        tracked(d,(x+12,top+23),label,heading,colour,1.3,"lm")

    def dial(param, role, x, y, size, box, value, align="left", bank=None):
        widgets.append(dict(kind="knob",param=param,lane=role,bipolar=param in BIPOLAR,
                            x=x,y=y,size=size,hero=size==154,layout=box,
                            readout=value,align=align,bank=bank))
    def choices(param,role,x,y,bw,bh,per_row,bank=None):
        buttons=[dict(i=i,text=t,x=x+(i%per_row)*(bw+3),y=y+(i//per_row)*(bh+3),w=bw,h=bh)
                 for i,t in enumerate(table[param]["choices"])]
        widgets.append(dict(kind="seg",param=param,lane=role,buttons=buttons,bank=bank))

    short = {"Wave Shape":"FM shape","Wave Pitch":"Pitch","Wave Decay":"Decay","Wave Mix":"Wave mix",
             "Grain Colour":"Colour","Grain Decay":"Decay","Texture Mix":"Grain mix","Pan Trim":"Pan"}
    for col,(role,params) in enumerate(columns):
        x=VOICE_X[col]
        panel(x,VOICE_WIDTH,76,616,["DRUM BODY","EXCITER","WAVE / FM","GRAIN"][col],MODULE[role])
        d.rectangle((x+1,116,x+VOICE_WIDTH-2,321),fill=(35,39,42))
        for row,param in enumerate(params):
            stem=param.split(" ",1)[1]
            label=short.get(stem,stem)
            if row==0:
                d.text((x+12,296),label,font=caption,fill=BONE,anchor="lm")
                dial(param,role,x+30,126,154,(x+5,120,204,198),(x+93,281,105,30),"right",col)
            else:
                y=323+(row-1)*96
                d.line((x+9,y,x+VOICE_WIDTH-10,y),fill=(65,70,72))
                if stem=="Model":
                    d.text((x+12,y+11),label,font=caption,fill=BONE,anchor="lm")
                    choices(param,role,x+9,y+26,96,32,2,col)
                else:
                    d.text((x+87,y+32),label,font=caption,fill=BONE,anchor="lm")
                    dial(param,role,x+8,y+13,KNOB,(x+4,y+6,206,83),(x+87,y+43,117,30),bank=col)

    x=CHANNEL_X
    panel(x,CHANNEL_W,76,326,"FILTER",FILTER_INK)
    choices(part+" Filter","filter",x+10,127,62,39,4)
    for j,stem in enumerate(("Cutoff","Resonance")):
        left=x+7+132*j
        d.text((left+62,271),stem,font=caption,fill=BONE,anchor="mm")
        dial(part+" "+stem,"filter",left+26,181,KNOB,(left,175,125,142),(left,282,125,26),"centre")
    panel(x,CHANNEL_W,332,616,"TRANSIENT",SHAPER_INK)
    for j,(stem,label) in enumerate((("Atk Gain","Attack"),("Sus Gain","Sustain"),("Window","Window"))):
        top=375+j*79
        if j: d.line((x+12,top,x+CHANNEL_W-13,top),fill=(65,70,72))
        d.text((x+101,top+24),label,font=caption,fill=BONE,anchor="lm")
        dial(part+" "+stem,"shaper",x+15,top+3,KNOB,(x+7,top+1,261,77),(x+101,top+35,148,30))

    panel(LEVEL_X,W-14-LEVEL_X,76,616,"LEVEL",LANE[part.lower()])
    centre=(LEVEL_X+W-14)//2
    d.text((centre,151),part.upper(),font=font("BarlowSemiCondensed-SemiBold.ttf",16),fill=MUTED,anchor="mm")
    widgets.append(dict(kind="level",param=part+" Level",x=centre-LEVEL_W//2,y=172,w=LEVEL_W,h=LEVEL_H+46,
                        bank=None))
    return im,widgets


def level_strip(LEVEL_H=LEVEL_H):
    strip=Image.new("RGBA",(LEVEL_W,LEVEL_H*LEVEL_FRAMES))
    for frame in range(LEVEL_FRAMES):
        top=frame*LEVEL_H
        d=ImageDraw.Draw(strip)
        travel=LEVEL_H-38
        c=LEVEL_W//2
        d.rounded_rectangle((c-7,top+11,c+7,top+LEVEL_H-12),radius=6,
                            fill=(12,15,17),outline=(84,88,88))
        for i in range(21):
            y=top+19+round(travel*i/20)
            length=10 if i%5==0 else 5
            d.line((c-12-length,y,c-12,y),fill=(160,165,164))
            d.line((c+12,y,c+12+length,y),fill=(160,165,164))
        cy=top+19+round(travel*(1-frame/(LEVEL_FRAMES-1)))
        d.rounded_rectangle((c-24,cy-12,c+25,cy+15),radius=4,fill=(14,16,17))
        for dy in range(-12,13):
            light=int(164+62*math.cos((dy+7)/19*math.pi))
            d.line((c-22,cy+dy,c+22,cy+dy),fill=(light,light,min(255,light+3)))
        for dy in (-7,-4,5,8):
            d.line((c-19,cy+dy,c+19,cy+dy),fill=(96,99,99))
        d.line((c-21,cy,c+21,cy),fill=(31,34,35),width=3)
    return strip

def fader_strip(colour):
    strip = Image.new("RGBA", (FADER_W, FADER_H*FRAMES))
    for frame in range(FRAMES):
        y = frame*FADER_H
        x = 9 + round((FADER_W-18)*frame/(FRAMES-1))
        d = ImageDraw.Draw(strip)
        d.rounded_rectangle((1,y+7,FADER_W-2,y+27),radius=5,fill=(22,25,28),outline=(79,84,87))
        d.line((9,y+17,x,y+17),fill=colour,width=3)
        d.rounded_rectangle((x-7,y+2,x+7,y+31),radius=3,fill=(180,178,162),outline=(33,36,38))
        d.line((x,y+7,x,y+26),fill=(56,58,55),width=2)
    return strip

def kit_page():
    im = chassis("Kit mixer")
    d = ImageDraw.Draw(im)
    widgets = []
    for col,params in enumerate(KIT_COLUMNS):
        x = BAY_X[col]
        for row,param in enumerate(params):
            group = row//2
            y = BAY_Y + group*272
            part = param.split()[0].lower() if col<3 else "bone"
            if row%2 == 0:
                title = part.title() if col<3 else ("Master" if group==0 else "Dynamics / room")
                d.rectangle((x,y,x+BAY_W-1,y+264),fill=BAY,outline=BAY_EDGE)
                d.rectangle((x+1,y+1,x+BAY_W-2,y+46),fill=(48,52,55))
                d.rectangle((x+1,y+1,x+BAY_W-2,y+4),fill=LANE[part])
                d.text((x+16,y+25),title,font=font("BarlowSemiCondensed-SemiBold.ttf",23),
                       fill=LANE[part],anchor="lm")
            top=y+54+(row%2)*101
            d.text((x+20,top+16),param.split()[-1],font=font("BarlowSemiCondensed-Medium.ttf",21),
                   fill=BONE,anchor="lm")
            widgets.append(dict(kind="fader",param=param,lane=part,x=x+20,y=top,w=FADER_W,h=88))
    return im,widgets

MIX_STRIPS = [(part, part + " Level", part + " Pan Trim") for part, _, _ in PARTS] + [("Master", "Level", "Width")]
MIX_GAP = 7
MIX_SW = (W - 2 * 14 - 6 * MIX_GAP) // 7
MIX_FADER_H = 300


def mixer_page():
    """One strip per drum (pan knob over a level fader) plus the master strip.
    Q-Link banks: drums in pairs, master last; each column reads pan, level, pan, level."""
    im = chassis("Mixer")
    d = ImageDraw.Draw(im)
    widgets = []
    name_font = font("BarlowSemiCondensed-SemiBold.ttf", 23)
    caption = font("BarlowSemiCondensed-SemiBold.ttf", 17)
    for i, (part, level, pan) in enumerate(MIX_STRIPS):
        x = 14 + i * (MIX_SW + MIX_GAP)
        lane = part.lower() if part != "Master" else "bone"
        colour = LANE[lane]
        bank = min(i // 2, 3)
        if part == "Master":
            d.rectangle((x - 4, 76, x - 3, 616), fill=BAY_EDGE)
        d.rectangle((x, 76, x + MIX_SW - 1, 616), fill=BAY, outline=BAY_EDGE)
        d.rectangle((x + 1, 77, x + MIX_SW - 2, 116), fill=(48, 52, 55))
        d.line((x + 1, 78, x + MIX_SW - 2, 78), fill=colour, width=3)
        tracked(d, (x + MIX_SW / 2, 98), part.upper(), name_font, colour, 1.6, "mm")
        cx = x + MIX_SW // 2
        d.text((cx, 128), "WIDTH" if part == "Master" else "PAN", font=caption, fill=MUTED, anchor="mm")
        widgets.append(dict(kind="knob", param=pan, lane=lane, bipolar=pan in BIPOLAR, x=cx - KNOB // 2, y=140,
                            size=KNOB, hero=False, layout=(x + 4, 136, MIX_SW - 8, 112),
                            readout=(x + 4, 216, MIX_SW - 8, 28), align="centre", bank=bank))
        d.line((x + 10, 254, x + MIX_SW - 11, 254), fill=(65, 70, 72))
        d.text((cx, 270), "LEVEL", font=caption, fill=MUTED, anchor="mm")
        widgets.append(dict(kind="mixlevel", param=level, lane=lane, x=cx - LEVEL_W // 2, y=284,
                            w=LEVEL_W, h=MIX_FADER_H + 34, bank=bank))
    return im, widgets


def place_models(widgets, table):
    """Turn a model placeholder into four segment buttons, sized to the bay."""
    out = []
    for wd in widgets:
        if wd["kind"] != "model":
            out.append(wd)
            continue
        opts = table[wd["param"]]["choices"]
        n = len(opts)
        gap = 5
        bw = 66
        total = n * bw + (n - 1) * gap
        x0 = int(wd["cx"] - total / 2)
        buttons = []
        for i, text in enumerate(opts):
            buttons.append(dict(i=i, text=text, x=x0 + i * (bw + gap), y=wd["y"], w=bw, h=36))
        out.append(dict(kind="seg", param=wd["param"], lane=wd["lane"], buttons=buttons))
    return out


def grid_page(table):
    im = chassis("Step grid")
    d = ImageDraw.Draw(im)
    # left macro bay
    d.rounded_rectangle([16, BAY_Y, 16 + 196, BAY_Y + BAY_H], radius=12, fill=BAY, outline=BAY_EDGE)
    d.rounded_rectangle([26, BAY_Y + 8, 202, BAY_Y + 14], radius=2, fill=LANE["bone"])
    tracked(d, (114, BAY_Y + 28), "CLOCK", font("BarlowSemiCondensed-SemiBold.ttf", 16), LANE["bone"], 2.2, "mm")
    widgets = []
    for row, param in enumerate(("Swing", "Length", "Accent", "Run")):
        base = CELL0 + row * PITCH
        tracked(d, (114, base + 2), param.upper(), font("BarlowSemiCondensed-Medium.ttf", 12), MUTED, 1.3, "mm")
        if param == "Run":
            widgets.append(dict(kind="lamp", param="Run", lane="bone", x=114 - 32, y=base + 18))
        else:
            widgets.append(dict(kind="knob", param=param, lane="bone", bipolar=param in BIPOLAR,
                                 x=114 - KNOB // 2, y=base + 16))
    # the tray
    tray_x, tray_y = 230, 77
    d.rounded_rectangle([tray_x, tray_y, W - 16, 548], radius=12, fill=(32,36,40), outline=BAY_EDGE)
    btn_w, btn_h, gx, gy = 54, 42, 4, 8
    label_w = 70
    x0 = tray_x + 12 + label_w
    y0 = tray_y + 28
    num_f = font("BarlowSemiCondensed-Medium.ttf", 16)
    for s in range(16):
        col = AMBER if s % 4 == 0 else MUTED
        d.text((x0 + s * (btn_w + gx) + btn_w / 2, tray_y + 16), "%d" % (s + 1), font=num_f, fill=col, anchor="mm")
    lane_f = font("BarlowSemiCondensed-SemiBold.ttf", 16)
    for r, (lane, title, stem) in enumerate(GRID_LANES):
        y = y0 + r * (btn_h + gy)
        tracked(d, (tray_x + 12, y + btn_h / 2), title, lane_f, LANE[lane], 1.1, "lm")
        for s in range(16):
            widgets.append(dict(kind="step", param="%s %d" % (stem, s + 1), lane=lane,
                                 x=x0 + s * (btn_w + gx), y=y, w=btn_w, h=btn_h))
    legend = font("BarlowSemiCondensed-Medium.ttf", 13)
    d.text((242, 568), "C  KICK     D  SNARE     E  CLAP     F  HAT     G  OPEN     A  TOM     B  RIDE",
           font=legend, fill=MUTED, anchor="lm")
    d.text((242, 592), "BLACK KEYS    CLICK   ·   STICK   ·   TIGHT HAT   ·   HIGH TOM   ·   BELL",
           font=legend, fill=MUTED, anchor="lm")
    return im, widgets


def pad_tiles():
    """PADS: six across, two down (a tile a sound), and Reset All under them: thirteen rectangles."""
    tw = (W - 2 * 14 - 5 * GAP) // 6
    out = [(14 + (n % 6) * (tw + GAP), BAY_Y + (n // 6) * 226, tw, 218) for n in range(12)]
    out.append((W - 14 - tw * 2 - GAP, 534, tw * 2 + GAP, 80))
    return out


PAD_LANES = ["kick", "kick", "snare", "snare", "clap", "hat", "hat", "open", "tom", "tom", "ride", "ride"]


def pads_page(table, H):
    """The remap page. A tile lights while its sound waits for a pad; the taps go to a clear button on top."""
    im = chassis("Pads")
    d = ImageDraw.Draw(im)
    choices = table["Learn"]["choices"]
    count = len(choices)
    name_font = font("BarlowSemiCondensed-SemiBold.ttf", 28)
    children, assets, readouts = [], {"hit_area.png": Image.new("RGBA", (8, 8))}, []
    for n, (x, y, w, h) in enumerate(pad_tiles()):
        colour = LANE[PAD_LANES[n]] if n < 12 else AMBER
        d.rounded_rectangle((x, y, x + w - 1, y + h - 1), radius=12, fill=BAY, outline=BAY_EDGE)
        lit = Image.new("RGBA", (w, h))
        ImageDraw.Draw(lit).rounded_rectangle((1, 1, w - 2, h - 2), radius=12, fill=AMBER + (55,), outline=AMBER + (255,), width=6)
        image = "pad_lit.png" if n < 12 else "pad_lit_reset.png"
        assets[image] = lit
        if n < 12:
            d.rectangle((x + 16, y + 14, x + w - 17, y + 18), fill=colour)
            d.text((x + w / 2, y + 54), choices[n + 1], font=name_font, fill=colour, anchor="mm")
            d.rounded_rectangle((x + 16, y + 96, x + w - 17, y + 190), radius=8, fill=INK, outline=BAY_EDGE)
        else:
            d.text((x + w / 2, y + h / 2), "RESET ALL", font=name_font, fill=BONE, anchor="mm")
        remap = [("Data", H("Learn"))]
        bounds = "%d %d %d %d" % (x, y, w, h)
        children.append(entry("lit %d" % n, "Button", button_data(image, "hit_area.png", n + 1, count), bounds,
                              "No", "Show", "Always", remap=remap))
        if n < 12:
            param = "Pad " + choices[n + 1]
            children.append(entry(param, "Label", value_label(48.0), "%d %d %d %d" % (x + 18, y + 108, w - 36, 70),
                                  "No", "Show", "Always", remap=[("Data", H(param))]))
            readouts.append((param, x + w // 2, y + 143))
        children.append(entry("tap %d" % n, "Button", button_data("hit_area.png", "hit_area.png", n + 1, count), bounds,
                              "No", "Show", "Always", remap=remap))
    d.text((24, 558), "Tap a sound, then hit a pad. The two swap.", font=font("BarlowSemiCondensed-SemiBold.ttf", 30),
           fill=BONE, anchor="lm")
    d.text((24, 596), "A = first pad bank, B = second. The wait ends after 10 seconds.",
           font=font("BarlowSemiCondensed-Medium.ttf", 24), fill=MUTED, anchor="lm")
    return im, children, assets, readouts


def column_rect(widgets, pred, pad=5):
    boxes = [widget_box(w) for w in widgets if pred(w)]
    x0 = min(b[0] for b in boxes) - pad
    y0 = min(b[1] for b in boxes) - pad
    x1 = max(b[0] + b[2] for b in boxes) + pad
    y1 = max(b[1] + b[3] for b in boxes) + pad
    return "%d %d %d %d" % (x0, y0, x1 - x0, y1 - y0)


def widget_box(wd):
    if "layout" in wd:
        return wd["layout"]
    if wd["kind"] == "knob":
        if wd.get("side_label"):
            return wd["x"]-3, wd["y"], (BAY_W-24 if wd.get("hero") else BAY_W-32), wd["size"]
        return wd["x"] - 4, wd["y"], KNOB + 8, KNOB + 26
    if wd["kind"] == "lamp":
        return wd["x"], wd["y"], 64, 64
    if wd["kind"] == "seg":
        b = wd["buttons"]
        x0 = min(t["x"] for t in b)
        y0 = min(t["y"] for t in b)
        x1 = max(t["x"] + t["w"] for t in b)
        y1 = max(t["y"] + t["h"] for t in b)
        return x0, y0, x1 - x0, y1 - y0
    return wd["x"], wd["y"], wd["w"], wd["h"]


def page_rects(name, widgets):
    if any("bank" in w for w in widgets):
        return [column_rect(widgets, lambda w: w["bank"] == bank, pad=3) for bank in range(4)]
    if name == "GRID":
        return [column_rect(widgets, lambda w: w["kind"] != "step")]
    rects = []
    for col in range(4):
        x = BAY_X[col]
        rects.append(column_rect(widgets, lambda w, x=x: widget_box(w)[0] >= x - 4 and widget_box(w)[0] < x + BAY_W))
    return rects


def value_label(height=17.0, align="horizontallyCentred"):
    return Obj([("version", 1),
                ("textStyle", obj(("version", 1),
                                  ("font", obj(("version", 1), ("name", FONT_NAME), ("style", "SemiBold"), ("height", float(height)))),
                                  ("colour", argb(BONE)), ("justification", align + " verticallyCentred"),
                                  ("case", "Original"))),
                ("type", "Value"), ("handleName", "Data")])


def focus_child(w, h):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "18ffffff"), ("outlineColour", argb(AMBER)),
                                       ("backgroundInset", 2.0), ("outlineThickness", 1.0)),
                 "0 0 %d %d" % (w, h), "No", "Show", "WhenFocussed")


def knob_actions(bipolar):
    overlay = "bipolar overlay" if bipolar else "knob overlay"
    return [action("Mouse Down", "Q-Link", "Data", ""),
            action("Double Click", "Show Overlay", "Data", overlay),
            action("Enter Pressed", "Show Overlay", "Data", overlay)]


def build_defs_and_children(widgets, H):
    defs = {}
    children = []
    for wd in widgets:
        p = wd["param"]
        remap = [("Data", H(p))]
        if wd["kind"] == "knob":
            x,y,bw,bh = widget_box(wd)
            side = wd.get("size", KNOB)
            prefix = "hero" if wd.get("hero") else "knob"
            strip = "%s_%s_%s.png" % (prefix, wd["lane"], "bi" if wd["bipolar"] else "uni")
            key = "cell_" + strip
            if "layout" in wd:
                key += "_voice_" + wd["align"]

            if key not in defs:
                if "readout" in wd:
                    vx,vy,vw,vh=wd["readout"]
                    value_bounds="%d %d %d %d" % (vx-x,vy-y,vw,vh)
                    style=value_label(19.0,"horizontallyCentred" if wd["align"]=="centre" else wd["align"])
                elif wd.get("side_label"):
                    vx = wd["value_x"] - x
                    value_bounds = "%d %d %d 30" % (vx, wd["value_y"]-y-15, bw-vx)
                    style = value_label(20.0, "left")
                else:
                    value_bounds = "0 %d %d 24" % (KNOB+2,bw)
                    style = value_label()
                kids = [focus_child(bw,bh),
                        entry("dial", "Knob", knob_filmstrip_data(strip, FRAMES),
                              "%d %d %d %d" % (wd["x"]-x,wd["y"]-y,side,side),"No","Show","Always"),
                        entry("value","Label",style,value_bounds,"No","Show","Always")]
                actions = knob_actions(wd["bipolar"])
                if "bank" in wd and wd["bank"] is None:
                    actions = actions[1:]
                defs[key] = component_definition(actions,kids,"00000000")
            children.append(entry(p,key,obj(("version",1),("handleName","Data")),
                                  "%d %d %d %d" % (x,y,bw,bh),"Yes","Hide","Always",remap=remap))


        elif wd["kind"] == "level":
            key = "voice level fader"
            kids = [entry("level", "Knob", knob_filmstrip_data("voice_level.png",LEVEL_FRAMES,"Vertical"),
                          "0 0 %d %d" % (LEVEL_W,LEVEL_H),"No","Show","Always"),
                    entry("value","Label",value_label(21),"0 %d %d 39" % (LEVEL_H+6,LEVEL_W),"No","Show","Always")]
            defs[key]=component_definition([],kids,"00000000")
            children.append(entry(p,key,obj(("version",1),("handleName","Data")),
                                  "%d %d %d %d" % widget_box(wd),"No","Hide","Always",remap=remap))
        elif wd["kind"] == "mixlevel":
            key = "mixer level fader"
            if key not in defs:
                kids = [focus_child(LEVEL_W, MIX_FADER_H + 34),
                        entry("level", "Knob", knob_filmstrip_data("mixer_level.png", LEVEL_FRAMES, "Vertical"),
                              "0 0 %d %d" % (LEVEL_W, MIX_FADER_H), "No", "Show", "Always"),
                        entry("value", "Label", value_label(19), "-20 %d %d 30" % (MIX_FADER_H + 4, LEVEL_W + 40),
                              "No", "Show", "Always")]
                defs[key] = component_definition(knob_actions(False), kids, "00000000")
            children.append(entry(p, key, obj(("version", 1), ("handleName", "Data")),
                                  "%d %d %d %d" % widget_box(wd), "Yes", "Hide", "Always", remap=remap))
        elif wd["kind"] == "fader":
            key = "kit_strip_" + wd["lane"]
            if key not in defs:
                kids = [focus_child(FADER_W,88),
                        entry("trim","Knob",knob_filmstrip_data(key + ".png",FRAMES,"Horizontal"),
                              "0 40 %d %d" % (FADER_W,FADER_H),"No","Show","Always"),
                        entry("value","Label",value_label(20,"right"),"124 0 140 32","No","Show","Always")]
                defs[key] = component_definition(knob_actions(False),kids,"00000000")
            children.append(entry(p,key,obj(("version",1),("handleName","Data")),
                                  "%d %d %d %d" % widget_box(wd),"Yes","Hide","Always",remap=remap))
        elif wd["kind"] == "lamp":
            key = "lamp_" + wd["lane"]
            if key not in defs:
                kids = [focus_child(64, 64),
                        entry("sw", "Button", button_data("lamp_%s_on.png" % wd["lane"], "lamp_%s_off.png" % wd["lane"], 1, 1),
                              "0 0 64 64", "No", "Show", "Always")]
                defs[key] = component_definition([action("Mouse Down", "Q-Link", "Data", "")], kids, "00000000")
            children.append(entry(p, key, obj(("version", 1), ("handleName", "Data")),
                                  "%d %d 64 64" % (wd["x"], wd["y"]), "Yes", "Hide", "Always", remap=remap))
        elif wd["kind"] == "seg":
            box = widget_box(wd)
            key = "seg_" + p.replace(" ", "_")
            kids = [focus_child(box[2], box[3])]
            for b in wd["buttons"]:
                img = "seg_%s_%d" % (p.replace(" ", "_").lower(), b["i"])
                kids.append(entry("opt %d" % b["i"], "Button",
                                  button_data(img + "_on.png", img + "_off.png", b["i"], len(wd["buttons"])),
                                  "%d %d %d %d" % (b["x"] - box[0], b["y"] - box[1], b["w"], b["h"]),
                                  "No", "Show", "Always"))
            defs[key] = component_definition([action("Mouse Down", "Q-Link", "Data", ""),
                                              action("Double Click", "Show Overlay", "Data", "menu overlay"),
                                              action("Enter Pressed", "Show Overlay", "Data", "menu overlay")],
                                             kids, "00000000")
            children.append(entry(p, key, obj(("version", 1), ("handleName", "Data")),
                                  "%d %d %d %d" % box, "Yes", "Hide", "Always", remap=remap))
        elif wd["kind"] == "step":
            img = "step_%s" % wd["lane"]
            children.append(entry(p, "Button", button_data(img + "_on.png", img + "_off.png", 1, 1),
                                  "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]),
                                  "No", "Hide", "Always", remap=remap))
    return defs, children


def qmap(columns, index):
    m = {}
    for c, params in enumerate(columns):
        for r, p in enumerate(params):
            if p:
                m[13 + c - 4 * r] = index[p]
    return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))


def paint(bg, widgets, assets, table, frames=False, rects=None):
    page = bg.convert("RGBA")
    fval = font("BarlowSemiCondensed-SemiBold.ttf", 14)
    for wd in widgets:
        info = table[wd["param"]]
        value = (info["display"] + " " + info.get("label","")).strip()
        if wd["kind"] == "knob":
            side = wd.get("size",KNOB)
            strip = assets["%s_%s_%s.png" % ("hero" if wd.get("hero") else "knob", wd["lane"], "bi" if wd["bipolar"] else "uni")]
            f = int(round(info["default"] * (FRAMES - 1)))
            f = max(0, min(FRAMES - 1, f))
            page.alpha_composite(strip.crop((0,f*side,side,(f+1)*side)),(wd["x"],wd["y"]))
            if "readout" in wd:
                vx,vy,vw,vh=wd["readout"]
                align=wd["align"]
                tx=vx+({"left":0,"right":vw,"centre":vw/2}[align])
                anchor={"left":"lm","right":"rm","centre":"mm"}[align]
                ImageDraw.Draw(page).text((tx,vy+vh/2),value,font=font("BarlowSemiCondensed-Medium.ttf",19),fill=MUTED,anchor=anchor)
            elif wd.get("side_label"):
                ImageDraw.Draw(page).text((wd["value_x"],wd["value_y"]),value,
                    font=font("BarlowSemiCondensed-Medium.ttf",20),fill=MUTED,anchor="lm")
            else:
                ImageDraw.Draw(page).text((wd["x"]+side/2,wd["y"]+side+14),value,font=fval,fill=BONE,anchor="mm")

        elif wd["kind"] == "level":
            frame=round(info["default"]*(LEVEL_FRAMES-1))
            image=assets["voice_level.png"].crop((0,frame*LEVEL_H,LEVEL_W,(frame+1)*LEVEL_H))
            page.alpha_composite(image,(wd["x"],wd["y"]))
            ImageDraw.Draw(page).text((wd["x"]+LEVEL_W/2,wd["y"]+LEVEL_H+25),value,font=fval,fill=BONE,anchor="mm")
        elif wd["kind"] == "mixlevel":
            frame=round(info["default"]*(LEVEL_FRAMES-1))
            image=assets["mixer_level.png"].crop((0,frame*MIX_FADER_H,LEVEL_W,(frame+1)*MIX_FADER_H))
            page.alpha_composite(image,(wd["x"],wd["y"]))
            ImageDraw.Draw(page).text((wd["x"]+LEVEL_W/2,wd["y"]+MIX_FADER_H+19),value,
                                      font=font("BarlowSemiCondensed-Medium.ttf",19),fill=BONE,anchor="mm")
        elif wd["kind"] == "fader":
            strip = assets["kit_strip_%s.png" % wd["lane"]]
            frame = round(info["default"]*(FRAMES-1))
            page.alpha_composite(strip.crop((0,frame*FADER_H,FADER_W,(frame+1)*FADER_H)),(wd["x"],wd["y"]+40))
            ImageDraw.Draw(page).text((wd["x"]+FADER_W,wd["y"]+16),value,
                                      font=font("BarlowSemiCondensed-Medium.ttf",20),fill=BONE,anchor="rm")
        elif wd["kind"] == "lamp":
            on = info["default"] >= 0.5
            page.alpha_composite(assets["lamp_%s_%s.png" % (wd["lane"], "on" if on else "off")], (wd["x"], wd["y"]))
        elif wd["kind"] == "seg":
            which = int(round(info["default"] * max(1, len(wd["buttons"]) - 1)))
            for b in wd["buttons"]:
                img = "seg_%s_%d_%s.png" % (wd["param"].replace(" ", "_").lower(), b["i"], "on" if b["i"] == which else "off")
                page.alpha_composite(assets[img], (b["x"], b["y"]))
        elif wd["kind"] == "step":
            on = info["default"] >= 0.5
            page.alpha_composite(assets["step_%s_%s.png" % (wd["lane"], "on" if on else "off")], (wd["x"], wd["y"]))
    if frames and rects:
        d = ImageDraw.Draw(page)
        for rect in rects:
            x, y, w, h = [int(v) for v in rect.split()]
            d.rounded_rectangle([x, y, x + w, y + h], radius=8, outline=AMBER + (210,), width=2)
    return page.convert("RGB")


def assert_inside(name, widgets, rects):
    parsed = []
    for rect in rects:
        x, y, w, h = [int(v) for v in rect.split()]
        parsed.append((x, y, x + w, y + h))
    for wd in widgets:
        if wd["kind"] == "step" or ("bank" in wd and wd["bank"] is None):
            continue
        x, y, w, h = widget_box(wd)
        hit = [r for r in parsed if x >= r[0] - 1 and y >= r[1] - 1 and x + w <= r[2] + 1 and y + h <= r[3] + 1]
        if len(hit) != 1:
            raise SystemExit("%s: %s is in %d Q-Link frames" % (name, wd["param"], len(hit)))


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: make_skin.py params.json skins_dir --preview dir")
    table = load_params(sys.argv[1])
    out = sys.argv[2]
    preview = None
    if "--preview" in sys.argv:
        preview = sys.argv[sys.argv.index("--preview") + 1]
    os.makedirs(out, exist_ok=True)
    index = {name: p["index"] for name, p in table.items()}

    def H(name):
        return "Parameter %d" % index[name]

    assets = {"voice_level.png": level_strip(), "mixer_level.png": level_strip(MIX_FADER_H)}
    for part, _n, _s in PARTS:
        assets["knob_%s_bi.png" % part.lower()] = knob_strip(LANE[part.lower()], True)
    for role,colour in (("filter",FILTER_INK),("shaper",SHAPER_INK)):
        assets["knob_%s_uni.png" % role] = knob_strip(colour,False)
        if role == "shaper": assets["knob_shaper_bi.png"] = knob_strip(colour,True)
    for lane, colour in {**MODULE, "bone":LANE["bone"]}.items():
        assets["knob_%s_uni.png" % lane] = knob_strip(colour,False)
        assets["knob_%s_bi.png" % lane] = knob_strip(colour,True)
        if lane != "bone":
            assets["hero_%s_uni.png" % lane] = knob_strip(colour,False,lane,True)
            if lane in ("model","grain"):
                assets["hero_%s_bi.png" % lane] = knob_strip(colour,True,lane,True)
        assets["lamp_%s_on.png" % lane] = lamp(True,colour)
        assets["lamp_%s_off.png" % lane] = lamp(False,colour)

    for lane, _title, _stem in GRID_LANES:
        assets["step_%s_on.png" % lane] = step_key(True, LANE[lane], 54, 42)
        assets["step_%s_off.png" % lane] = step_key(False, LANE[lane], 54, 42)

    pages = []
    all_widgets = {}
    for pi, (name, subtitle, columns) in enumerate(PAGES):
        bg, widgets = bay_page(name, subtitle, columns) if name=="MIX" else voice_page(name.title(), columns, table)
        widgets = place_models(widgets, table)
        for wd in widgets:
            if wd["kind"] == "seg":
                for b in wd["buttons"]:
                    key = "seg_%s_%d" % (wd["param"].replace(" ", "_").lower(), b["i"])
                    assets[key + "_on.png"] = segment(b["text"], True, (FILTER_INK if wd["lane"]=="filter" else MODULE[wd["lane"]]), b["w"], b["h"])
                    assets[key + "_off.png"] = segment(b["text"], False, (FILTER_INK if wd["lane"]=="filter" else MODULE[wd["lane"]]), b["w"], b["h"])
        rects = page_rects(name, widgets)
        assert_inside(name, widgets, rects)
        defs, children = build_defs_and_children(widgets, H)
        bg.save(os.path.join(out, "bg_%s.png" % name.lower()))
        pages.append((name, pi, defs, children, rects, "bg_%s.png" % name.lower()))
        all_widgets[name] = (bg, widgets, rects)

    kbg, kwidgets = kit_page()
    krects = page_rects("KIT", kwidgets)
    assert_inside("KIT",kwidgets,krects)
    kdefs,kchildren = build_defs_and_children(kwidgets,H)
    for wd in kwidgets:
        key = "kit_strip_%s.png" % wd["lane"]
        if key not in assets:
            assets[key] = fader_strip(LANE[wd["lane"]])
    kbg.save(os.path.join(out,"bg_kit.png"))
    pages.append(("KIT",6,kdefs,kchildren,krects,"bg_kit.png"))
    all_widgets["KIT"] = kbg,kwidgets,krects

    mbg, mwidgets = mixer_page()
    mrects = page_rects("MIXER", mwidgets)
    assert_inside("MIXER", mwidgets, mrects)
    mdefs, mchildren = build_defs_and_children(mwidgets, H)
    mbg.save(os.path.join(out, "bg_mixer.png"))
    pages.append(("MIXER", 8, mdefs, mchildren, mrects, "bg_mixer.png"))
    all_widgets["MIXER"] = (mbg, mwidgets, mrects)

    gbg, gwidgets = grid_page(table)
    grects = page_rects("GRID", gwidgets)
    assert_inside("GRID", gwidgets, grects)
    gdefs, gchildren = build_defs_and_children(gwidgets, H)
    gbg.save(os.path.join(out, "bg_grid.png"))
    pages.append(("GRID", 2, gdefs, gchildren, grects, "bg_grid.png"))
    all_widgets["GRID"] = (gbg, gwidgets, grects)

    bent_bg = bent_board.render_page(bent_spec.SPEC)
    bent_assets = bent_board.make_assets(bent_spec.SPEC)
    bdefs, bchildren, brects = bent_board.tui_page(bent_spec.SPEC, H)
    bent_bg.save(os.path.join(out, "bg_bent.png"))
    assets.update(bent_assets)

    pbg, pchildren, passets, preadouts = pads_page(table, H)
    pbg.save(os.path.join(out, "bg_pads.png"))
    assets.update(passets)

    for fn, im in assets.items():
        im.save(os.path.join(out, fn))

    order = [part.upper() for part, _, _ in PARTS] + ["KIT","MIX","MIXER","GRID"]
    by_name = {p[0]: p for p in pages}
    # function key index follows `order`, then BENT
    local = {}
    tabs = []
    for i, name in enumerate(order):
        _n, _pi, defs, children, rects, bgname = by_name[name]
        local.update(defs)
        tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", i), ("fnKeySubIndex", 0),
                        ("componentDefinition", component_definition([], children, "ff0c0b0a", bg_image=bgname)),
                        ("qlinkBoundsData", rects)))
    local.update(bdefs)
    tabs.append(obj(("version", 1), ("tabName", "BENT"), ("fnKeyIndex", len(order)), ("fnKeySubIndex", 0),
                    ("componentDefinition", component_definition([], bchildren, "ff0c0b0a", bg_image="bg_bent.png")),
                    ("qlinkBoundsData", brects)))
    # PADS is the second page of MIX: no room for another tab.
    mix = order.index("MIX")
    tabs.append(obj(("version", 1), ("tabName", "PADS"), ("fnKeyIndex", mix), ("fnKeySubIndex", 1),
                    ("componentDefinition", component_definition([], pchildren, "ff0c0b0a", bg_image="bg_pads.png")),
                    ("qlinkBoundsData", [])))
    local["knob overlay"] = overlay_component("KnobOverlay", knob_overlay_data(False), "ff141210")
    local["bipolar overlay"] = overlay_component("KnobOverlay", knob_overlay_data(True), "ff141210")
    local["menu overlay"] = overlay_component("MenuOverlay", menu_overlay_data(), "ff141210")

    replacements = []
    for name, p in table.items():
        if p["kind"] in ("bool", "choice") and p["choices"]:
            replacements.append(obj(("key", H(name)), ("value", list(p["choices"]))))

    page = obj(("version", 1),
               ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                            ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in local.items()]))),
               ("replacementStrings", replacements),
               ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("tabs", tabs))
    with open(os.path.join(out, "TUI.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(obj(("pageData", page))))
        f.write("\n")

    # Q-Link maps in the function-key order
    col_of = {name: [c[1] for c in columns] for name, _sub, columns in PAGES}
    col_of["KIT"] = KIT_COLUMNS
    col_of["MIXER"] = [[s for i in pair for s in (MIX_STRIPS[i][2], MIX_STRIPS[i][1])]
                       for pair in ((0, 1), (2, 3), (4, 5), (6,))]
    col_of["GRID"] = [["Swing", "Length", "Accent", "Run"]]
    maps = []
    for i, name in enumerate(order):
        maps.append(obj(("Tab", i + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(col_of[name], index))))
    maps.append(obj(("Tab", len(order)+1), ("SubTab", 1), ("Bank Direction", "Column"),
                    ("Q-Links", qmap(bent_spec.qlink_columns(bent_spec.SPEC), index))))
    maps.append(obj(("Tab", order.index("MIX") + 1), ("SubTab", 2), ("Bank Direction", "Column"),
                    ("Q-Links", qmap([], index))))
    # Existing Program-mode assignments stay available irrespective of the current editor.
    program = qmap([[part+" "+control for control in ("Tune","Decay","Tone","Level")]
                    for part in ("Kick","Snare","Clap")] + [["Level","Drive","Comp","Room"]],index)
    qlinks = obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
                 ("Screen Mode Q-Links", obj(("version", 4), ("map", maps))),
                 ("Program Mode Q-Links", program))
    with open(os.path.join(out, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(qlinks))
        f.write("\n")

    if preview:
        os.makedirs(preview, exist_ok=True)
        for name in order:
            bg, widgets, rects = all_widgets[name]
            paint(bg, widgets, assets, table, False).save(os.path.join(preview, "GreasyDrumz - %s (clean).png" % name))
            paint(bg, widgets, assets, table, True, rects).save(os.path.join(preview, "GreasyDrumz - %s.png" % name))
        shot = bent_board.page_with_widgets(bent_bg, bent_spec.SPEC, bent_assets, bent_spec.DEMO)
        shot.convert("RGB").save(os.path.join(preview, "GreasyDrumz - BENT (clean).png"))
        framed = shot.convert("RGBA")
        d = ImageDraw.Draw(framed)
        for rect in brects:
            x, y, w, h = [int(v) for v in rect.split()]
            d.rounded_rectangle([x, y, x + w, y + h], radius=8, outline=AMBER + (210,), width=2)
        framed.convert("RGB").save(os.path.join(preview, "GreasyDrumz - BENT.png"))
        pads = pbg.convert("RGBA")
        for param, cx, cy in preadouts:
            ImageDraw.Draw(pads).text((cx, cy), table[param]["display"], font=font("BarlowSemiCondensed-SemiBold.ttf", 40),
                                      fill=BONE, anchor="mm")
        pads.convert("RGB").save(os.path.join(preview, "GreasyDrumz - PADS.png"))
        shots = os.path.join(PROJ, "docs", "screenshots")
        os.makedirs(shots, exist_ok=True)
        paint(all_widgets["KICK"][0], all_widgets["KICK"][1], assets, table, False).save(os.path.join(shots, "greasydrumz.png"))
    print("skin written to " + out)


if __name__ == "__main__":
    main()
