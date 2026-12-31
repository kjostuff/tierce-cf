#!/usr/bin/env python3
# gen_icons.py : icones 40x40 (A8) du menu de la bibliotheque et des titres des Reglages -> icons.h ; apercu : snaps/icones_biblio.png
# usage : python3 tools/gen_icons.py   (PIL requis ; le fichier genere est versionne)
import math
from PIL import Image, ImageDraw, ImageFilter
S = 8; N = 40; W = 2.4
def new(): return Image.new("L", (N * S, N * S), 0)
def P(*v): return [int(round(x * S)) for x in v]
def line(d, pts, w=W):
    q = [tuple(P(*p)) for p in pts]
    d.line(q, fill=255, width=int(w * S), joint="curve")
    for (x, y) in q: d.ellipse((x - w * S / 2, y - w * S / 2, x + w * S / 2, y + w * S / 2), fill=255)
def circ(d, cx, cy, r, w=W, fill=False):
    b = P(cx - r, cy - r, cx + r, cy + r)
    if fill: d.ellipse(b, fill=255)
    else: d.ellipse(b, outline=255, width=int(w * S))
def ell(d, cx, cy, rx, ry, w=W): d.ellipse(P(cx - rx, cy - ry, cx + rx, cy + ry), outline=255, width=int(w * S))
def poly(d, pts, closed=True, w=W): line(d, pts + ([pts[0]] if closed else []), w)

def artist(d):
    circ(d, 20, 14.5, 5.2); d.arc(P(9.5, 23.5, 30.5, 44), 180, 360, fill=255, width=int(W * S))
def album(d):
    circ(d, 20, 20, 11); circ(d, 20, 20, 3.4, fill=True)
def genre(d):
    for x, h in ((11.5, 8), (17.5, 17), (23.5, 12), (29.5, 21)):
        line(d, [(x, 30), (x, 30 - h)], 3.2)
def titre(d):
    line(d, [(24, 10), (24, 27)], 2.6)
    d.ellipse(P(14.5, 24, 24.5, 31), fill=255)
    line(d, [(24, 10), (27, 14), (29.5, 18)], 2.6)
def playlist(d):
    for y in (12, 20, 28):
        line(d, [(16, y), (31, y)], 2.6); circ(d, 10.5, y, 1.9, fill=True)
def added(d):
    pts = []
    for k in range(8):
        r = 12 if k % 2 == 0 else 3.8
        a = math.pi / 2 + k * math.pi / 4
        pts.append((20 + r * math.cos(a), 20 - r * math.sin(a)))
    poly(d, pts, True, 2.2)
def played(d):
    circ(d, 20, 20, 11); line(d, [(20, 12.5), (20, 20), (26, 23.5)])
def folder(d):
    poly(d, [(9, 12.5), (17, 12.5), (20, 16), (31, 16), (31, 29), (9, 29)])
def wave(d):
    for x, h in ((9, 6), (14, 14), (19, 22), (24, 12), (29, 18), (34, 7)):
        line(d, [(x, 20 - h / 2), (x, 20 + h / 2)], 3.0)
def network(d):
    poly(d, [(10, 9), (30, 9), (30, 18), (10, 18)], True, 2.2); poly(d, [(10, 22), (30, 22), (30, 31), (10, 31)], True, 2.2)
    circ(d, 25.5, 13.5, 1.3, 1.0, True); circ(d, 25.5, 26.5, 1.3, 1.0, True)
def home_server(d):                      # Navidrome : la musique de la maison
    poly(d, [(8, 19), (20, 8.5), (32, 19)], False); line(d, [(11, 17), (11, 31), (29, 31), (29, 17)])
    line(d, [(23, 17.5), (23, 25.5)], 2.2); d.ellipse(P(16.5, 23, 23.5, 28.5), fill=255); line(d, [(23, 17.5), (26, 20)], 2.2)
def globe(d):
    circ(d, 20, 20, 11); ell(d, 20, 20, 4.6, 11, 2.0); line(d, [(9, 20), (31, 20)], 2.0)

# titres des Reglages
def wifi(d):
    for r in (15, 9.5): d.arc(P(20 - r, 28 - r, 20 + r, 28 + r), 225, 315, fill=255, width=int(2.8 * S))
    circ(d, 20, 28, 2.6, fill=True)
def sun(d):
    circ(d, 20, 20, 5.6)
    for k in range(8):
        a = k * math.pi / 4
        line(d, [(20 + 9.6 * math.cos(a), 20 + 9.6 * math.sin(a)), (20 + 12 * math.cos(a), 20 + 12 * math.sin(a))])
