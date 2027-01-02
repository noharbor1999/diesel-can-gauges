#!/usr/bin/env python3
"""Builds index.html, the truck gauges build guide, next to this file.

Run:  python make_guide.py
No dependencies. Every drawing is inline SVG made by the functions below, so a
step's BEFORE and AFTER pictures always come from the same coordinates.

Where the facts come from:
  hub pins            firmware/gauge3_v1/hub/hub.ino (PIN_*) and README section 3
  screen 12-pin plug  Waveshare ESP32-S3-Touch-LCD-2.1 Rev2.0 schematic (J9) and
                      the wire colours seen on the supplied cable
  converter           labels printed on the back of the DSN-MINI-360 (MP2307DN)
  CAN / EGT boards    the labels printed on the boards
  hub pin ORDER       the standard ESP32-S3-DevKitC-1 layout (not yet checked
                      against the actual hub board)
"""
import html
import math
import os


def E(s):
    return html.escape(str(s), quote=True)


def n(v):
    return f'{v:.1f}'.rstrip('0').rstrip('.')


class Fig:
    def __init__(self, w, h, label, top=0):
        self.w, self.h, self.label, self.e, self.top = w, h, label, [], top

    def add(self, s):
        self.e.append(s)
        return self

    def rect(self, x, y, w, h, cls='part', rx=3, rot=None):
        t = f' transform="rotate({n(rot)} {n(x + w / 2)} {n(y + h / 2)})"' if rot else ''
        return self.add(f'<rect x="{n(x)}" y="{n(y)}" width="{n(w)}" height="{n(h)}" rx="{n(rx)}" class="{cls}"{t}/>')

    def crect(self, cx, cy, w, h, cls='part', rx=3, rot=None):
        return self.rect(cx - w / 2, cy - h / 2, w, h, cls, rx, rot)

    def circle(self, cx, cy, r, cls='part'):
        return self.add(f'<circle cx="{n(cx)}" cy="{n(cy)}" r="{n(r)}" class="{cls}"/>')

    def path(self, d, cls):
        return self.add(f'<path d="{d}" class="{cls}"/>')

    def text(self, x, y, s, cls='', anchor='start', rot=None):
        t = f' transform="rotate({n(rot)} {n(x)} {n(y)})"' if rot is not None else ''
        c = f' class="{cls}"' if cls else ''
        return self.add(f'<text x="{n(x)}" y="{n(y)}" text-anchor="{anchor}"{c}{t}>{E(s)}</text>')

    def pad(self, x, y, hot=False, dim=False, r=4.6):
        return self.circle(x, y, r, 'pad' + (' hot' if hot else '') + (' dim' if dim else ''))

    def wire(self, pts, kind='pos', state='old', halo=True):
        d = 'M' + ' L'.join(f'{n(x)} {n(y)}' for x, y in pts)
        if halo:
            self.path(d, 'halo')
        return self.path(d, f'w {kind} {state}')

    def curve(self, d, kind, state, halo=True):
        if halo:
            self.path(d, 'halo')
        return self.path(d, f'w {kind} {state}')

    def dot(self, x, y, state='old'):
        return self.circle(x, y, 3.9, f'dot {state}')

    def chip(self, x, y, s, state='', anchor='middle'):
        w = len(s) * 6.65 + 12
        x0 = x - w / 2 if anchor == 'middle' else (x if anchor == 'start' else x - w)
        self.rect(x0, y - 9, w, 18, ('chip ' + state).strip(), 3)
        return self.text(x0 + w / 2, y + 3.8, s, 'tb' if state else '', 'middle')

    def arrow(self, x, y, d, cls='ah'):
        a = {'r': [(0, 0), (-9, -4.5), (-9, 4.5)], 'l': [(0, 0), (9, -4.5), (9, 4.5)],
             'd': [(0, 0), (-4.5, -9), (4.5, -9)], 'u': [(0, 0), (-4.5, 9), (4.5, 9)]}[d]
        pts = ' '.join(f'{n(x + dx)},{n(y + dy)}' for dx, dy in a)
        return self.add(f'<polygon points="{pts}" class="{cls}"/>')

    def svg(self, cls=''):
        c = f' class="{cls}"' if cls else ''
        return (f'<svg viewBox="0 {n(self.top)} {n(self.w)} {n(self.h - self.top)}" role="img" aria-label="{E(self.label)}"{c}>'
                + ''.join(self.e) + '</svg>')


# ---------------------------------------------------------------- parts

def converter(f, x, y, w, h, big=False):
    """Green 12 V to 5 V converter, seen from the printed side (the back): IN on the left, OUT on the right."""
    f.rect(x, y, w, h, 'part', 4)
    p = {'in+': (x + 13, y + 14), 'in-': (x + 13, y + h - 14), 'out+': (x + w - 13, y + 14), 'out-': (x + w - 13, y + h - 14)}
    f.text(x + 23, y + 18, 'IN+', 'tb')
    f.text(x + 23, y + h - 10, 'IN−', 'tb')
    f.text(x + w - 23, y + 18, 'OUT+', 'tb', 'end')
    f.text(x + w - 23, y + h - 10, 'OUT−', 'tb', 'end')
    cx, cy = x + w / 2, y + h / 2
    if big:
        f.text(cx, cy - 6, 'DSN-MINI-360', 'tm', 'middle')
        f.path(f'M{n(cx - 26)} {n(cy + 12)} L{n(cx + 18)} {n(cy + 12)}', 'flow')
        f.arrow(cx + 28, cy + 12, 'r')
    else:
        f.path(f'M{n(cx - 14)} {n(cy + 4)} L{n(cx + 6)} {n(cy + 4)}', 'flow')
        f.arrow(cx + 15, cy + 4, 'r')
    return p


def pads(f, p, hot=False):
    for xy in p.values():
        f.pad(xy[0], xy[1], hot)


# ---------------------------------------------------------------- step 1: converter check

def conv_fig(after):
    f = Fig(460, 300, 'The converter from its printed side with 12 volts on the input and a meter reading 5 volts on the output'
            if after else 'The converter from its printed side: IN plus and IN minus on one end, OUT plus and OUT minus on the other')
    f.top, f.h = 52, 242
    f.text(153, 78, '12 V IN', 'tt', 'middle')
    f.text(307, 78, '5 V OUT', 'tt', 'middle')
    p = converter(f, 140, 92, 180, 116, big=True)
    f.text(230, 228, 'printed side (the back)', 'tm', 'middle')
    if after:
        f.rect(12, 112, 76, 76, 'part', 4)
        f.text(44, 146, '12 V', 'tb', 'middle')
        f.text(44, 161, 'supply', 'tm', 'middle')
        f.text(66, 128, '+', 'tb', 'middle')
        f.text(66, 180, '−', 'tb', 'middle')
        f.wire([(78, 124), (116, 124), (116, p['in+'][1]), p['in+']], 'pos', 'new')
        f.wire([(78, 176), (116, 176), (116, p['in-'][1]), p['in-']], 'gnd', 'new')
        f.rect(368, 100, 84, 100, 'part', 6)
        f.rect(376, 108, 68, 30, 'disp', 3)
        f.text(410, 129, '5.0 V', 'tbig', 'middle')
        f.text(410, 190, 'METER', 'tm', 'middle')
        f.wire([p['out+'], (342, p['out+'][1]), (342, 154), (368, 154)], 'sig', 'new')
        f.wire([p['out-'], (342, p['out-'][1]), (342, 172), (368, 172)], 'sig', 'new')
        f.pad(78, 124)
        f.pad(78, 176)
        f.chip(410, 222, '4.9 to 5.2 V', 'new')
    pads(f, p, hot=True)
    return f.svg()


# ---------------------------------------------------------------- step 2: the screen plug

PLUG = [  # number, name in the Waveshare schematic, wire colour on the supplied cable
    (1, 'GND', 'black'), (2, '5V IN', 'red'), (3, 'D−', 'green'), (4, 'D+', 'yellow'),
    (5, 'GND', 'black'), (6, '3V3 OUT', 'red'), (7, 'SCL', 'brown'), (8, 'SDA', 'orange'),
    (9, 'TXD', 'green'), (10, 'RXD', 'blue'), (11, 'n/c', 'purple'), (12, 'GPIO0', 'grey'),
]


