"""Orlok, the launcher's icon: the vampire's shadow presses a key.

    python3 orlok.py OUTDIR      needs: shapely numpy resvg-py pillow

Everything is drawn in a 1024 square. Four drawings of the same idea, so each size gets one that reads:
full (64 px and up), mid (40 to 63), small (20 to 39) and tiny (under 20, one finger fewer).
"""
import io, math, os, struct, sys
import numpy as np
from PIL import Image
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union as U
import resvg_py

RED, INK, BONE, EDGE = "#DC1F3A", "#0D0D0D", "#EDECE7", "#A39F95"
ALL = box(0, 0, 1024, 1024)

def limb(*pts):
    c = [Point(x, y).buffer(r, 32) for x, y, r in pts]
    return U([a.union(b).convex_hull for a, b in zip(c, c[1:])])
def soft(g, r): return g.buffer(r).buffer(-2*r).buffer(r)
def rbox(x0, y0, x1, y1, r): return box(x0+r, y0+r, x1-r, y1-r).buffer(r, 32)
def polys(g): return [p for p in getattr(g, "geoms", [g]) if isinstance(p, Polygon) and p.area > 30]

def cut(g, amp, seed, step=12):
    """A hand-cut edge: a slow, small wobble along the outline, as on blood-lang.org."""
    rng = np.random.default_rng(seed); out = []
    for p in polys(g):
        L = LineString(p.exterior.coords); n = max(int(L.length/step), 8)
        q = np.array([L.interpolate(i/n, normalized=True).coords[0] for i in range(n)])
        t = np.roll(q, -1, 0)-np.roll(q, 1, 0); t /= np.linalg.norm(t, axis=1)[:, None]+1e-9
        k = rng.normal(size=n); k = sum(np.roll(k, i)*w for i, w in ((-2, .4), (-1, .8), (0, 1), (1, .8), (2, .4)))/1.6
        out.append(Polygon(q+np.c_[-t[:, 1], t[:, 0]]*(k*amp).clip(-2*amp, 2*amp)[:, None]).buffer(0))
    return U(out)

def hand_full(k=1.0, claw=3):
    f = lambda *p: limb(*[(x, y, r*k if r > 8 else claw) for x, y, r in p])
    return soft(U([
        f((130, -110, 112), (262, 140, 66), (372, 312, 100)), f((372, 312, 100), (478, 330, 86)),
        f((318, 350, 58), (222, 480, 35), (200, 516, 42), (180, 640, 26), (190, 690, 22), (252, 790, 3)),
        f((420, 400, 54), (498, 535, 32), (516, 574, 43), (548, 690, 27), (556, 726, 22), (578, 838, 3)),
        f((492, 372, 52), (642, 472, 32), (678, 502, 43), (742, 618, 26), (752, 652, 21), (748, 770, 3)),
        f((522, 320, 48), (708, 352, 30), (752, 370, 40), (848, 458, 24), (868, 488, 20), (892, 604, 3)),
        f((500, 268, 44), (690, 226, 28), (730, 222, 36), (840, 268, 22), (866, 290, 18), (926, 386, 3))]), 8)
def hand_small():
    f = limb
    return soft(U([
        f((140, -110, 104), (262, 140, 66), (370, 310, 98)), f((370, 310, 98), (500, 318, 78)),
        f((320, 365, 50), (202, 520, 35), (182, 655, 25), (245, 765, 7)), f((420, 400, 48), (520, 570, 35), (566, 800, 14)),
        f((500, 345, 48), (722, 480, 35), (770, 610, 25), (772, 740, 7)),
        f((500, 275, 44), (752, 258, 33), (872, 330, 23), (926, 446, 7))]), 6)
def hand_tiny():
    f = limb
    return U([f((150, -110, 104), (250, 110, 72), (360, 250, 92)), f((360, 250, 92), (470, 262, 70)),
              f((320, 310, 50), (178, 470, 42), (160, 610, 36), (224, 736, 24)), f((400, 320, 50), (512, 520, 42), (576, 790, 30)),
              f((470, 260, 52), (748, 300, 42), (862, 440, 36), (872, 640, 24))])

def layers(kind):
    if kind == "tiny": return [(box(384, 768, 832, 960), BONE), (hand_tiny(), INK)]
    if kind == "small": return [(rbox(384, 768, 768, 960, 24), BONE), (hand_small(), INK)]
    a = kind == "full"; w = (lambda g, amp, s: cut(g, amp, s)) if a else (lambda g, amp, s: g)
    body = Polygon([(428, 776), (724, 776), (762, 944), (390, 944)]).buffer(26, 32)
    face = rbox(420, 762, 732, 896, 34)
    return [(w(body, 2, 5), EDGE), (w(face, 2, 6), BONE), (w(hand_full(1 if a else 1.1, 3 if a else 7), 2.6, 3), INK)]