def headphones(d):
    d.arc(P(9, 9, 31, 33), 180, 360, fill=255, width=int(W * S))
    for x in (10.5, 29.5): line(d, [(x, 22.5), (x, 28.5)], 5.0)
def books(d):
    for x in (11.5, 18.5): line(d, [(x, 10.5), (x, 29.5)], 3.4)
    line(d, [(24.5, 11.5), (30.5, 29)], 3.4)
def power(d):
    d.arc(P(9.5, 10.5, 30.5, 31.5), -55, 235, fill=255, width=int(2.8 * S))
    line(d, [(20, 8.5), (20, 19)], 2.8)
def gear(d):
    circ(d, 20, 20, 9.2, 3.6)
    for k in range(8):
        a = k * math.pi / 4 + math.pi / 8
        line(d, [(20 + 9 * math.cos(a), 20 + 9 * math.sin(a)), (20 + 11.8 * math.cos(a), 20 + 11.8 * math.sin(a))], 4.2)
def battery(d):
    poly(d, [(8.5, 13.5), (28.5, 13.5), (28.5, 26.5), (8.5, 26.5)], True, 2.2)
    line(d, [(32, 17.5), (32, 22.5)], 2.8)
    for x in (13.5, 18.5): line(d, [(x, 17.5), (x, 22.5)], 2.8)
def device(d):
    poly(d, [(12, 8), (28, 8), (28, 32), (12, 32)], True, 2.4)
    poly(d, [(16, 12.5), (24, 12.5), (24, 20.5), (16, 20.5)], True, 1.8)
    circ(d, 20, 26.5, 2.4, fill=True)
def flask(d):
    line(d, [(14.5, 9), (25.5, 9)])
    line(d, [(17, 9), (17, 17), (10, 30), (30, 30), (23, 17), (23, 9)])
    line(d, [(14, 25), (26, 25)])
def chip(d):
    poly(d, [(12.5, 12.5), (27.5, 12.5), (27.5, 27.5), (12.5, 27.5)], True, 2.4)
    for v in (16.5, 23.5):
        for a, b in (((v, 8), (v, 11)), ((v, 29), (v, 32)), ((8, v), (11, v)), ((29, v), (32, v))): line(d, [a, b], 2.2)

# Reglages > Lecture : lignes (sortie, filtre, ReplayGain, egaliseur) et choix des ecrans Sortie et Filtre
def output(d):                           # un signal qui sort d'un boitier
    line(d, [(19, 9.5), (9.5, 9.5), (9.5, 30.5), (19, 30.5)])
    line(d, [(16, 20), (31, 20)]); line(d, [(25.5, 14.5), (31, 20), (25.5, 25.5)])
def funnel(d):
    poly(d, [(9, 10.5), (31, 10.5), (23, 20.5), (23, 31), (17, 27.5), (17, 20.5)])
def levels(d):                           # titres ramenes au meme niveau
    line(d, [(8, 10), (32, 10)], 2.2)
    for x in (11.5, 20, 28.5): line(d, [(x, 17), (x, 30)], 3.6)
def sliders(d):
    for x, k in ((10.5, 15), (20, 25), (29.5, 17)):
        line(d, [(x, 9), (x, 31)], 1.8); circ(d, x, k, 3.6, fill=True)
def speaker(d):
    poly(d, [(8.5, 16), (13.5, 16), (20, 10), (20, 30), (13.5, 24), (8.5, 24)])
    for r in (6.5, 12): d.arc(P(21 - r, 20 - r, 21 + r, 20 + r), -48, 48, fill=255, width=int(W * S))
def rca(d):                              # fiche coaxiale : cable, corps, broche et collerette
    line(d, [(5, 20), (11, 20)], 2.6)
    poly(d, [(12, 14), (21, 14), (21, 26), (12, 26)])
    line(d, [(22, 20), (34, 20)], 3.2)
    for y in (12.5, 27.5): line(d, [(22, y), (29, y)], 2.4)
def curve_sharp(d):                      # filtre net : plat jusqu'au bout puis chute
    line(d, [(7, 12), (24, 12), (27, 14), (29.5, 30), (33, 30)])
def curve_soft(d):                       # filtre doux : descente progressive
    line(d, [(7, 12), (13, 12)] + [(13 + 20 * k / 12, 12 + 18 * (1 - math.cos(math.pi * k / 12)) / 2) for k in range(13)])