def screen_fig(after):
    f = Fig(460, 400, 'Back of a screen with the two end wires of the 12-wire cable pulled out and named ground and 5 volts in'
            if after else 'Back of a screen: the 12-wire cable sits in the long socket beside the BAT socket and the BOOT button')
    cx, cy, R, S = 215, 205, 165, 0.311

    def m(x, y):  # photo pixels to drawing
        return (cx + (x - 690) * S, cy + (y - 990) * S)

    f.circle(cx, cy, R, 'part')
    f.rect(150, 268, 130, 62, 'tape', 2)
    x, y = m(680, 1130)
    f.crect(x, y, 112, 15, 'part2', 2)
    bx, by = m(360, 860)
    f.crect(bx, by, 32, 18, 'part2', 2)
    f.text(bx, by + 23, 'BAT', 'tb', 'middle')
    x, y = m(215, 850)
    f.crect(x, y, 12, 9, 'part2', 1)
    f.text(x - 5, y - 10, 'BOOT', 'ts')
    x, y = m(215, 965)
    f.crect(x, y, 12, 9, 'part2', 1)
    f.text(x, y + 16, 'RST', 'ts', 'middle')
    x, y = m(225, 1080)
    f.crect(x, y + 6, 10, 28, 'part2', 2)
    x, y = m(300, 1370)
    f.crect(x, y, 30, 19, 'part2', 4, 35)
    f.text(x + 22, y - 12, 'USB', 'tb')
    x, y = m(1040, 1370)
    f.crect(x, y, 30, 19, 'part2', 4, -35)
    f.text(x - 22, y - 12, 'UART', 'tb', 'end')
    x, y = m(1000, 690)
    f.crect(x, y, 76, 58, 'part2', 4, 30)
    f.text(x, y + 4, 'SD', 'tm', 'middle')
    for yy in (950, 1090):
        x, y = m(1170, yy)
        f.crect(x, y, 16, 24, 'part2', 2)
    for px, py in ((230, 760), (1140, 800), (390, 1410), (940, 1440)):
        x, y = m(px, py)
        f.circle(x, y, 7, 'hole')
        f.circle(x, y, 3, 'part2')

    ang = math.radians(33)
    u = (math.cos(ang), -math.sin(ang))   # along the socket, from pin 1 to pin 12
    nn = (-u[1], u[0])                    # across it, toward the middle of the board
    c = m(395, 640)
    f.crect(c[0], c[1], 72, 22, 'part', 2, -33)
    f.crect(c[0] + 15 * nn[0], c[1] + 15 * nn[1], 62, 10, 'part2', 2, -33)
    f.text(c[0] - 46 * u[0] - 4, c[1] - 46 * u[1] + 4, '1', 'tn', 'middle')
    f.text(c[0] + 45 * u[0] + 2, c[1] + 45 * u[1], '12', 'tn', 'middle')

    def ex(k):
        t = (k - 6.5) * 5.0
        return (c[0] + t * u[0] + 21 * nn[0], c[1] + t * u[1] + 21 * nn[1])

    d, perp, q0 = (0.8, -0.6), (0.6, 0.8), (408, 44)

    def rib(k):
        e = ex(k)
        q = (q0[0] + (6.5 - k) * 3.0 * perp[0], q0[1] + (6.5 - k) * 3.0 * perp[1])
        c1 = (e[0] + 62 * nn[0], e[1] + 62 * nn[1])
        c2 = (q[0] - 80 * d[0], q[1] - 80 * d[1])
        return f'M{n(e[0])} {n(e[1])} C{n(c1[0])} {n(c1[1])} {n(c2[0])} {n(c2[1])} {n(q[0])} {n(q[1])}'

    for k in range(12, 2, -1):
        f.curve(rib(k), 'rib', '', halo=False)
    if not after:
        f.curve(rib(2), 'pos', 'new')
        f.curve(rib(1), 'gnd', 'new')
    else:
        ends = {1: (300, 372), 2: (352, 356)}
        for k in (2, 1):
            e, r = ex(k), ends[k]
            c1 = (e[0] + 80 * nn[0], e[1] + 80 * nn[1])
            c2 = (r[0] - 40, r[1] - 110)
            f.curve(f'M{n(e[0])} {n(e[1])} C{n(c1[0])} {n(c1[1])} {n(c2[0])} {n(c2[1])} {n(r[0])} {n(r[1])}',
                    'pos' if k == 2 else 'gnd', 'new')
        f.chip(300, 388, '1  GROUND', 'new')
        f.chip(358, 356, '2  +5 V IN', 'new', 'start')
    return f.svg()


def plug_fig():
    f = Fig(720, 214, 'The 12 wires of the screen plug in order, numbered from the BAT socket end: 1 ground, 2 five volts in, 6 a 3.3 volt output that must never be fed')
    f.text(60, 22, '◀ end beside the BAT socket and BOOT button', 'tb')
    f.text(660, 22, 'end toward the SD card ▶', 'tm', 'end')
    f.rect(60, 32, 600, 24, 'part', 3)
    f.rect(70, 56, 580, 13, 'part2', 2)

    def xk(k):
        return 95 + (k - 1) * 48.2

    f.rect(xk(1) - 24, 112, 96.4, 58, 'box new', 4)
    f.rect(xk(6) - 24, 112, 48.2, 58, 'box warn', 4)
    f.rect(xk(12) - 24, 112, 48.2, 58, 'box', 4)
    for k, name, colour in PLUG:
        x = xk(k)
        kind = 'gnd new' if k == 1 else 'pos new' if k == 2 else 'rib'
        f.path(f'M{n(x)} 69 L{n(x)} 108', 'w ' + kind)
        f.text(x, 130, str(k), 'tbig', 'middle')
        f.text(x, 148, name, 'tb' if k in (1, 2, 6, 12) else '', 'middle')
        f.text(x, 163, colour, 'ts tm', 'middle')
    f.chip((xk(1) + xk(2)) / 2, 190, 'USE THESE TWO', 'new')
    f.chip(xk(6), 190, 'NEVER FEED: 3.3 V OUT', 'warn')
    f.chip(xk(12) - 8, 190, 'KEEP OFF GROUND')
    return f.svg()


# ---------------------------------------------------------------- step 3: three screens on one converter

def screens_join_fig(after):
    f = Fig(460, 330, 'Converter B feeding all three screens: every 5 volt wire on OUT plus, every ground wire on OUT minus'
            if after else 'Converter B and the three screens, each with its two power wires, not yet joined')
    f.text(85, 108, 'CONVERTER B', 'tt', 'middle')
    p = converter(f, 20, 118, 130, 84)
    ys = (62, 165, 268)
    for i, y in enumerate(ys):
        f.circle(392, y, 34, 'part')
        f.rect(342, y - 19, 16, 38, 'part2', 2)
        f.text(396, y + 4, f'SCREEN {i + 1}', 'tb', 'middle')
        f.text(350, y - 6, '2', 'ts', 'middle')
        f.text(350, y + 12, '1', 'ts', 'middle')
    if after:
        op, om = p['out+'], p['out-']
        f.wire([op, (250, op[1])], 'pos', 'new', halo=False)
        f.wire([(340, ys[0] - 9), (250, ys[0] - 9), (250, ys[2] - 9), (340, ys[2] - 9)], 'pos', 'new', halo=False)
        f.wire([(250, ys[1] - 9), (340, ys[1] - 9)], 'pos', 'new', halo=False)
        f.wire([om, (290, om[1])], 'gnd', 'new')
        f.wire([(340, ys[0] + 9), (290, ys[0] + 9), (290, ys[2] + 9), (340, ys[2] + 9)], 'gnd', 'new')
        f.wire([(290, ys[1] + 9), (340, ys[1] + 9)], 'gnd', 'new')
        for x, y in ((250, op[1]), (250, ys[1] - 9)):
            f.dot(x, y, 'new')
        for x, y in ((290, om[1]), (290, ys[1] + 9)):
            f.dot(x, y, 'new')
    f.pad(*p['in+'])
    f.pad(*p['in-'])
    f.pad(*p['out+'], hot=True)
    f.pad(*p['out-'], hot=True)
    for y in ys:
        f.pad(340, y - 9, hot=True, r=4)
        f.pad(340, y + 9, hot=True, r=4)
    return f.svg()


