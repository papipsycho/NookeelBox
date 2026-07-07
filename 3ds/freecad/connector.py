# -*- coding: utf-8 -*-
"""
PARAMETRIC GENERATOR for a NerdCorner-style Dupont plug: ROWS x COLS.
  - ROWS = number of rows (stacked housing layers, e.g. 2)
  - COLS = number of columns (positions along the plug, e.g. 8)
Our reference build: ROWS, COLS = 2, 8.

Generated parts:
  - Base_B  : open tray (Dupont housings lie flat inside), stop comb at the
              bottom (thin teeth, header pins pass through the slots), cable
              seat at the top (wide teeth, light pinch on each wire), side
              snap windows for the lid claws.
  - Lid_C   : flat plate + reinforced wrap-around claws (pairs are evenly
              auto-distributed along the length).
  - Dummy   : filler plug for unused positions, with a through hole so the
              header pin can pass.

All dimensions tagged [TESTED] were tuned through PETG test prints with a
0.4 mm nozzle (generous clearances, walls in multiples of ~0.45 mm).

FreeCAD Python console:
    exec(open(r"/path/to/parametric_dupont_connector.py").read())
"""

import FreeCAD as App
import Part
from FreeCAD import Vector

# ===================== CONNECTOR SIZE =====================
ROWS = 1            # number of rows (stacked housing layers)
COLS = 4            # number of columns (along the plug)
# ==========================================================

# ============== DIMENSIONS (PETG 0.4 validated) ==============
PITCH  = 2.54
WALL_S = 1.80       # side walls
FLOOR  = 1.40       # bottom wall (smooth, no grooves)             [TESTED]
HEAD   = 0.30       # headroom above the top housing layer

SEAT_T = 1.60       # cable seat (TOP comb)
CABLE_SLOT_W = 1.15 # cable slots: light pinch, all 8 wires fit    [TESTED]
BAY_L  = 14.30      # housing bay: 14 mm Dupont housings + play    [TESTED]
STRIP_T = 1.00      # stop comb (BOTTOM)
SLOT_W  = 1.75      # bottom comb slots -> thin teeth              [TESTED]
SHROUD_L = 0.80     # short skirt beyond the stop comb

# Lid + reinforced claws                                           [TESTED]
GAP, LID_T = 0.20, 1.60
CLAW_W = 4.60       # claw width (more bearing surface)
CLAW_T, HOOK = 1.40, 1.10   # stiff arms (~3 perimeters); deep hooks
CLAW_GAP = 0.20     # arm-to-wall clearance (PETG)
REC_Z = 1.00        # snap window base height
CLAW_PAIRS = 3      # number of claw pairs, auto-spread along the length
RIB_DROP = 0.0      # pressure rib under the lid (0 = removed)
BOSS_W = 0.0        # per-column anti-rattle bosses (0 = removed)
BOSS_PRESS = 0.05   # residual boss/housing clearance (if re-enabled)

# Dummy Dupont (filler for empty positions)
DUMMY_W, DUMMY_L, DUMMY_HOLE = 2.40, 14.0, 1.00
DUMMY_SHOW = True

EXPLODE = 12.0      # lifts the lid for viewing (0 = snapped on)

# Optional STEP export: set a folder, e.g. r"C:\Users\julie\Documents"
EXPORT_DIR = None
# =============================================================