def impulse(d):                          # phase minimale : rien avant le coup, l'echo vient apres
    line(d, [(5, 22), (11, 22), (14, 8), (18, 31), (22, 15), (25.5, 26.5), (29, 19.5), (32, 23), (35.5, 22)], 2.0)

# une icone par ligne de la page des Reglages
def bluetooth(d): line(d, [(13, 14), (27, 26), (20, 32), (20, 8), (27, 14), (13, 26)])
def palette(d):
    circ(d, 20, 20, 12)
    for x, y in ((14.5, 16), (21, 13.5), (26.5, 19)): circ(d, x, y, 2.3, fill=True)
    circ(d, 19, 26.5, 3.0, 2.0)
def volcap(d):                           # son arrete par une butee
    poly(d, [(7.5, 16), (12, 16), (18.5, 10), (18.5, 30), (12, 24), (7.5, 24)])
    d.arc(P(15, 14, 27, 26), -50, 50, fill=255, width=int(W * S)); line(d, [(32, 10), (32, 30)], 3.2)
def sortaz(d):
    line(d, [(11, 9), (11, 30)]); line(d, [(6.5, 25.5), (11, 30), (15.5, 25.5)])
    for y, x in ((12, 33), (20, 29), (28, 25)): line(d, [(19.5, y), (x, y)])
def tower(d):                            # emetteur
    circ(d, 20, 15, 2.6, fill=True); line(d, [(14, 32), (20, 16), (26, 32)]); line(d, [(16.5, 26), (23.5, 26)], 2.0)
    for r in (6.5, 11.5):
        for a, b in ((140, 220), (-40, 40)): d.arc(P(20 - r, 15 - r, 20 + r, 15 + r), a, b, fill=255, width=int(2.2 * S))
def hourglass(d):
    line(d, [(11, 9), (29, 9)]); line(d, [(11, 31), (29, 31)])
    line(d, [(14, 9), (14, 13), (26, 27), (26, 31)]); line(d, [(26, 9), (26, 13), (14, 27), (14, 31)])
def picture(d):
    poly(d, [(8, 11), (32, 11), (32, 29), (8, 29)]); circ(d, 14.5, 16.5, 2.3, fill=True)
    line(d, [(10, 27), (18, 20), (23, 25), (26.5, 21.5), (31, 26)], 2.2)
def trash(d):
    line(d, [(9, 12.5), (31, 12.5)]); line(d, [(16, 12), (17, 8.5), (23, 8.5), (24, 12)])
    line(d, [(12.5, 13), (14, 31.5), (26, 31.5), (27.5, 13)])
    for x in (17.5, 22.5): line(d, [(x, 18), (x, 26)], 2.0)
def resume(d):                           # reprendre : fleche qui boucle autour d'un triangle
    d.arc(P(8, 8, 32, 32), -35, 260, fill=255, width=int(W * S)); line(d, [(12.5, 6.5), (18, 8.3), (15, 13.5)])
    d.polygon([tuple(P(*p)) for p in ((17, 14.5), (27, 20), (17, 25.5))], fill=255)
def moon(d):
    d.ellipse(P(9, 9, 31, 31), fill=255); d.ellipse(P(16, 4, 38, 26), fill=0)
def wifioff(d):
    wifi(d); d.line(P(8, 8, 31, 31), fill=0, width=int(6.4 * S)); line(d, [(9.5, 9.5), (31, 31)])
def refresh(d):
    d.arc(P(9, 9, 31, 31), 195, 335, fill=255, width=int(W * S)); line(d, [(30.8, 9.5), (30, 16), (23.5, 15)])
    d.arc(P(9, 9, 31, 31), 15, 155, fill=255, width=int(W * S)); line(d, [(9.2, 30.5), (10, 24), (16.5, 25)])
def info(d):
    circ(d, 20, 20, 12); circ(d, 20, 14, 1.9, fill=True); line(d, [(20, 19.5), (20, 27)], 3.0)
def bolt(d): poly(d, [(22.5, 7), (11.5, 22), (19, 22), (17, 33), (28.5, 17.5), (21, 17.5)])
def sheet_(d):
    poly(d, [(11, 8), (23, 8), (29, 14), (29, 32), (11, 32)])
    for y, x in ((17, 24), (22, 24), (27, 21)): line(d, [(16, y), (x, y)], 2.0)
def gauge(d):
    d.arc(P(7, 12, 33, 38), 180, 360, fill=255, width=int(W * S)); line(d, [(20, 25), (13.5, 18)]); circ(d, 20, 25, 2.6, fill=True)
    line(d, [(8, 29), (32, 29)])