def faces_fig(kind):
    f = Fig(460, 168, 'What the three screens show')
    if kind == 'nosignal':
        rows = [('NO SIGNAL', '', ''), ('NO SIGNAL', '', ''), ('NO SIGNAL', '', '')]
    else:
        rows = [('EGT', '72', '°F'), ('BOOST', '– –', 'NO CAN'), ('RAIL', '– –', 'NO CAN')]
    for i, (top, big, low) in enumerate(rows):
        x = 80 + i * 150
        f.circle(x, 84, 66, 'face')
        f.circle(x, 84, 58, 'facering')
        if big:
            f.text(x, 60, top, 'ft', 'middle')
            f.text(x, 96, big, 'ft fbig', 'middle')
            f.text(x, 118, low, 'ft', 'middle')
        else:
            f.text(x, 89, top, 'ft fmid', 'middle')
        f.text(x, 164, f'screen {i + 1}', 'tm', 'middle')
    return f.svg()


# ---------------------------------------------------------------- steps 4 to 7: the hub

HUB_PINS = ['GND', '5V', '14', '13', '12', '11', '10', '9', '46', '3', '8', '18', '17', '16', '15', '7', '6', '5', '4', 'RST', '3V3', '3V3']
HUB_USED = {0, 1, 3, 4, 6, 11, 12, 13, 17, 18, 20, 21}
MOD_PINS = {1: {20, 0, 18, 17}, 2: {21, 0, 3, 6, 4}, 3: {0, 11, 12, 13}, 4: {1, 0}}
HY = 312   # y of the hub's pin row
RAIL = 216  # y of the ground line


def hx(i):
    return 110 + 20 * i


def hub_fig(stage=5, after=False, full=False):
    """stage 1 CAN board, 2 EGT board, 3 knob, 4 converter A. full=True draws every wire in one colour."""
    names = {1: 'the CAN board', 2: 'the EGT board', 3: 'the knob', 4: 'converter A'}
    label = ('The hub with every wire: CAN board, EGT board, knob and converter A' if full else
             f'The hub with {names[stage]} ' + ('wired to it' if after else 'beside it, not yet wired'))
    f = Fig(620, 440, label)

    def state(mod):
        if full or mod < stage:
            return 'old'
        return 'new' if (mod == stage and after) else None

    def show(mod):
        return full or mod <= stage

    def hot(mod):
        return (not full) and mod == stage

    # the hub
    f.rect(90, 298, 460, 128, 'part', 5)
    f.rect(81, 352, 20, 14, 'part2', 2)
    f.rect(81, 384, 20, 14, 'part2', 2)
    f.text(107, 363, 'USB', 'ts tm')
    f.text(107, 395, 'USB', 'ts tm')
    f.rect(396, 350, 138, 48, 'part2', 3)
    f.text(465, 378, 'ESP32-S3', 'tm', 'middle')
    f.text(250, 388, 'HUB', 'tt tth', 'middle')
    for i, name in enumerate(HUB_PINS):
        f.text(hx(i) - 3.6, 323, name, 'tb' if i in HUB_USED else 'ts tm', 'start', 90)

    conv = None
    if show(4):
        f.text(66, 20, 'CONVERTER A', 'tt', 'middle')
        conv = converter(f, 10, 112, 112, 72)
    if show(2):
        f.text(200, 20, 'EGT BOARD', 'tt', 'middle')
        f.rect(150, 90, 100, 106, 'part', 4)
        for hx_, hy_ in ((159, 101), (241, 101), (157, 150), (243, 150)):
            f.circle(hx_, hy_, 4, 'hole')
        f.rect(176, 78, 48, 26, 'part2', 2)
        f.circle(189, 91, 5.5, 'hole')
        f.circle(211, 91, 5.5, 'hole')
        f.text(172.5, 124, 'RED −', 'ts', 'start', -90)
        f.text(234, 132, 'YELLOW +', 'ts', 'start', -90)
        f.rect(187, 128, 26, 20, 'ic', 2)
        for k, name in enumerate(['GND', 'VCC', 'DO', 'CS', 'CLK']):
            f.text(166 + 17 * k + 3.6, 175, name, 'tb', 'start', -90)
    if show(3):
        f.text(338, 20, 'KNOB', 'tt', 'middle')
        f.rect(300, 100, 76, 70, 'part', 6)
        f.circle(338, 135, 20, 'part2')
        f.circle(338, 135, 11, 'hole')
        for x in (320, 338, 356):
            f.rect(x - 3, 168, 6, 12, 'part2', 1)
        for x in (326, 350):
            f.rect(x - 3, 90, 6, 12, 'part2', 1)
        f.text(338, 166, 'out mid out', 'ts tm', 'middle')
        f.text(338, 111, 'sw  sw', 'ts tm', 'middle')
    if show(1):
        f.text(468, 20, 'CAN BOARD', 'tt', 'middle')
        f.rect(410, 96, 116, 100, 'part', 4)
        f.circle(428, 113, 7, 'hole')
        f.circle(508, 113, 7, 'hole')
        f.rect(452, 104, 32, 22, 'ic', 2)
        f.rect(497, 130, 9, 5, 'part2', 1)
        f.text(510, 136, 'R2', 'ts tm')
        for k, name in enumerate(['3V3', 'GND', 'CTX', 'CRX', 'CANH', 'CANL']):
            f.text(422 + 17 * k + 3.6, 174, name, 'tb', 'start', -90)

    # wires. Order matters: a wire drawn later gets a white edge and so passes over the earlier ones.
    wires = [
        (1, 'gnd', [(439, 184), (439, RAIL), (110, RAIL), (110, HY)]),          # CAN GND, and the ground line to hub GND
        (2, 'pos', [(183, 184), (183, 232), (530, 232), (530, HY)]),            # EGT VCC to the second 3V3 pin
        (4, 'gnd', [(110, 172), (110, RAIL)]),                                  # converter OUT- to the ground line
        (4, 'pos', [(110, 124), (130, 124), (130, HY)]),                        # converter OUT+ to 5V
        (4, 'pos', [(22, 124), (22, 72)]),
        (4, 'gnd', [(22, 172), (22, 210)]),
        (2, 'gnd', [(166, 184), (166, RAIL)]),
        (2, 'sig', [(200, 184), (200, 250), (170, 250), (170, HY)]),            # DO to 13
        (2, 'sig', [(217, 184), (217, 268), (230, 268), (230, HY)]),            # CS to 10
        (2, 'sig', [(234, 184), (234, 284), (190, 284), (190, HY)]),            # CLK to 12
        (2, 'sig', [(189, 78), (189, 52)]),
        (2, 'sig', [(211, 78), (211, 52)]),
        (3, 'gnd', [(338, 178), (338, RAIL)]),                                  # knob middle pin
        (3, 'sig', [(320, 178), (320, 262), (350, 262), (350, HY)]),            # outer pin to 17
        (3, 'sig', [(356, 178), (356, 278), (370, 278), (370, HY)]),            # outer pin to 16
        (3, 'sig', [(326, 92), (326, 78), (288, 78), (288, 294), (330, 294), (330, HY)]),   # switch to 18
        (3, 'gnd', [(350, 92), (350, 70), (392, 70), (392, RAIL)]),             # other switch pin to ground
        (1, 'pos', [(422, 184), (422, 292), (510, 292), (510, HY)]),            # CAN 3V3 to the first 3V3 pin
        (1, 'sig', [(456, 184), (456, 252), (470, 252), (470, HY)]),            # CTX to 4
        (1, 'sig', [(473, 184), (473, 272), (450, 272), (450, HY)]),            # CRX to 5
        (1, 'sig', [(507, 184), (507, 204), (606, 204)]),                       # CANL to the OBD plug
        (1, 'sig', [(490, 184), (490, 212), (606, 212)]),                       # CANH to the OBD plug
    ]
    for mod, kind, pts in wires:
        s = state(mod)
        if s:
            f.wire(pts, kind, s)
    for mod, x in ((2, 166), (3, 338), (3, 392), (4, 110)):
        s = state(mod)
        if s:
            f.dot(x, RAIL, s)

    # pads last, on top of the wire ends
    hot_pins = set()
    for mod, pins in MOD_PINS.items():
        if hot(mod):
            hot_pins |= pins
    for i in range(22):
        f.pad(hx(i), HY, hot=i in hot_pins, dim=i not in HUB_USED)
        f.pad(hx(i), 414, dim=True)
    if show(4):
        pads(f, conv, hot(4))
        s = state(4)
        if s:
            f.chip(44, 62, '+12 V in', s if s == 'new' else '')
            f.chip(50, 220, '12 V ground', s if s == 'new' else '')
    if show(2):
        for k in range(5):
            f.pad(166 + 17 * k, 184, hot(2), r=4.2)
        s = state(2)
        if s:
            f.chip(200, 42, 'to the probe', s if s == 'new' else '')
    if show(3):
        for x in (320, 338, 356):
            f.pad(x, 178, hot(3), r=4)
        for x in (326, 350):
            f.pad(x, 92, hot(3), r=4)
    if show(1):
        for k in range(6):
            f.pad(422 + 17 * k, 184, hot(1), r=4.2)
        s = state(1)
        if s:
            f.chip(572, 176, 'to OBD plug', s if s == 'new' else '')
    return f.svg()