def mark(kind):
    """One colour, for a tray or menu bar: the hand and its key, held a little apart."""
    if kind == "tiny": return U([hand_tiny().difference(box(320, 768, 1024, 1024)), box(384, 832, 832, 960)])
    return U([hand_small().difference(box(384, 780, 768, 1100)), rbox(384, 850, 768, 960, 20)])

def path(g, c):
    s = "".join("M"+"L".join(f"{x:.0f} {y:.0f}" for x, y in r.coords[:-1])+"Z"
                for p in polys(g.simplify(.5)) for r in (p.exterior, *p.interiors))
    return f'<path fill="{c}" fill-rule="evenodd" d="{s}"/>'
def kind(z): return "full" if z >= 64 else "mid" if z >= 40 else "small" if z >= 20 else "tiny"
def icon(k, mac=False, square=False):
    """A full-bleed tile, or with mac=True the 824 tile that macOS wants inside a 1024 canvas."""
    body = f'<rect width="1024" height="1024" fill="{RED}"/>'+"".join(path(g.intersection(ALL), c) for g, c in layers(k))
    if square: return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">{body}</svg>'
    g = f'<g clip-path="url(#t)">{body}</g>'
    if mac: g = f'<g transform="translate(100 100) scale(.8047)">{g}</g>'
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024"><clipPath id="t"><rect width="1024" height="1024" rx="230"/></clipPath>{g}</svg>'
def tray(k, color="#000000"):
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 1024 1024">{path(mark(k).intersection(ALL), color)}</svg>'
def png(s, z): return bytes(resvg_py.svg_to_bytes(svg_string=s, width=z, height=z))
def app(z, mac=False):
    # on a Mac the drawing itself is a fifth smaller than the file
    return png(icon(kind(z*.8 if mac else z), mac), z)

def icns(im):
    order = [("icp4", 16), ("icp5", 32), ("ic11", 32), ("ic12", 64), ("ic07", 128), ("ic13", 256), ("ic08", 256), ("ic14", 512), ("ic09", 512), ("ic10", 1024)]
    b = b"".join(t.encode()+struct.pack(">I", len(im[z])+8)+im[z] for t, z in order)
    return b"icns"+struct.pack(">I", len(b)+8)+b
def ico(im):
    """Bitmaps below 256 for old readers, PNG at 256."""
    body, head, at = b"", b"", 6+16*len(im)
    for z, data in sorted(im.items()):
        if z < 256:
            a = np.array(Image.open(io.BytesIO(data)).convert("RGBA"))[::-1]
            row = ((z+31)//32)*4; m = np.zeros((z, row*8), np.uint8); m[:, :z] = a[..., 3] == 0
            data = struct.pack("<IiiHHIIiiII", 40, z, 2*z, 1, 32, 0, 0, 0, 0, 0, 0)+a[..., [2, 1, 0, 3]].tobytes()+np.packbits(m, axis=1).tobytes()
        head += struct.pack("<BBBBHHII", z % 256, z % 256, 0, 0, 1, 32, len(data), at+len(body)); body += data
    return struct.pack("<HHH", 0, 1, len(im))+head+body

def main(out):
    def w(p, b):
        p = os.path.join(out, p); os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(b if isinstance(b, bytes) else b.encode())
    for k in ("full", "mid", "small", "tiny"): w(f"svg/orlok-{k}.svg", icon(k))
    w("svg/orlok-square.svg", icon("full", square=True)); w("svg/orlok-mark.svg", tray("small")); w("svg/orlok-mark-tiny.svg", tray("tiny"))
    mac = {z: app(z, True) for z in (16, 32, 64, 128, 256, 512, 1024)}
    w("macos/Orlok.icns", icns(mac))
    for z in (16, 32, 128, 256, 512):
        w(f"macos/Orlok.iconset/icon_{z}x{z}.png", mac[z]); w(f"macos/Orlok.iconset/icon_{z}x{z}@2x.png", mac[2*z])
    w("macos/orlok-square-1024.png", png(icon("full", square=True), 1024))
    w("macos/orlokTemplate.png", png(tray("tiny"), 18)); w("macos/orlokTemplate@2x.png", png(tray("small"), 36))
    w("windows/orlok.ico", ico({z: app(z) for z in (16, 20, 24, 32, 40, 48, 64, 128, 256)}))
    for n, c in (("light-taskbar", "#0A0A0A"), ("dark-taskbar", "#FFFFFF")):
        w(f"windows/orlok-tray-{n}.ico", ico({z: png(tray("tiny" if z < 20 else "small", c), z) for z in (16, 20, 24, 32, 48)}))
    h = "linux/hicolor/"
    for z in (16, 22, 24, 32, 48, 64, 128, 256, 512): w(f"{h}{z}x{z}/apps/orlok.png", app(z))
    w(h+"scalable/apps/orlok.svg", icon("full")); w(h+"symbolic/apps/orlok-symbolic.svg", tray("tiny"))
if __name__ == "__main__": main(sys.argv[1])