def upload(d):
    line(d, [(9, 24), (9, 31), (31, 31), (31, 24)]); line(d, [(20, 24), (20, 9)]); line(d, [(14, 15), (20, 9), (26, 15)])
def uturn(d):
    line(d, [(15, 9), (9, 15), (15, 21)]); line(d, [(9.5, 15), (23, 15)])
    d.arc(P(15, 15, 31, 31), -90, 90, fill=255, width=int(W * S)); line(d, [(23, 30), (15, 30)])

def eye(d):
    line(d, [(6 + 28 * k / 16, 20 - 9 * math.sin(math.pi * k / 16)) for k in range(17)])
    line(d, [(6 + 28 * k / 16, 20 + 9 * math.sin(math.pi * k / 16)) for k in range(17)])
    circ(d, 20, 20, 4.2, fill=True)

def bubble(d):                           # langue : une bulle avec une lettre
    poly(d, [(7, 8), (33, 8), (33, 27), (18, 27), (11, 33), (11, 27), (7, 27)])
    line(d, [(14.5, 23), (20, 12), (25.5, 23)], 2.4); line(d, [(16.6, 19.5), (23.4, 19.5)], 2.4)

def star(d):                             # radios les plus ecoutees
    pts = []
    for k in range(10):
        r = 12.5 if k % 2 == 0 else 5.4
        a = math.pi / 2 + k * math.pi / 5
        pts.append((20 + r * math.cos(a), 21 - r * math.sin(a)))
    poly(d, pts, True, 2.4)

def tag(d):                              # etiquette avec son trou
    poly(d, [(8, 8), (20, 8), (33, 21), (21, 33), (8, 20)])
    circ(d, 14.5, 14.5, 2.2, fill=True)

# ---- liens des fiches d'artistes : traces SVG (remplissage « nonzero »), carte SD, autres artistes
def bulb(d):                             # suggestions : une ampoule
    d.arc(P(10.5, 6.5, 29.5, 25.5), 130, 410, fill=255, width=int(W * S))
    line(d, [(13.9, 23.2), (16, 27.5)]); line(d, [(26.1, 23.2), (24, 27.5)])
    line(d, [(16, 28), (24, 28)]); line(d, [(17.5, 32.5), (22.5, 32.5)])
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from brands import BRANDS
def arc_pts(x0, y0, rx, ry, phi, fa, fs, x, y):
    if not rx or not ry or (x0, y0) == (x, y): return [(x, y)]
    ph = math.radians(phi); c, s = math.cos(ph), math.sin(ph); rx, ry = abs(rx), abs(ry)
    dx, dy = (x0 - x) / 2, (y0 - y) / 2
    a, b = c * dx + s * dy, -s * dx + c * dy
    l = a * a / rx / rx + b * b / ry / ry
    if l > 1: rx *= math.sqrt(l); ry *= math.sqrt(l)
    k = max(0, (rx * rx * ry * ry - rx * rx * b * b - ry * ry * a * a) / (rx * rx * b * b + ry * ry * a * a))
    k = math.sqrt(k) * (-1 if fa == fs else 1)
    cx1, cy1 = k * rx * b / ry, -k * ry * a / rx
    cx, cy = c * cx1 - s * cy1 + (x0 + x) / 2, s * cx1 + c * cy1 + (y0 + y) / 2
    t0 = math.atan2((b - cy1) / ry, (a - cx1) / rx); t1 = math.atan2((-b - cy1) / ry, (-a - cx1) / rx)
    dt = t1 - t0
    if fs and dt < 0: dt += 2 * math.pi
    if not fs and dt > 0: dt -= 2 * math.pi
    return [(cx + rx * math.cos(t) * c - ry * math.sin(t) * s, cy + rx * math.cos(t) * s + ry * math.sin(t) * c)
            for t in (t0 + dt * i / 24 for i in range(1, 25))]