# ---------------------------------------------------------------- step 8 and the power diagram

def power_fig(stage):
    """0 the parts, 1 the 12 V feed wired, 2 the whole power diagram with hub and screens."""
    label = {0: 'Fuse tap, two diodes and both converters, not yet wired',
             1: 'The 12 volt feed: fuse tap, protection diode to ground, diode in line, then both converter inputs',
             2: 'Power diagram: 12 volts from a fuse tap through two diodes to two converters, one for the hub and one for the three screens'}[stage]
    f = Fig(920 if stage == 2 else 660, 400, label)
    s = None if stage == 0 else ('new' if stage == 1 else 'old')

    f.rect(16, 58, 124, 54, 'part', 4)
    f.text(78, 80, 'FUSE TAP', 'tb', 'middle')
    f.text(78, 96, '2 A fuse', 'tm', 'middle')
    f.text(16, 50, 'key-on fuse slot', 'ts tm')
    f.text(469, 22, 'CONVERTER A', 'tt', 'middle')
    a = converter(f, 404, 30, 130, 80)
    f.text(469, 192, 'CONVERTER B', 'tt', 'middle')
    b = converter(f, 404, 200, 130, 80)
    f.text(268, 66, 'D1  1N5822', 'tb', 'middle')
    f.text(268, 110, 'stripe toward converters', 'ts tm', 'middle')
    f.text(212, 204, 'D2  1.5KE18A', 'tb')
    f.text(212, 218, 'stripe up, to +', 'ts tm')
    f.text(16, 362, 'RING TERMINAL', 'tb')
    f.text(16, 376, 'to bare metal', 'ts tm')

    if s:
        f.wire([(140, 85), (246, 85)], 'pos', s, halo=False)
        f.wire([(290, 85), (334, 85), (334, a['in+'][1]), a['in+']], 'pos', s, halo=False)
        f.wire([(334, 85), (334, b['in+'][1]), b['in+']], 'pos', s, halo=False)
        f.wire([(196, 85), (196, 186)], 'pos', s, halo=False)
        f.wire([(196, 230), (196, 330)], 'gnd', s, halo=False)
        f.wire([(50, 330), (372, 330), (372, a['in-'][1]), a['in-']], 'gnd', s)
        f.wire([(372, b['in-'][1]), b['in-']], 'gnd', s, halo=False)
        for x, y in ((196, 85), (334, 85), (196, 330), (372, b['in-'][1])):
            f.dot(x, y, s)

    # the two diodes as parts: a body with a stripe at the cathode end
    f.rect(246, 77, 44, 16, 'part2', 3)
    f.rect(279, 77, 5, 16, 'ic', 0)
    f.rect(188, 186, 16, 44, 'part2', 3)
    f.rect(188, 191, 16, 5, 'ic', 0)
    f.circle(40, 330, 10, 'part2')
    f.circle(40, 330, 4, 'hole')

    if stage < 2:
        for p, word in ((a, 'to hub'), (b, 'to screens')):
            f.wire([p['out+'], (566, p['out+'][1])], 'pos', 'old', halo=False)
            f.wire([p['out-'], (566, p['out-'][1])], 'gnd', 'old', halo=False)
            f.chip(574, (p['out+'][1] + p['out-'][1]) / 2, word, '', 'start')
    else:
        f.rect(640, 20, 130, 100, 'part', 5)
        f.text(722, 76, 'HUB', 'tt tth', 'middle')
        f.text(664, a['out+'][1] + 4, '5V', 'tb')
        f.text(664, a['out-'][1] + 4, 'GND', 'tb')
        f.wire([a['out+'], (652, a['out+'][1])], 'pos', 'old', halo=False)
        f.wire([a['out-'], (652, a['out-'][1])], 'gnd', 'old', halo=False)
        xs = (640, 752, 864)
        yp, ym = b['out+'][1], b['out-'][1]
        for i, x in enumerate(xs):
            f.circle(x, 300, 36, 'part')
            f.text(x, 304, f'SCREEN {i + 1}', 'tb', 'middle')
            f.text(x, 283, 'wire 2', 'ts tm', 'middle')
            f.text(x, 324, 'wire 1', 'ts tm', 'middle')
        f.wire([b['out+'], (xs[2], yp), (xs[2], 264)], 'pos', 'old', halo=False)
        f.wire([(xs[0], yp), (xs[0], 264)], 'pos', 'old', halo=False)
        f.wire([(xs[1], yp), (xs[1], 264)], 'pos', 'old', halo=False)
        f.wire([b['out-'], (572, ym), (572, 374), (xs[2], 374), (xs[2], 336)], 'gnd', 'old', halo=False)
        f.wire([(xs[0], 374), (xs[0], 336)], 'gnd', 'old', halo=False)
        f.wire([(xs[1], 374), (xs[1], 336)], 'gnd', 'old', halo=False)
        for x in xs[:2]:
            f.dot(x, yp)
            f.dot(x, 374)
        for x in xs:
            f.pad(x, 264, r=4)
            f.pad(x, 336, r=4)
        f.pad(652, a['out+'][1])
        f.pad(652, a['out-'][1])
        f.chip(706, 192, '2-wire cable up the pillar')
    pads(f, a, hot=(stage < 2))
    pads(f, b, hot=(stage < 2))
    if stage < 2:
        for p in (a, b):
            f.pad(*p['out+'])
            f.pad(*p['out-'])
    return f.svg()


# ---------------------------------------------------------------- step 10: the truck's socket

def obd_fig():
    f = Fig(460, 230, 'The truck diagnostic socket seen from the front: pin 6 is CAN high, pin 14 is CAN low, pin 5 is ground, pin 16 is not used')
    f.path('M60 52 L400 52 L368 176 L92 176 Z', 'part')
    top = [88 + k * 40.6 for k in range(8)]
    bot = [103 + k * 36.3 for k in range(8)]
    use = {5: 'GND', 6: 'CANH', 14: 'CANL'}
    for k, x in enumerate(top):
        num = k + 1
        f.crect(x, 90, 22, 24, 'box new' if num in use else 'hole', 2)
        f.text(x, 94, str(num), 'tb' if num in use else 'ts tm', 'middle')
    for k, x in enumerate(bot):
        num = k + 9
        f.crect(x, 138, 22, 24, 'box new' if num in use else ('box warn' if num == 16 else 'hole'), 2)
        f.text(x, 142, str(num), 'tb' if num in use or num == 16 else 'ts tm', 'middle')
    f.path(f'M{n(top[4])} 78 L{n(top[4])} 40 L212 40 L212 32', 'w sig new')
    f.path(f'M{n(top[5])} 78 L{n(top[5])} 32', 'w sig new')
    f.path(f'M{n(bot[5])} 150 L{n(bot[5])} 196', 'w sig new')
    f.chip(206, 22, '5 GROUND', 'new')
    f.chip(top[5] + 14, 22, '6 CANH', 'new')
    f.chip(bot[5] - 16, 206, '14 CANL', 'new')
    f.chip(bot[7] + 8, 206, '16 NOT USED', 'warn')
    return f.svg()