def run():
    xs = [(i + 0.5) * PITCH - COLS * PITCH / 2.0 for i in range(COLS)]
    BAY_W = COLS * PITCH + 0.20
    W = BAY_W + 2 * WALL_S
    D = SEAT_T + BAY_L + STRIP_T + SHROUD_L
    H = FLOOR + ROWS * PITCH + HEAD
    STRIP_H = ROWS * PITCH + HEAD
    y_strip = SEAT_T + BAY_L

    # claw pair positions, spread between the seat and the stop comb
    y0, y1 = 3.0, y_strip - 2.0
    if CLAW_PAIRS == 1:
        claw_ys = [(y0 + y1) / 2.0]
    else:
        claw_ys = [y0 + i * (y1 - y0) / (CLAW_PAIRS - 1) for i in range(CLAW_PAIRS)]

    doc = App.newDocument("Plug_%dx%d" % (ROWS, COLS))

    def bb(x0, x1, ya, yb, z0, z1):
        return Part.makeBox(x1 - x0, yb - ya, z1 - z0, Vector(x0, ya, z0))

    def add(name, shape, rgb, pl=None):
        o = doc.addObject("Part::Feature", name)
        o.Shape = shape
        if pl is not None:
            o.Placement = pl
        if App.GuiUp:
            o.ViewObject.ShapeColor = rgb
        return o

    # ================= BASE =================
    base = bb(-W / 2, W / 2, 0, D, 0, FLOOR)                       # bottom wall
    base = base.fuse(bb(-W / 2, -W / 2 + WALL_S, 0, D, 0, H))      # left wall
    base = base.fuse(bb(W / 2 - WALL_S, W / 2, 0, D, 0, H))        # right wall
    # cable seat (top comb): one vertical slot per column, ROWS wires stack in it
    seat = bb(-BAY_W / 2, BAY_W / 2, 0, SEAT_T, 0, H)
    seat = seat.cut(Part.makeCompound([bb(x - CABLE_SLOT_W / 2, x + CABLE_SLOT_W / 2,
                    -1, SEAT_T + 1, FLOOR - 0.6, H + 1) for x in xs]))
    base = base.fuse(seat)
    # stop comb (bottom): housings butt against it, pins pass through the slots
    strip = bb(-BAY_W / 2, BAY_W / 2, y_strip, y_strip + STRIP_T, 0, FLOOR + STRIP_H)
    strip = strip.cut(Part.makeCompound([bb(x - SLOT_W / 2, x + SLOT_W / 2,
                    y_strip - 1, y_strip + STRIP_T + 1, FLOOR, FLOOR + STRIP_H + 1) for x in xs]))
    base = base.fuse(strip)
    # snap windows through the side walls (frame above retains the lid)
    wins = []
    for xside in (-W / 2, W / 2):
        for yy in claw_ys:
            wins.append(bb(xside - WALL_S - 1, xside + WALL_S + 1,
                           yy - CLAW_W / 2, yy + CLAW_W / 2, REC_Z, REC_Z + 2.2))
    base = base.cut(Part.makeCompound(wins))
    base = base.removeSplitter()
    add("Base_B", base, (0.28, 0.47, 0.80))

    # ================= LID =================
    lid = bb(-W / 2, W / 2, 0, y_strip + STRIP_T, H + GAP, H + GAP + LID_T)
    if RIB_DROP > 0:
        # optional pressure rib above the cable seat
        lid = lid.fuse(bb(-BAY_W / 2, BAY_W / 2, SEAT_T + 0.2, SEAT_T + 2.0,
                          H + GAP - RIB_DROP, H + GAP))
    if BOSS_W > 0:
        # optional per-column bosses pressing the top housing layer
        z_top = FLOOR + ROWS * PITCH
        lid = lid.fuse(Part.makeCompound([bb(x - BOSS_W / 2, x + BOSS_W / 2,
                        SEAT_T + 0.5, y_strip - 0.5, z_top + BOSS_PRESS, H + GAP) for x in xs]))
    # wrap-around claws: ear (joins plate and arm) + arm (hugs the outer wall)
    # + hook (snaps into the side window; the window frame retains it)
    for xside, sgn in ((-W / 2, -1), (W / 2, 1)):
        for yy in claw_ys:
            cw0, cw1 = yy - CLAW_W / 2 + 0.2, yy + CLAW_W / 2 - 0.2
            if sgn > 0:
                ear0, ear1 = xside - 1.0, xside + CLAW_GAP + CLAW_T
                arm0, arm1 = xside + CLAW_GAP, xside + CLAW_GAP + CLAW_T
                hk0, hk1 = xside + CLAW_GAP - HOOK, xside + CLAW_GAP
            else:
                ear0, ear1 = xside - CLAW_GAP - CLAW_T, xside + 1.0
                arm0, arm1 = xside - CLAW_GAP - CLAW_T, xside - CLAW_GAP
                hk0, hk1 = xside - CLAW_GAP, xside - CLAW_GAP + HOOK
            lid = lid.fuse(bb(ear0, ear1, cw0, cw1, H + GAP, H + GAP + LID_T))
            lid = lid.fuse(bb(arm0, arm1, cw0, cw1, REC_Z + 0.3, H + GAP + LID_T))
            lid = lid.fuse(bb(hk0, hk1, cw0, cw1, REC_Z + 0.3, REC_Z + 1.9))
    lid = lid.removeSplitter()
    add("Lid_C", lid, (0.87, 0.60, 0.18),
        pl=App.Placement(Vector(0, 0, EXPLODE), App.Rotation()))

    # ================= DUMMY =================
    if DUMMY_SHOW:
        dm = bb(-DUMMY_W / 2, DUMMY_W / 2, 0, DUMMY_L, 0, DUMMY_W)
        dm = dm.cut(bb(-DUMMY_HOLE / 2, DUMMY_HOLE / 2, -1, DUMMY_L + 1,
                       DUMMY_W / 2 - DUMMY_HOLE / 2, DUMMY_W / 2 + DUMMY_HOLE / 2))
        add("Dummy_Dupont", dm, (0.75, 0.75, 0.75),
            pl=App.Placement(Vector(W / 2 + 10.0, 0, 0), App.Rotation()))

    doc.recompute()
    if App.GuiUp:
        import FreeCADGui as Gui
        Gui.activeDocument().activeView().viewIsometric()
        Gui.SendMsgToActiveView("ViewFit")

    App.Console.PrintMessage(
        "Plug %dx%d: %.2f x %.2f x %.2f mm; %d claw pairs; "
        "base %d solid(s), lid %d solid(s)\n"
        % (ROWS, COLS, W, D, H, CLAW_PAIRS, len(base.Solids), len(lid.Solids)))

    if EXPORT_DIR:
        import os, Import
        for nm in ("Base_B", "Lid_C", "Dummy_Dupont"):
            o = doc.getObject(nm)
            if o:
                p = os.path.join(EXPORT_DIR, "%s_%dx%d.step" % (nm, ROWS, COLS))
                Import.export([o], p)
                App.Console.PrintMessage("Exported: %s\n" % p)
    return doc


run()