def svg_polys(d):
    out, cur, x, y, cmd, last, i = [], [], 0.0, 0.0, "", None, 0
    tok = []
    for m in re.finditer(r"([MmLlHhVvCcSsQqTtAaZz])([^MmLlHhVvCcSsQqTtAaZz]*)", d):
        c, a = m.group(1), m.group(2)
        if c in "Aa":                                        # les deux drapeaux peuvent etre colles au nombre suivant
            v, rest = [], a
            pat = [r"[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?"] * 3 + [r"[01]"] * 2 + [r"[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?"] * 2
            while rest.strip(" ,\n"):
                for q in pat:
                    rest = rest.lstrip(" ,\n"); g = re.match(q, rest); v.append(float(g.group())); rest = rest[g.end():]
        else: v = [float(q) for q in re.findall(r"[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?", a)]
        tok.append((c, v))
    n = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4, "Q": 4, "T": 2, "A": 7}
    for c, v in tok:
        C, rel = c.upper(), c.islower()
        if C == "Z":
            if cur: out.append(cur); x, y = cur[0]; cur = []
            last = None; continue
        for j in range(0, len(v), n[C]):
            a = v[j:j + n[C]]; ox, oy = (x, y) if rel else (0, 0)
            if not cur and C != "M": cur = [(x, y)]
            if C == "M" and j == 0:
                if cur: out.append(cur)
                x, y = ox + a[0], oy + a[1]; cur = [(x, y)]; last = None; continue
            if C in "ML": x, y = ox + a[0], oy + a[1]; cur.append((x, y)); last = None
            elif C == "H": x = ox + a[0]; cur.append((x, y)); last = None
            elif C == "V": y = oy + a[0]; cur.append((x, y)); last = None
            elif C == "A": cur += arc_pts(x, y, *a[:5], ox + a[5], oy + a[6]); x, y = ox + a[5], oy + a[6]; last = None
            else:
                q = [(ox + a[k], oy + a[k + 1]) for k in range(0, len(a), 2)]
                quad = C in "QT"
                if C in "ST": q.insert(0, (2 * x - last[1][0], 2 * y - last[1][1]) if last and last[0] == quad else (x, y))
                pt = [(x, y)] + q
                for k in range(1, 17):
                    t = k / 16; w = pt
                    while len(w) > 1: w = [((1 - t) * p[0] + t * r[0], (1 - t) * p[1] + t * r[1]) for p, r in zip(w, w[1:])]
                    cur.append(w[0])
                last = (quad, q[-2]); x, y = q[-1]
    if cur: out.append(cur)
    return out
def brand(name, k=8):                                       # somme des enroulements (regle « nonzero »), 24*k px puis reduction
    n = 24 * k
    pos = [0] * (n * n)
    for p in svg_polys(BRANDS[name]):
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1]))
        im = Image.new("1", (n, n)); ImageDraw.Draw(im).polygon([(x * k, y * k) for x, y in p], fill=1)
        for i, v in enumerate(im.getdata()):
            if v: pos[i] += 1 if area > 0 else -1
    im = Image.new("L", (n, n)); im.putdata([255 if v else 0 for v in pos])
    return im
def sdcard(d):
    poly(d, [(11, 7), (24, 7), (30, 13), (30, 33), (11, 33)], True, 3.0)
    for x in (16, 20.5, 25): line(d, [(x, 12.5), (x, 17)], 2.4)
def others(d):
    circ(d, 15, 14, 5, 3.0); d.arc(P(5, 23, 25, 43), 180, 360, fill=255, width=int(3 * S))
    d.arc(P(21, 9, 31, 19), -100, 100, fill=255, width=int(3 * S)); d.arc(P(17, 23, 36, 43), 270, 360, fill=255, width=int(3 * S))

# ---- accueils des sources en ligne
def flame(d):                            # populaires, tendances
    poly(d, [(20.5, 7), (24, 12), (28.5, 17), (30, 22.5), (28.5, 28), (25, 31.5), (20, 33), (15, 31.5), (11.5, 28), (10, 22.5), (11.5, 17.5), (14.5, 14), (16, 18), (18.5, 16), (20, 12)])
    line(d, [(20, 22), (23, 25.5), (22.5, 28.5)], 2.2)
def search(d): circ(d, 18, 18, 8.4); line(d, [(24.4, 24.4), (31, 31)], 3.0)
def dice(d):
    poly(d, [(10, 10), (30, 10), (30, 30), (10, 30)], True, 2.6)
    for x, y in ((15.5, 15.5), (24.5, 15.5), (20, 20), (15.5, 24.5), (24.5, 24.5)): circ(d, x, y, 1.9, fill=True)
def heart(d):
    pts = []
    for k in range(40):
        a = 2 * math.pi * k / 40
        pts.append((20 + 0.70 * 16 * math.sin(a) ** 3, 19.5 - 0.70 * (13 * math.cos(a) - 5 * math.cos(2 * a) - 2 * math.cos(3 * a) - math.cos(4 * a))))
    poly(d, pts, True, 2.6)