# ---------------------------------------------------------------- the overview

def overview_fig():
    f = Fig(920, 400, 'Overview: truck 12 volts through a fuse and two diodes to two converters. One feeds the hub, one feeds the three screens. CAN board, EGT board and knob go to the hub. The hub talks to the screens by radio.')

    def block(x, y, w, h, t1, t2=None):
        f.rect(x, y, w, h, 'part', 5)
        f.text(x + w / 2, y + h / 2 + (-2 if t2 else 4), t1, 'tb', 'middle')
        if t2:
            f.text(x + w / 2, y + h / 2 + 12, t2, 'ts tm', 'middle')

    def flow(pts, head, dash=False):
        f.path('M' + ' L'.join(f'{n(x)} {n(y)}' for x, y in pts), 'flow' + (' dash' if dash else ''))
        f.arrow(pts[-1][0], pts[-1][1], head)

    flow([(170, 49), (213, 49)], 'r')
    f.path('M365 49 L388 49', 'flow')
    flow([(388, 49), (388, 34), (408, 34)], 'r')
    flow([(388, 49), (388, 90), (408, 90)], 'r')
    flow([(560, 34), (688, 34)], 'r')
    flow([(560, 90), (675, 90), (675, 148)], 'd')
    flow([(170, 192), (213, 192)], 'r')
    flow([(365, 192), (598, 192)], 'r')
    flow([(170, 272), (213, 272)], 'r')
    flow([(365, 272), (598, 272)], 'r')
    flow([(365, 352), (598, 352)], 'r')
    flow([(750, 210), (830, 210), (830, 98)], 'u', dash=True)
    block(20, 24, 150, 50, 'TRUCK 12 V', 'key-on fuse slot')
    block(215, 24, 150, 50, 'FUSE + 2 DIODES', 'protection')
    block(410, 14, 150, 40, 'CONVERTER B', '12 V to 5 V')
    block(410, 70, 150, 40, 'CONVERTER A', '12 V to 5 V')
    f.rect(690, 6, 214, 90, 'part', 5)
    for i, x in enumerate((728, 797, 866)):
        f.circle(x, 42, 25, 'face')
        f.text(x, 47, str(i + 1), 'ft fmid', 'middle')
    f.text(797, 88, '3 SCREENS, pillar pod', 'tb', 'middle')
    f.rect(600, 150, 150, 230, 'part', 5)
    f.text(675, 262, 'HUB', 'tt tth', 'middle')
    f.text(675, 280, 'under the dash', 'ts tm', 'middle')
    block(20, 170, 150, 44, 'OBD-II PORT', 'pins 6, 14, 5')
    block(215, 170, 150, 44, 'CAN BOARD')
    block(20, 250, 150, 44, 'EGT PROBE', 'in the manifold')
    block(215, 250, 150, 44, 'EGT BOARD')
    block(215, 330, 150, 44, 'KNOB', 'on the dash')
    f.chip(625, 18, '5 V, 2 wires')
    f.chip(706, 124, '5 V')
    f.chip(482, 192, '2 data wires + 3.3 V')
    f.chip(482, 272, '3 data wires + 3.3 V')
    f.chip(482, 352, '3 wires')
    f.chip(838, 160, 'radio, no wires')
    return f.svg()


# ---------------------------------------------------------------- the page

CSS = r"""
:root{
  /* Layout: white manual sheets on a cool grey desk. One blue marks what a step adds. */
  --paper:#ffffff; --bg:#e6e9ed; --ink:#14181d; --muted:#59616c; --part:#eef1f4; --part2:#d3d9df;
  --accent:#0b57d0; --warn:#ffd84a; --old:#2b3138;
  --font-d:"Barlow Condensed","Arial Narrow",Arial,sans-serif;
  --font-b:"Barlow",system-ui,"Segoe UI",sans-serif;
  --font-m:"IBM Plex Mono",Consolas,"Courier New",monospace;
  color-scheme:light;
}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--ink);font-family:var(--font-b);font-size:17px;line-height:1.45}
main{max-width:1180px;margin:0 auto;padding:24px 16px 64px;display:flex;flex-direction:column;gap:20px}
.sheet{background:var(--paper);border:1.5px solid var(--ink);border-radius:6px;padding:24px clamp(16px,3vw,32px)}
h1,h2,h3,h4{font-family:var(--font-d);text-wrap:balance;margin:0;line-height:1.05}
h1{font-size:clamp(40px,7vw,68px);font-weight:700;letter-spacing:.01em;text-transform:uppercase}
h2{font-size:34px;font-weight:700;text-transform:uppercase;letter-spacing:.02em}
h3{font-size:24px;font-weight:600;letter-spacing:.02em}
h4{font-size:19px;font-weight:700;letter-spacing:.08em;text-transform:uppercase}
p{margin:0;max-width:66ch}
.lede{font-size:21px;margin-top:10px}
.meta{font-family:var(--font-m);font-size:13px;color:var(--muted);margin-top:14px}
.stack{display:flex;flex-direction:column;gap:16px}
.rules{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,235px),1fr));gap:12px;margin-top:4px}
.rule{border:1.5px solid var(--ink);border-radius:5px;padding:12px 14px;display:flex;flex-direction:column;gap:6px}
.rule b{font-family:var(--font-d);font-size:23px;letter-spacing:.03em;text-transform:uppercase;line-height:1.05}
.rule .no{font-family:var(--font-m);font-size:13px;color:var(--muted)}
.rule.stop{background:repeating-linear-gradient(135deg,var(--warn) 0 10px,#ffe680 10px 20px)}
.legend{display:flex;flex-wrap:wrap;gap:8px 22px;font-size:15px;align-items:center}
.legend span{display:inline-flex;align-items:center;gap:8px}
.legend svg{width:46px;height:14px;flex:none}
table{border-collapse:collapse;width:100%;font-size:16px}
th,td{text-align:left;padding:8px 10px;border-bottom:1px solid #c4cad1;vertical-align:top}
th{font-family:var(--font-d);font-size:17px;letter-spacing:.08em;text-transform:uppercase;border-bottom:1.5px solid var(--ink)}
td.q{font-family:var(--font-m);font-variant-numeric:tabular-nums;white-space:nowrap}
.scroll{overflow-x:auto}
.scroll table{min-width:640px}
.tag{display:inline-block;font-family:var(--font-m);font-size:12px;font-weight:600;letter-spacing:.04em;padding:3px 8px;border:1.5px solid var(--ink);border-radius:3px;white-space:nowrap}
.tag.seen{background:var(--ink);color:var(--paper)}
.tag.listed{background:var(--paper)}
.tag.get{background:var(--paper);border-style:dashed}
.tag.unseen{background:repeating-linear-gradient(135deg,var(--paper) 0 5px,#cfd5db 5px 10px)}
.step{display:flex;flex-direction:column;gap:16px}
.stephead{display:flex;align-items:center;gap:16px;flex-wrap:wrap}
.num{font-family:var(--font-d);font-weight:700;font-size:76px;line-height:.8;min-width:1.1ch}
.stephead .t{display:flex;flex-direction:column;gap:6px;flex:1 1 260px}
.pair{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,430px),1fr));gap:14px}
.pair.big{grid-template-columns:repeat(auto-fit,minmax(min(100%,640px),1fr))}
.pair.big .panel{overflow-x:auto}
.pair.big svg{min-width:600px}
figure{margin:0}
.panel{border:1.5px solid var(--ink);border-radius:5px;padding:30px 8px 8px;position:relative;background:var(--paper)}
.panel.after{border-color:var(--accent);border-width:2.5px}
.ba{position:absolute;top:0;left:0;font-family:var(--font-d);font-weight:700;font-size:16px;letter-spacing:.12em;text-transform:uppercase;padding:3px 12px 4px;background:var(--ink);color:var(--paper);border-radius:3px 0 5px 0}
.panel.after .ba{background:var(--accent)}
.wide{border:1.5px solid var(--ink);border-radius:5px;padding:10px;overflow-x:auto}
.wide svg{min-width:680px}
.narrow{max-width:520px}
.cap{font-size:15px;color:var(--muted)}
.notes{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,270px),1fr));gap:12px}
.note{border:1.5px solid var(--ink);border-radius:5px;padding:12px 14px;display:flex;flex-direction:column;gap:6px}
.note ul{margin:0;padding-left:1.1em;display:flex;flex-direction:column;gap:5px}
.note.check{border-color:var(--accent);border-width:2.5px}
.note.check h4{color:var(--accent)}
.note.never{background:repeating-linear-gradient(135deg,var(--warn) 0 10px,#ffe680 10px 20px)}
code,.mono{font-family:var(--font-m);font-size:.88em}
.open li{margin-bottom:6px}
svg{display:block;width:100%;height:auto;font-family:var(--font-m)}
svg text{font-size:11px;fill:var(--ink)}
svg .tb{font-weight:600}
svg .tm{fill:var(--muted)}
svg .ts{font-size:9px}
svg .tn{fill:var(--accent);font-weight:700;font-size:13px}
svg .tt{font-family:var(--font-d);font-size:16px;font-weight:700;letter-spacing:.07em}
svg .tth{font-size:24px}
svg .tbig{font-size:17px;font-weight:600}
svg .part{fill:var(--part);stroke:var(--ink);stroke-width:1.5}
svg .part2{fill:var(--part2);stroke:var(--ink);stroke-width:1.2}
svg .tape{fill:#dfe3e8;stroke:#9aa1ab;stroke-width:1}
svg .ic{fill:var(--ink)}
svg .disp{fill:var(--paper);stroke:var(--ink);stroke-width:1.2}
svg .hole{fill:var(--paper);stroke:var(--ink);stroke-width:1.1}
svg .pad{fill:var(--paper);stroke:var(--ink);stroke-width:1.4}
svg .pad.dim{stroke:#a3aab3;stroke-width:1}
svg .pad.hot{stroke:var(--accent);stroke-width:2.8}
svg .w{fill:none;stroke-linecap:round;stroke-linejoin:round;stroke:var(--old)}
svg .w.new{stroke:var(--accent)}
svg .w.pos{stroke-width:2.5}
svg .w.gnd{stroke-width:2.5;stroke-dasharray:7 4.5}
svg .w.sig{stroke-width:1.6}
svg .w.new.pos,svg .w.new.gnd{stroke-width:3.2}
svg .w.new.sig{stroke-width:2.3}
svg .w.rib{stroke:#8d949e;stroke-width:1.6}
svg .halo{fill:none;stroke:var(--paper);stroke-width:7.5;stroke-linecap:butt;stroke-linejoin:round}
svg .dot.old{fill:var(--old)}
svg .dot.new{fill:var(--accent)}
svg .chip{fill:var(--paper);stroke:var(--ink);stroke-width:1.1}
svg .chip.new{stroke:var(--accent);stroke-width:2}
svg .chip.warn{fill:var(--warn);stroke-width:1.6}
svg .box{fill:none;stroke:var(--ink);stroke-width:1.3}
svg .box.new{stroke:var(--accent);stroke-width:2.6;fill:var(--paper)}
svg .box.warn{fill:var(--warn);stroke-width:1.8}
svg .flow{fill:none;stroke:var(--ink);stroke-width:1.8}
svg .flow.dash{stroke-dasharray:6 5}
svg .ah{fill:var(--ink)}
svg .face{fill:var(--ink)}
svg .facering{fill:none;stroke:#59616c;stroke-width:1}
svg .ft{fill:#ffffff}
svg .fmid{font-size:13px;font-weight:600}
svg .fbig{font-size:26px;font-weight:600}
a{color:var(--accent)}
@media print{body{background:#fff;font-size:12pt}main{padding:0;gap:10pt}.sheet{break-inside:avoid;border-width:1pt}.wide svg{min-width:0}}
"""

