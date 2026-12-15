"""Machined encoder caps. Fixed light, rotating skirt and engraved position marker."""
import math
from functools import lru_cache
from PIL import Image, ImageDraw


@lru_cache(maxsize=32)
def cap_image(radius, colour, brass):
    size = radius * 2 + 1
    image = Image.new("RGBA", (size, size))
    pixels = image.load()
    base = (180, 157, 102) if brass else tuple(48 + c * .48 for c in colour)
    for y in range(size):
        for x in range(size):
            dx, dy = (x-radius)/radius, (y-radius)/radius
            r = math.hypot(dx, dy)
            if r > 1:
                continue
            a = math.atan2(dy, dx)
            # Directional reflection, concentric tooling marks and a polished bevel.
            light = .83 + .17*math.cos(a+2.3) + .11*math.cos(2*a+.65)
            light += .16 * math.exp(-((dx+.32)**2 + (dy+.54)**2)*4)
            light += (.035 if brass else .018)*math.cos(r*radius*2.7)
            if r > .84:
                light += .45*math.cos(a+2.28)*math.sin(math.pi*(r-.84)/.16)
            if r < .78:
                light += .035
            pixels[x,y] = tuple(max(0,min(255,round(v*light))) for v in base)+(255,)
    return image


def draw_encoder(im, center, outer, angle, colour, brass):
    d = ImageDraw.Draw(im)
    c = center
    def point(a,r):
        return (c+r*math.cos(a), c+r*math.sin(a))
    def circle(r,fill,edge=None):
        d.ellipse((c-r,c-r,c+r,c+r),fill=fill,outline=edge)
    circle(outer*.87, (12,15,17), (100,105,104))
    ring = outer*.82
    count = 28 if brass else 22
    for j in range(count):
        start = angle + math.tau*j/count
        end = start + math.tau/count
        light = (1+math.cos(start+2.35))*.5
        v = int(36 + 74*light)
        d.polygon([point(start,ring*.87),point(start,ring*.97),
                   point(start+(end-start)*.45,ring),point(end,ring*.92),point(end,ring*.87)],
                  fill=(v,v+2,v+3))
        d.line([point(start,ring*.87),point(start,ring*.97)],fill=(19,21,23),width=2)
    radius = round(outer*.66)
    circle(radius+2,(27,29,28))
    im.alpha_composite(cap_image(radius,tuple(colour),brass),(round(c-radius),round(c-radius)))
    p0,p1=point(angle,radius*.44),point(angle,radius*.90)
    d.line((p0,p1),fill=(32,30,25),width=max(5,round(outer*.10)))
    d.line((p0,p1),fill=(248,241,214),width=max(2,round(outer*.048)))