def sprout(d):                           # artistes emergents : une pousse
    line(d, [(20, 32), (20, 19)]); line(d, [(12, 32), (28, 32)])
    poly(d, [(20, 24), (13, 23), (9, 18), (8.5, 13), (14, 13.5), (18.5, 17)]); poly(d, [(20, 19), (21.5, 12.5), (26, 9), (31.5, 8.5), (31, 14), (27, 18)])
# ---- familles de styles, dans l'ordre des LF_* de listen.h
def guitar(d):
    circ(d, 14.5, 26, 6.6, fill=True); circ(d, 19.2, 21, 5.0, fill=True); circ(d, 16.6, 23.7, 2.6, 0, True)
    e = P(14.6, 21.6, 19, 26); d.ellipse(e, fill=0)
    line(d, [(21.5, 18.5), (29.5, 10.5)], 2.8); line(d, [(28, 8), (32, 12)], 3.0)
def mic(d):
    circ(d, 25.5, 14.5, 6); line(d, [(20.5, 11.5), (28.5, 19.5)], 2.0); line(d, [(20, 17), (10, 29.5), (11, 30.5), (23, 20)], 2.6)
def vinyl(d):
    circ(d, 20, 20, 11.5); circ(d, 20, 20, 4.2); circ(d, 20, 20, 1.3, fill=True); d.arc(P(12, 12, 28, 28), 190, 260, fill=255, width=int(1.8 * S))
def cassette(d):
    poly(d, [(7.5, 11), (32.5, 11), (32.5, 29.5), (7.5, 29.5)]); circ(d, 14.5, 19, 2.8, 2.2); circ(d, 25.5, 19, 2.8, 2.2); line(d, [(13, 29), (15, 25.5), (25, 25.5), (27, 29)], 2.2)
def disco(d):
    line(d, [(20, 6), (20, 11)]); circ(d, 20, 21.5, 10.5); ell(d, 20, 21.5, 4.4, 10.5, 1.8)
    line(d, [(10.5, 18), (29.5, 18)], 1.8); line(d, [(10.5, 25), (29.5, 25)], 1.8)
def notes(d):
    line(d, [(15.5, 28), (15.5, 11.5), (29.5, 9), (29.5, 25.5)]); line(d, [(15.5, 16), (29.5, 13.5)], 2.2)
    d.ellipse(P(8.5, 25.5, 16.6, 31.5), fill=255); d.ellipse(P(22.5, 23, 30.6, 29), fill=255)
def drop(d):
    poly(d, [(20, 7.5), (25.5, 15.5), (28.5, 21.5), (28, 26.5), (25, 30.5), (20, 32), (15, 30.5), (12, 26.5), (11.5, 21.5), (14.5, 15.5)])
    d.arc(P(15.5, 19, 25, 28.5), 95, 170, fill=255, width=int(2.0 * S))
def piano(d):
    poly(d, [(8.5, 10.5), (31.5, 10.5), (31.5, 29.5), (8.5, 29.5)])
    for x in (16.2, 23.8): line(d, [(x, 12), (x, 20)], 3.8); line(d, [(x, 20), (x, 29)], 1.8)
def moonline(d):
    im = Image.new("L", (N * S, N * S), 0); e = ImageDraw.Draw(im); moon(e)
    d.bitmap((0, 0), im, fill=255)
def cup(d):
    poly(d, [(10, 16), (26, 16), (25, 28), (22, 31), (14, 31), (11, 28)]); d.arc(P(22, 17.5, 32.5, 27), -95, 110, fill=255, width=int(W * S))
    line(d, [(15, 8), (15, 11.5)]); line(d, [(21, 8), (21, 11.5)])
def leaf(d):
    poly(d, [(31, 8.5), (31, 18), (28, 25), (22, 28.5), (15.5, 27.5), (12.5, 23), (13.5, 16.5), (19, 11), (25, 9)]); line(d, [(8.5, 32), (15, 25.5), (24, 16)])
def shades(d):                           # funk : lunettes de soleil
    line(d, [(6.5, 15), (33.5, 15)], 2.8)
    for x in (8, 21.5): poly(d, [(x, 15), (x + 10.5, 15), (x + 9.5, 21), (x + 6.5, 24), (x + 3.5, 23.5), (x + 1, 20.5)]); d.polygon(P(x, 15, x + 10.5, 15, x + 9.5, 21, x + 6.5, 24, x + 3.5, 23.5, x + 1, 20.5), fill=255)