SEEN = '<span class="tag seen">■ SEEN IN YOUR PHOTO</span>'
LISTED = '<span class="tag listed">□ IN YOUR PARTS LIST</span>'
GET = '<span class="tag get">○ TO GET</span>'
DRAWN = '<span class="tag seen">■ DRAWN FROM YOUR PART</span>'
UNSEEN = '<span class="tag unseen">NOT CHECKED AGAINST YOUR PART</span>'


def pair(before, after, big=False):
    return (f'<div class="pair{" big" if big else ""}"><figure class="panel"><span class="ba">Before</span>{before}</figure>'
            f'<figure class="panel after"><span class="ba">After</span>{after}</figure></div>')


def notes(do=None, check=None, never=None):
    out = []
    for cls, head, items in (('do', 'Do', do), ('check', 'Check', check), ('never', 'Never', never)):
        if items:
            out.append(f'<div class="note {cls}"><h4>{head}</h4><ul>' + ''.join(f'<li>{i}</li>' for i in items) + '</ul></div>')
    return '<div class="notes">' + ''.join(out) + '</div>'


def wire_table(rows):
    return ('<div class="scroll"><table><thead><tr><th>From</th><th>To</th><th>Line in the drawing</th></tr></thead><tbody>'
            + ''.join(f'<tr><td>{a}</td><td>{b}</td><td>{c}</td></tr>' for a, b, c in rows) + '</tbody></table></div>')


def step(num, title, tags, body):
    return (f'<section class="sheet step" id="step-{num}"><div class="stephead"><div class="num">{num}</div>'
            f'<div class="t"><h2>{title}</h2><div>{tags}</div></div></div>{body}</section>')


def legend_line(cls):
    return f'<svg viewBox="0 0 46 14" aria-hidden="true"><path d="M3 7 L43 7" class="w {cls}"/></svg>'


def build():
    P, G, S = 'thick solid', 'thick dashed', 'thin'
    parts = [
        ('Round screen, Waveshare ESP32-S3-Touch-LCD-2.1, each with its 12-wire cable', '3', SEEN, 'Display 1.7 is loaded on all three.'),
        ('Hub board, ESP32-S3 N16R8', '1', LISTED, 'Running hub 1.4 on your desk. No photo yet.'),
        ('CAN board, SN65HVD230', '1', SEEN, 'The 120 ohm resistor R2 is already lifted.'),
        ('EGT board marked MAX6675 / MAX31855, with its 5 pins and green terminal', '1', SEEN, 'Pins and terminal still to solder. The chip must be a MAX31855: see step 5.'),
        ('K-type EGT probe', '1', LISTED, 'Already in the manifold. Type not known yet.'),
        ('Knob, EC11 with push switch', '1', LISTED, 'Not seen yet.'),
        ('Green 12 V to 5 V converter, DSN-MINI-360 (MP2307, fixed 5 V)', '2', SEEN, 'One for the hub, one for the three screens. Spares in tote 12.'),
        ('Fuse tap that fits your truck’s fuses, with a 2 A fuse', '1', LISTED, 'The 1 A fuse from the old list also works: the draw at 12 V is about 0.5 A by estimate.'),
        ('Ring terminal for the ground, #10, 22 to 18 AWG', '1', LISTED, ''),
        ('Diode 1N5822 (3 A, 40 V)', '1', GET, 'D1. My addition. Stops a wrong-way connection, and stops a computer’s USB from feeding the truck wiring.'),
        ('Protection diode 1.5KE18A', '1', GET, 'D2. My addition. Takes the voltage spikes on the 12 V feed. The converters’ input limit is 23 V. P6KE18A also works.'),
        ('OBD-II plug with wire leads', '1', GET, 'Three of its leads are used: pins 6, 14 and 5.'),
        ('Two-wire cable, 20 to 22 AWG', 'pillar length', GET, '5 V from converter B, beside the hub, up to the pod.'),
        ('Twisted pair for CAN', 'OBD to hub', GET, 'Two hookup wires twisted together are enough.'),
        ('Hookup wire 26 AWG, heat shrink, solder', '', LISTED, ''),
        ('K-type extension wire', 'if needed', GET, 'Only if the probe lead does not reach the hub. Ordinary copper wire here can make the reading wrong.'),
    ]
    parts_html = ('<div class="scroll"><table><thead><tr><th>Part</th><th>How many</th><th>Status</th><th>Note</th></tr></thead><tbody>'
                  + ''.join(f'<tr><td>{a}</td><td class="q">{b}</td><td>{c}</td><td>{d}</td></tr>' for a, b, c, d in parts)
                  + '</tbody></table></div>')

    all_wires = wire_table([
        ('Fuse tap', 'D1, end without the stripe', P),
        ('D1, stripe end', 'IN+ of converter A and of converter B', P),
        ('Fuse tap side of D1', 'D2, stripe end', P),
        ('D2, other end', 'Ground', G),
        ('Ring terminal on bare metal', 'IN− of both converters', G),
        ('Converter A OUT+', 'Hub pin 5V', P),
        ('Converter A OUT−', 'Hub pin GND', G),
        ('Converter B OUT+', 'Wire 2 of each screen plug', P),
        ('Converter B OUT−', 'Wire 1 of each screen plug', G),
        ('CAN board 3V3', 'Hub pin 3V3', P),
        ('CAN board GND', 'Hub pin GND', G),
        ('CAN board CTX', 'Hub pin 4', S),
        ('CAN board CRX', 'Hub pin 5', S),
        ('CAN board CANH', 'OBD pin 6', S),
        ('CAN board CANL', 'OBD pin 14', S),
        ('OBD pin 5', 'Hub pin GND', G),
        ('EGT board VCC', 'Hub pin 3V3 (the other one)', P),
        ('EGT board GND', 'Hub pin GND', G),
        ('EGT board DO', 'Hub pin 13', S),
        ('EGT board CS', 'Hub pin 10', S),
        ('EGT board CLK', 'Hub pin 12', S),
        ('Probe plus wire (yellow)', 'EGT board terminal marked Yellow +', S),
        ('Probe minus wire (red)', 'EGT board terminal marked Red −', S),
        ('Knob, two outer pins', 'Hub pins 16 and 17', S),
        ('Knob, middle pin', 'Hub pin GND', G),
        ('Knob, one switch pin', 'Hub pin 18', S),
        ('Knob, other switch pin', 'Hub pin GND', G),
    ])

    H = []
    H.append(f'''<section class="sheet stack">
<div><h1>Truck gauges build guide</h1>
<p class="lede">Three round screens on the A-pillar, one hub under the dash, 12 V from the truck. Ten steps. Each step shows the parts before and after, and ends with a check.</p>
<p class="meta">Draft 1 · 2 January 2027 · matches hub 1.4 and display 1.7</p></div>
<figure class="wide">{overview_fig()}</figure>
<p class="cap">Both converters and the two diodes sit with the hub. Only a two-wire 5 V cable goes up the pillar to the screens.</p>
</section>''')

    H.append(f'''<section class="sheet stack">
<h2>Four rules</h2>
<div class="rules">
<div class="rule stop"><span class="no">RULE 1</span><b>5 V only</b><span>A screen’s plug and the hub’s 5V pin take 5 V. 12 V on either one destroys the board.</span></div>
<div class="rule stop"><span class="no">RULE 2</span><b>3.3 V only</b><span>CAN board, EGT board and knob run from the hub’s 3V3 pins. Never 5 V, never 12 V.</span></div>
<div class="rule stop"><span class="no">RULE 3</span><b>Position, not colour</b><span>Each screen cable has two red wires. One is the 5 V input. The other is a 3.3 V output. Only its place in the plug tells them apart.</span></div>
<div class="rule stop"><span class="no">RULE 4</span><b>USB or truck power</b><span>Before a USB cable goes from a screen to a computer, pull that screen’s 12-wire plug.</span></div>
</div>
<h3>How to read the drawings</h3>
<div class="legend">
<span>{legend_line('pos old')} plus: 12 V, 5 V or 3.3 V</span>
<span>{legend_line('gnd old')} ground</span>
<span>{legend_line('sig old')} signal</span>
<span>{legend_line('pos new')} blue: added in this step</span>
<span><svg viewBox="0 0 46 14" aria-hidden="true"><circle cx="23" cy="7" r="4.6" class="pad hot"/></svg> blue ring: solder here in this step</span>
</div>
<p class="cap">Where two lines cross with a gap in one of them, they do not touch. A round dot is a joint.</p>
<div class="legend"><span>{DRAWN} the drawing follows a photo of your part</span><span>{UNSEEN} drawn from a data sheet or the usual layout</span></div>
</section>''')

    H.append(f'''<section class="sheet stack">
<h2>Material list</h2>
{parts_html}
<p class="cap">■ seen in a photo you sent. □ in the project’s parts list, not seen by me. ○ not in the list: to get.</p>
</section>''')

    H.append(f'''<section class="sheet stack">
<h2>Wiring diagram: power</h2>
<figure class="wide">{power_fig(2)}</figure>
<p class="cap">12 V comes from a fuse slot that is live only with the key on. D2 sits between the feed and ground, before D1. D1 sits in line. Each screen gets two wires of its own plug: wire 2 is 5 V, wire 1 is ground.</p>
<h2>Wiring diagram: hub</h2>
<div>{UNSEEN} <span class="cap">The order of the hub’s pins is the usual one for this type of board. Your hub has not been photographed yet, so go by the number printed beside each pin.</span></div>
<figure class="wide">{hub_fig(full=True)}</figure>
<p class="cap">The dashed line across the middle is one ground joint: every ground wire meets there and one wire goes on to the hub’s GND pin. The two 3V3 pins are the same supply: one wire to each board.</p>
<h3>Every wire</h3>
{all_wires}
</section>''')

    H.append(step(1, 'Check each converter', DRAWN, pair(conv_fig(False), conv_fig(True)) + '''
<p class="cap">The labels are on the back of the board. The arrow points from the IN end to the OUT end.</p>''' + notes(
        do=['Solder two wires to IN+ and IN−, and two to OUT+ and OUT−. Do this on both converters.',
            'Feed 12 V into IN+ and IN−. Nothing is connected to the output yet.'],
        check=['Meter on OUT+ and OUT−: <b>4.9 to 5.2 V</b>.', 'Mark the two converters A and B.'],
        never=['Do not use a converter that reads anything else.'])))

    H.append(step(2, 'Find the two power wires on a screen', DRAWN, pair(screen_fig(False), screen_fig(True)) + f'''
<figure class="wide">{plug_fig()}</figure>
<p class="cap">The order and the colours are read from your cable. The names are from Waveshare’s schematic for this board, Rev2.0. On your cable wire 1 and wire 5 are black, wire 2 and wire 6 are red.</p>''' + notes(
        do=['Find the end of the plug beside the BAT socket and the BOOT button. The <b>end wire is ground</b> (wire 1). The <b>wire next to it is 5 V in</b> (wire 2).',
            'Wrap a piece of tape round wire 2 so it stays marked.',
            'Tie the other ten wires together. Their ends must not touch each other or metal.',
            'Do this on all three screens.'],
        check=['Screen running from USB as now. Meter between wire 2 and wire 1: <b>4.5 to 5.2 V</b>.',
               'If you read 3.3 V, you are on wire 6: the wrong red wire.'],
        never=['5 V on wire 6 destroys the screen.', 'Wire 12 on ground stops the screen from starting.'])))

    H.append(step(3, 'Join the three screens to converter B', DRAWN, pair(screens_join_fig(False), screens_join_fig(True)) + f'''
<figure class="panel narrow"><span class="ba">You should see</span>{faces_fig('nosignal')}</figure>''' + notes(
        do=['All three taped wires (wire 2) go to OUT+. All three end wires (wire 1) go to OUT−.',
            'Solder the joints and cover them with heat shrink.',
            'In the truck the converter sits with the hub. A two-wire cable runs from it up the pillar, and the three-way joint is in the pod.'],
        check=['12 V into converter B: all three screens start. With the hub off they say <b>NO SIGNAL</b>.',
               'After 10 minutes the converter may be warm. If it is too hot to hold, stop and tell me.'],
        never=['No USB cable to a computer while the plugs are powered.'])))

    H.append(step(4, 'CAN board to the hub', DRAWN + ' ' + UNSEEN + ' <span class="cap">CAN board from your photo. Hub pin order not checked.</span>',
                  pair(hub_fig(1, False), hub_fig(1, True), big=True) + wire_table([
                      ('3V3', 'Hub pin 3V3', P), ('GND', 'Ground joint, then hub pin GND', G),
                      ('CTX', 'Hub pin 4', S), ('CRX', 'Hub pin 5', S),
                      ('CANH and CANL', 'Two long wires twisted together, for the OBD plug in step 10', S)]) + notes(
        check=['Meter between CANH and CANL on the board: it must <b>not</b> read about 120 ohm. R2 is lifted, so it should read open.'],
        never=['No 5 V on this board.'])))

    H.append(step(5, 'EGT board to the hub', DRAWN + ' ' + UNSEEN + ' <span class="cap">EGT board from your photo. Hub pin order and the probe not checked.</span>',
                  pair(hub_fig(2, False), hub_fig(2, True), big=True) + wire_table([
                      ('VCC', 'Hub pin 3V3, the second one', P), ('GND', 'Ground joint', G),
                      ('DO', 'Hub pin 13', S), ('CS', 'Hub pin 10', S), ('CLK', 'Hub pin 12', S),
                      ('Terminal Yellow +', 'Probe plus wire', S), ('Terminal Red −', 'Probe minus wire', S)]) + notes(
        do=['Solder the five pins and the green terminal to the board first.',
            'On a K-type probe the red wire is <b>minus</b>. Without colours: a magnet pulls the minus wire and not the plus wire.'],
        check=['Before wiring the probe: meter from each probe wire to the probe’s metal body. It must read open. If it beeps, the probe is the grounded kind and this board reports a fault with it.',
               'With the hub on USB I read the board for you: the chip’s own temperature and the probe must both be near room temperature.',
               'Warm the probe tip: the reading must go <b>up</b>. If it goes down, swap the two probe wires.'],
        never=['No 5 V on this board.',
               'Your board is sold with either a MAX6675 or a MAX31855 chip. The hub reads only the MAX31855. A MAX6675 would show about double the real temperature.'])))

    H.append(step(6, 'Knob to the hub', UNSEEN + ' <span class="cap">Knob drawn as a bare EC11. Hub pin order not checked.</span>',
                  pair(hub_fig(3, False), hub_fig(3, True), big=True) + wire_table([
                      ('Middle pin of the three', 'Ground joint', G), ('Two outer pins', 'Hub pins 16 and 17', S),
                      ('One switch pin (the pair on the other side)', 'Hub pin 18', S), ('Other switch pin', 'Ground joint', G)]) + notes(
        check=['Turn: all three screens get dimmer or brighter.', 'Click: the EGT screen gets a bright white ring.',
               'If turning works backwards, swap the two outer wires.'],
        do=['If your knob sits on a small board with pins CLK, DT, SW, + and GND: CLK to 16, DT to 17, SW to 18, GND to the ground joint. Leave + empty.'],
        never=['No 5 V on the knob.'])))

    H.append(step(7, 'Converter A to the hub', DRAWN + ' ' + UNSEEN + ' <span class="cap">Converter from your photo. Hub pin order not checked.</span>',
                  pair(hub_fig(4, False), hub_fig(4, True), big=True) + wire_table([
                      ('OUT+', 'Hub pin 5V', P), ('OUT−', 'Ground joint, then hub pin GND', G),
                      ('IN+ and IN−', 'The 12 V feed, step 8', P + ' and ' + G)]) + notes(
        check=['12 V into converter A, screens powered as in step 3: the screens change from NO SIGNAL to dashes.'],
        never=['Hub on USB and on truck power at the same time: not checked for your hub board yet. Until I have seen it, use one or the other.'])))

    H.append(step(8, 'The 12 V feed', '<span class="tag unseen">MY ADDITION: THE TWO DIODES</span>',
                  pair(power_fig(0), power_fig(1), big=True) + notes(
        do=['Fuse tap wire to D1, on the end <b>without</b> the stripe. D1’s stripe end goes to IN+ of both converters.',
            'D2 goes from the fuse tap side of D1 to ground. Its <b>stripe end is on the plus side</b>.',
            'Ring terminal wire to IN− of both converters and to the other end of D2.'],
        check=['12 V on the feed: both converters still read 4.9 to 5.2 V at their outputs.'],
        never=['Do not take the 12 V from OBD pin 16. That pin is always live and drains the battery.'])))

    H.append(step(9, 'Bench test, everything together', '',
                  f'<figure class="panel narrow"><span class="ba">You should see</span>{faces_fig("nocan")}</figure>' + notes(
        do=['Feed 12 V into the finished feed. Nothing is connected to the truck yet.'],
        check=['Screen 1 shows EGT near room temperature once the probe is connected. Without a probe it shows a probe message.',
               'Screens 2 and 3 show dashes and <b>NO CAN</b>. That is correct without a truck.',
               'The knob dims the screens and a click selects a gauge.',
               'Then I run the moving test from the hub’s USB, as on the first evening.'])))

    H.append(step(10, 'In the truck', '<span class="tag seen">■ PIN NUMBERS MEASURED ON THIS TRUCK</span>',
                  f'<figure class="panel narrow"><span class="ba">The truck’s socket</span>{obd_fig()}</figure>'
                  '<p class="cap">The socket as you look at it under the dash, wide side up: 1 to 8 along the top, 9 to 16 along the bottom.</p>' + notes(
        do=['On the OBD plug, find the leads for pins 6, 14 and 5 with the meter’s beeper. Lead colours differ between makers.',
            'CANH to the pin 6 lead. CANL to the pin 14 lead. The pin 5 lead to the hub’s ground joint.',
            'Fuse tap into a slot that is live only with the key on. Ring terminal on bare metal.'],
        check=['Key off, hub unplugged: meter between socket pins 6 and 14 reads about <b>60 ohm</b>.',
               'Hub plugged in: still about 60 ohm. About 40 ohm means R2 is connected again.'],
        never=['Do not plug the hub in while a tuner or scan tool is writing to the engine computer.'])))

    H.append('''<section class="sheet stack">
<h2>Not checked yet</h2>
<ul class="open">
<li><b>Hub board.</b> No photo yet. The pin order in the drawings is the usual one for this type of board.</li>
<li><b>EGT chip.</b> The print on the chip cannot be read in the photos. It must say MAX31855.</li>
<li><b>EGT probe.</b> Type and whether it is grounded are not known.</li>
<li><b>Knob.</b> Not seen: bare part or on a small board.</li>
<li><b>Power through the screen plug.</b> Taken from Waveshare’s schematic and the colours of your cable. The meter check in step 2 is the proof, and nobody has done it yet.</li>
<li><b>Current and heat.</b> About 1 A at 5 V for everything is an estimate. Nobody has measured it.</li>
<li><b>Truck side.</b> Which fuse slot, where the hub sits, and how the cables run are not planned yet.</li>
</ul>
</section>''')

    return f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Truck gauges build guide</title>
<meta name="claude:search" content="Step-by-step build guide for a three-screen truck gauge cluster with a hub. It has a material list, a power and wiring diagram, and ten numbered steps, each with a before picture, an after picture and a meter check. Black line drawings on white sheets, like a flat-pack assembly manual or wiring instructions.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="https://fonts.googleapis.com/css2?family=Barlow:wght@400;600&family=Barlow+Condensed:wght@600;700&family=IBM+Plex+Mono:wght@400;600&display=swap" rel="stylesheet">
<style>{CSS}</style>
</head>
<body>
<main>
{''.join(H)}
</main>
</body>
</html>
'''


if __name__ == '__main__':
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'index.html')
    page = build()
    with open(out, 'w', encoding='utf-8', newline='\n') as fh:
        fh.write(page)
    print(f'wrote {out}  ({len(page) // 1024} KB)')