def pick(d):                             # punk : mediator
    poly(d, [(11, 9.5), (20, 7.5), (29, 9.5), (32, 13), (30.5, 19), (26, 26.5), (21.5, 32), (18.5, 32), (14, 26.5), (9.5, 19), (8, 13)])
    line(d, [(17, 14.5), (23, 20.5)], 2.6); line(d, [(23, 14.5), (17, 20.5)], 2.6)
def horseshoe(d):
    d.arc(P(10, 8, 30, 28), 150, 390, fill=255, width=int(4.6 * S)); line(d, [(12.9, 23.5), (15, 31)], 4.4); line(d, [(27.1, 23.5), (25, 31)], 4.4)
def maraca(d):
    ell(d, 23.5, 15, 7.4, 7.4); line(d, [(18, 20.5), (9.5, 30.5)], 3.6)
    for x, y in ((21.5, 14), (25.5, 12.5), (25, 17)): circ(d, x, y, 1.2, fill=True)
def clap(d):
    poly(d, [(8.5, 17.5), (31.5, 17.5), (31.5, 31), (8.5, 31)]); poly(d, [(8.5, 17), (7.5, 12), (29.5, 7.5), (31, 12.5)])
    for x in (13.5, 20.5): line(d, [(x, 15.5), (x + 2.6, 9.6)], 2.4)
FAM = [("POP", star), ("ROCK", guitar), ("ELECTRO", wave), ("HIPHOP", mic), ("RNB", vinyl), ("INDIE", cassette), ("DANCE", disco), ("JAZZ", notes),
       ("BLUES", drop), ("CLASSICAL", piano), ("AMBIENT", moonline), ("CHILL", cup), ("FOLK", leaf), ("FUNK", shades), ("REGGAE", sun), ("METAL", bolt),
       ("PUNK", pick), ("COUNTRY", horseshoe), ("LATIN", maraca), ("WORLD", globe), ("SOUNDTRACK", clap)]

ICONS = [("R_JAM", globe), ("R_AU", wave), ("R_NET", network), ("R_ART", artist), ("R_ALB", album), ("R_GEN", genre), ("R_TIT", titre),
         ("R_PL", playlist), ("R_NEW", added), ("R_HIST", played), ("R_DIR", folder), ("R_NAVI", home_server), ("RL_TOP", star), ("R_TAGS", tag), ("R_SUG", bulb),
         ("FLAME", flame), ("SEARCH", search), ("DICE", dice), ("HEART", heart), ("SPROUT", sprout)] + [("F_" + n, f) for n, f in FAM]
SN = 30                                                  # titres des Reglages : plus petites, traits un peu epaissis
SICONS = [("SI_GLOBE", globe), ("SI_WIFI", wifi), ("SI_SUN", sun), ("SI_HEAD", headphones), ("SI_BOOKS", books), ("SI_POWER", power),
          ("SI_GEAR", gear), ("SI_BATT", battery), ("SI_DEVICE", device), ("SI_FLASK", flask), ("SI_CHIP", chip),
          ("SI_OUT", output), ("SI_FILTER", funnel), ("SI_LEVELS", levels), ("SI_EQ", sliders), ("SI_LINE", speaker), ("SI_COAX", rca),
          ("SI_SHARP", curve_sharp), ("SI_SOFT", curve_soft), ("SI_MINPH", impulse),
          ("SI_BT", bluetooth), ("SI_THEME", palette), ("SI_CAP", volcap), ("SI_SORT", sortaz), ("SI_USER", artist), ("SI_RADIO", tower),
          ("SI_WAIT", hourglass), ("SI_PICTURE", picture), ("SI_TRASH", trash), ("SI_FOLDER", folder), ("SI_RESUME", resume), ("SI_MOON", moon),
          ("SI_WIFIOFF", wifioff), ("SI_CLOCK", played), ("SI_REFRESH", refresh), ("SI_INFO", info), ("SI_BOLT", bolt), ("SI_SHEET", sheet_),
          ("SI_GAUGE", gauge), ("SI_UPLOAD", upload), ("SI_UTURN", uturn), ("SI_EYE", eye), ("SI_LANG", bubble)]
out = ["/* icons.h : GENERE par tools/gen_icons.py : ne pas editer. Icones en A8 (couverture), teintees par image_recolor. */",
       "#ifndef ICONS_H", "#define ICONS_H", "#include <stdint.h>"]
sheet = Image.new("RGB", (max(len(ICONS), len(SICONS)) * 48 * 3 + 8, 2 * 48 * 3 + 24), (0x1C, 0x1C, 0x1C))
for row, (prefix, n, icons, thick, comment) in enumerate((
        ("ICON", N, ICONS, 0, "menu de la bibliotheque : jamendo, audius, reseau, artistes, albums, genres, titres, playlists, ajoutes, joues, dossiers, navidrome, radios les plus ecoutees, tags, suggestions, accueils des sources en ligne, familles de styles (LF_*)"),
        ("SICON", SN, SICONS, 5, "titres des Reglages, dans l'ordre des SI_* de ui.c"))):
    out += [f"#define {prefix}_PX {n}", f"#define {prefix}_N {len(icons)}", f"/* {comment} */",
            f"static const uint8_t {prefix}_DATA[{prefix}_N][{prefix}_PX * {prefix}_PX] = {{"]
    if prefix == "ICON": out.insert(-1, "enum { " + ", ".join("ICO_" + name.replace("R_", "", 1) if name.startswith("R_") else "ICO_" + name for name, _ in icons) + " };")
    for i, (name, fn) in enumerate(icons):
        im = new(); fn(ImageDraw.Draw(im))
        if thick: im = im.filter(ImageFilter.MaxFilter(thick))
        im = im.resize((n, n), Image.LANCZOS)
        b = im.tobytes()
        out.append("  { /* %s */" % name)
        for r in range(n): out.append("    " + ",".join(str(v) for v in b[r * n:(r + 1) * n]) + ",")
        out.append("  },")
        tile = Image.new("RGB", (n, n), (0x2C, 0x2C, 0x2C)); col = Image.new("RGB", (n, n), (0xE6, 0xE8, 0xED))
        tile.paste(col, (0, 0), im)
        sheet.paste(tile.resize((n * 3, n * 3), Image.NEAREST), (8 + i * 48 * 3, 12 + row * 48 * 3))
    out.append("};")
BN = 24                                                  # liens des fiches d'artistes, dans l'ordre des BI_* de mb.h
BICONS = [("BI_SITE", globe)] + [("BI_" + n.upper(), n) for n in BRANDS] + [("BI_CARD", sdcard), ("BI_OTHERS", others), ("BI_NAVI", home_server), ("BI_WAVE", wave), ("BI_REFRESH", refresh)]
out += [f"#define BICON_PX {BN}", f"#define BICON_N {len(BICONS)}", "static const uint8_t BICON_DATA[BICON_N][BICON_PX * BICON_PX] = {"]
bsheet = Image.new("L", (len(BICONS) * 80, 80))
for i, (name, fn) in enumerate(BICONS):
    if isinstance(fn, str): im = brand(fn)
    else: im = new(); fn(ImageDraw.Draw(im)); im = im.filter(ImageFilter.MaxFilter(5)).crop((40, 40, 280, 280))
    im = im.resize((BN, BN), Image.LANCZOS); b = im.tobytes()
    bsheet.paste(im.resize((72, 72), Image.NEAREST), (i * 80 + 4, 4))
    out.append("  { /* %s */ " % name + ",".join(str(v) for v in b) + " },")
out.append("};")
bsheet.save("snaps/icones_liens.png")
# grand casque de l'annonce de connexion : arceau, branches, coques et coussinets
HN = 96
def big_head():
    k = 8
    im = Image.new("L", (HN * k, HN * k), 0); d = ImageDraw.Draw(im)
    q = lambda *v: [int(round(x * k)) for x in v]
    d.arc(q(13, 9, 83, 87), 180, 360, fill=255, width=7 * k)                         # arceau
    d.arc(q(23.5, 19.5, 72.5, 76.5), 205, 335, fill=150, width=int(3.5 * k))         # bandeau, en retrait
    for m in (0, 1):
        x = lambda a, b: (96 - b, 96 - a) if m else (a, b)
        a, b = x(13, 20); d.rectangle(q(a, 47, b, 58), fill=255)                     # branche
        a, b = x(7, 23); d.rounded_rectangle(q(a, 51, b, 85), radius=7 * k, fill=255)   # coque
        a, b = x(25.5, 33); d.rounded_rectangle(q(a, 49, b, 87), radius=int(3.7 * k), fill=170)    # coussinet
    return im.resize((HN, HN), Image.LANCZOS)
hp = big_head()
out += [f"#define HP_PX {HN}", "static const uint8_t HP_DATA[HP_PX * HP_PX] = {" + ",".join(str(v) for v in hp.tobytes()) + "};"]
hp.resize((288, 288)).save("snaps/icone_casque.png")
out.append("#endif")
open("icons.h", "w").write("\n".join(out) + "\n")
sheet.save("snaps/icones_biblio.png")
print("icons.h", len(ICONS), "+", len(SICONS), "icones")
