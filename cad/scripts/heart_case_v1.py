"""Lovelamp heart-halves case, v1 generator (run inside Fusion).

Builds both lamp cases into the ACTIVE Fusion design:
  Lamp_Hers (left half, stack upright)  +  Lamp_Mine (right half, stack rotated 180 deg)
Each lamp = Shell (printed face-down) + BackPlate (printed flat) + 2 magnets,
with the linked "M5 Core2 v1.3 + M5GO Bottom2" stack inserted for reference.

Frames
  "Lying" frame (component geometry): seam at X=0, heart up = +Y, screen faces +Z.
      hers occupies X<=0, mine X>=0.  Z=0 is the back of the back plate.
  Each Lamp occurrence is rotated +90 deg about X so the hearts stand up
  (heart up -> world +Z, screen faces world -Y).

Edit PARAMS and re-run on a fresh design to iterate. All dimensions are mm.
"""
import math
import adsk.core
import adsk.fusion

STACK_FILE_ID = 'urn:adsk.wipprod:dm.lineage:qAJShvp-TmuFCWU54sXq_g'

PARAMS = dict(
    # Heart outline (one half; lobe circle centre at (c, 0))
    R=42.0,          # lobe radius
    c=32.0,          # lobe centre offset from the seam (bigger = deeper cleft)
    P=100.0,         # depth of the (virtual) heart tip below the lobe centre
    foot=10.0,       # flat at the tip, per half. With the stand (below) this flat is
                     # hidden in the stand's groove. History without a stand: a lone half
                     # needs ballast (below) to stand on anything narrower than ~34.
                     # Sweep (outward tip angle, lone half): foot 40 no ballast 10 deg;
                     # 36: 5/12/15 deg (empty/steel/lead); 33: 2/8/11; 30: -1/5/7; 25: -5/0/1.
                     # Tungsten (shot ~11 g/cm3 / solid pieces ~13): 30: 11/13; 25: 5/6;
                     # 20: -1/0; 15: tips. Ballast can't hold anything narrower than ~25.
    # Stack pocket
    stack=54.0, clr=0.3, stack_r=5.0, stack_h=23.5,
    seam_wall=1.6,   # thin wall on the touching face
    pocket_top=24.5, # Y of the pocket's top edge (just under the cleft)
    # Layers along Z (lying frame)
    plate_t=3.0, front_clr=0.2, front_wall=1.6,
    # Screen window (centred on the stack)
    window=49.0, window_r=3.0,
    # Edge rounding
    front_fillet=3.0, back_fillet=2.0,
    # Magnets in the seam face (disc dia x thickness) and their pocket fit
    # (both below the screen: the cleft leaves no room above it at the seam)
    mag_d=6.0, mag_t=3.0, mag_fit=0.2, mag_y=(-37.0, -57.0),
    # Back-plate screws into heat-set inserts in the shell (the lower one sits in a
    # boss inside the ballast cavity)
    insert_d=4.0, insert_depth=5.0, plate_screws=((36.0, 34.0), (17.0, -52.0)),
    # Ballast cavity in the lower heart, open to the back (closed by the back plate).
    # Fill with steel/lead shot or coins to pull the centre of mass toward the seam.
    # ballast_x1 limits it to the seam side: ballast further out does not help.
    ballast=False, ballast_wall=2.0, ballast_x0=5.0, ballast_x1=27.0, ballast_front=2.4, boss_d=9.0,
    screw_d=3.4, csk_d=6.6, csk_depth=1.6,
    # Stand: each half's tip sits in a V-groove (open front and back) in its own
    # stand. Magnets in the tip flat and the groove floor snap it down.
    stand=True, stand_w=50.0, stand_front=10.0, stand_back=10.0, stand_r=8.0,
    socket_depth=13.0,   # how far the heart sinks into the stand
    stand_floor=4.0,     # material under the groove floor
    stand_clr=0.3,       # clearance on the groove's sloped wall
    tip_mag_x=5.0, tip_mag_z=(8.0, 20.0),  # tip magnets (lying-frame z = depth from back)
)

MM = 0.1  # Fusion API works in cm


def P3(x, y, z=0.0):
    return adsk.core.Point3D.create(x * MM, y * MM, z * MM)


class Geo:
    """Derived geometry for one half. s = -1 (hers, left) or +1 (mine, right)."""

    def __init__(self, p, s):
        self.p, self.s = p, s
        R, c, P = p['R'], p['c'], p['P']
        self.ycl = math.sqrt(R * R - c * c)                 # cleft height at the seam
        d = math.hypot(c, P)
        a = math.asin(R / d)
        ux, uy = c / d, P / d
        rx = ux * math.cos(a) + uy * math.sin(a)            # outer tangent direction
        ry = -ux * math.sin(a) + uy * math.cos(a)
        L = math.sqrt(d * d - R * R)
        self.T = (L * rx, -P + L * ry)                       # tangent point (right half)
        self.r = (rx, ry)                                    # lower edge direction (up the side)
        self.yb = -P + p['foot'] / rx * ry                   # foot height
        self.pocket = p['stack'] + 2 * p['clr']
        self.px0 = p['seam_wall']
        self.pcx = p['seam_wall'] + self.pocket / 2          # pocket centre (abs x)
        self.pcy = p['pocket_top'] - self.pocket / 2
        self.z_stack = p['plate_t']
        self.z_front_in = p['plate_t'] + p['stack_h'] + p['front_clr']
        self.D = self.z_front_in + p['front_wall']

    def X(self, x_abs):
        """Absolute (right-half) x -> this half's x."""
        return self.s * x_abs

    def local_to_lying(self, xl, yl, zl):
        """Stack-local mm -> lying frame. Mine is rotated 180 deg about Z."""
        s = self.s
        return (-s * xl + s * self.pcx, -s * yl + self.pcy, zl + self.z_stack)


# ---------------------------------------------------------------- temp BRep helpers
def tbm():
    return adsk.fusion.TemporaryBRepManager.get()


def box(x0, x1, y0, y1, z0, z1):
    obb = adsk.core.OrientedBoundingBox3D.create(
        P3((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2),
        adsk.core.Vector3D.create(1, 0, 0), adsk.core.Vector3D.create(0, 1, 0),
        abs(x1 - x0) * MM, abs(y1 - y0) * MM, abs(z1 - z0) * MM)
    return tbm().createBox(obb)


def cyl(p0, p1, d0, d1=None):
    return tbm().createCylinderOrCone(P3(*p0), d0 / 2 * MM, P3(*p1), (d1 if d1 else d0) / 2 * MM)


def union(a, b):
    tbm().booleanOperation(a, b, adsk.fusion.BooleanTypes.UnionBooleanType)
    return a


def rrect_prism(cx, cy, w, h, r, z0, z1):
    b = box(cx - w / 2, cx + w / 2, cy - h / 2 + r, cy + h / 2 - r, z0, z1)
    union(b, box(cx - w / 2 + r, cx + w / 2 - r, cy - h / 2, cy + h / 2, z0, z1))
    for sx in (-1, 1):
        for sy in (-1, 1):
            union(b, cyl((cx + sx * (w / 2 - r), cy + sy * (h / 2 - r), z0),
                         (cx + sx * (w / 2 - r), cy + sy * (h / 2 - r), z1), 2 * r))
    return b


def xbox(g, xa, xb, y0, y1, z0, z1):
    """Box given in absolute right-half x, mirrored for this half."""
    return box(min(g.X(xa), g.X(xb)), max(g.X(xa), g.X(xb)), y0, y1, z0, z1)


# ---------------------------------------------------------------- features
def heart_sketch(comp, g):
    s, p = g.s, g.p
    sk = comp.sketches.add(comp.xYConstructionPlane)
    sk.name = 'Heart half outline'
    L = sk.sketchCurves.sketchLines
    A = sk.sketchCurves.sketchArcs
    c, R = p['c'], p['R']
    a_cl = math.atan2(g.ycl, -c)
    a_t = math.atan2(g.T[1], g.T[0] - c)
    a_mid = (a_cl + a_t) / 2
    cleft = P3(0, g.ycl)
    mid = P3(g.X(c + R * math.cos(a_mid)), R * math.sin(a_mid))
    tpt = P3(g.X(g.T[0]), g.T[1])
    foot = P3(g.X(p['foot']), g.yb)
    seam_bot = P3(0, g.yb)
    arc = A.addByThreePoints(cleft, mid, tpt)
    l1 = L.addByTwoPoints(arc.endSketchPoint if arc.endSketchPoint.geometry.isEqualTo(tpt) else arc.startSketchPoint, foot)
    l2 = L.addByTwoPoints(l1.endSketchPoint, seam_bot)
    l3 = L.addByTwoPoints(l2.endSketchPoint, arc.startSketchPoint if arc.startSketchPoint.geometry.isEqualTo(cleft) else arc.endSketchPoint)
    return sk


def extrude(comp, prof, z0, h, name):
    ext_in = comp.features.extrudeFeatures.createInput(prof, adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
    ext_in.startExtent = adsk.fusion.OffsetStartDefinition.create(adsk.core.ValueInput.createByReal(z0 * MM))
    ext_in.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(adsk.core.ValueInput.createByReal(h * MM)),
                            adsk.fusion.ExtentDirections.PositiveExtentDirection)
    ext = comp.features.extrudeFeatures.add(ext_in)
    ext.bodies.item(0).name = name
    return ext


def fillet_face_except_seam(comp, face, r):
    edges = adsk.core.ObjectCollection.create()
    for e in face.edges:
        if abs(e.startVertex.geometry.x) < 1e-4 and abs(e.endVertex.geometry.x) < 1e-4:
            continue  # keep the seam edge sharp so the halves mate flush
        edges.add(e)
    fi = comp.features.filletFeatures.createInput()
    fi.edgeSetInputs.addConstantRadiusEdgeSet(edges, adsk.core.ValueInput.createByReal(r * MM), True)
    return comp.features.filletFeatures.add(fi)


def add_temp(comp, items):
    bf = comp.features.baseFeatures.add()
    bf.startEdit()
    for body, name in items:
        comp.bRepBodies.add(body, bf).name = name
    bf.finishEdit()
    # Bodies returned inside the edit go stale after finishEdit; re-fetch them.
    return [comp.bRepBodies.itemByName(name) for _, name in items]


def cut(comp, target, tool_body):
    target_name = target.name
    tool = add_temp(comp, [(tool_body, 'cut tool ' + target_name)])[0]
    target = comp.bRepBodies.itemByName(target_name)
    tools = adsk.core.ObjectCollection.create()
    tools.add(tool)
    ci = comp.features.combineFeatures.createInput(target, tools)
    ci.operation = adsk.fusion.FeatureOperations.CutFeatureOperation
    ci.isKeepToolBodies = False
    return comp.features.combineFeatures.add(ci)


def shell_tools(g):
    p, s = g.p, g.s
    D, zs = g.D, g.z_stack
    tools = []
    # Stack pocket, open at the back
    tools.append(rrect_prism(g.X(g.pcx), g.pcy, g.pocket, g.pocket, p['stack_r'] + p['clr'], zs - 1, g.z_front_in))
    # Screen window
    tools.append(rrect_prism(g.X(g.pcx), g.pcy, p['window'], p['window'], p['window_r'], g.z_front_in - 0.5, D + 1))
    # LED light bars (stack-local z 5..8, y -18.2..18.2) -> slot through the seam wall and the outer wall
    zl0, zl1 = zs + 5.0 - 0.5, zs + 8.0 + 0.5
    tools.append(xbox(g, -1.0, g.px0 + 0.5, g.pcy - 18.7, g.pcy + 18.7, zl0, zl1))
    tools.append(xbox(g, g.px0 + g.pocket - 0.5, 90.0, g.pcy - 18.7, g.pcy + 18.7, zl0, zl1))
    # USB-C plug tunnel and power-button access on the outer side (stack-local X-)
    for (yl, zl, wy, wz) in ((0.1, 15.8, 13.0, 7.6), (13.1, 15.6, 10.0, 11.0)):
        _, y, z = g.local_to_lying(0, yl, zl)
        tools.append(xbox(g, g.px0 + g.pocket - 0.5, 90.0, y - wy / 2, y + wy / 2, z - wz / 2, z + wz / 2))
    # Magnet pockets in the seam face
    zm = (zs + D) / 2
    for ym in p['mag_y']:
        tools.append(cyl((-1.0 * s, ym, zm), (g.X(p['mag_t'] + p['mag_fit']), ym, zm), p['mag_d'] + p['mag_fit']))
    # Heat-set insert holes for the back-plate screws
    for (xa, ya) in p['plate_screws']:
        tools.append(cyl((g.X(xa), ya, zs - 1), (g.X(xa), ya, zs + p['insert_depth']), p['insert_d']))
    if p['ballast']:
        tools.append(ballast_cavity(g))
    if p['stand']:
        # Magnet pockets in the tip flat (pointing down into the stand)
        for zm_ in p['tip_mag_z']:
            tools.append(cyl((g.X(p['tip_mag_x']), g.yb - 1.0, zm_),
                             (g.X(p['tip_mag_x']), g.yb + p['mag_t'] + p['mag_fit'], zm_),
                             p['mag_d'] + p['mag_fit']))
    t = tools[0]
    for b in tools[1:]:
        union(t, b)
    return t


def ballast_cavity(g):
    """Lower-heart cavity: between the magnets and the sloped side, under the pocket,
    open at the back. Built directly in this half's coordinates (s = side sign)."""
    p, s = g.p, g.s
    w = p['ballast_wall']
    y0, y1 = g.yb + w, g.pcy - g.pocket / 2 - w
    z0, z1 = g.z_stack - 1, g.D - p['ballast_front']
    cav = xbox(g, p['ballast_x0'], p['ballast_x1'], y0, y1, z0, z1)
    # Remove everything beyond the sloped side, offset inward by the wall.
    rx, ry = g.r
    nx, ny = ry, -rx                                   # outward normal (right half)
    big = 200.0
    ox, oy = nx * w, -p['P'] + ny * w                  # a point on the offset line
    centre = P3(s * (ox + nx * big / 2), oy + ny * big / 2, (z0 + z1) / 2)
    outside = tbm().createBox(adsk.core.OrientedBoundingBox3D.create(
        centre, adsk.core.Vector3D.create(s * rx, ry, 0), adsk.core.Vector3D.create(s * nx, ny, 0),
        big * 2 * MM, big * MM, (z1 - z0 + 2) * MM))
    tbm().booleanOperation(cav, outside, adsk.fusion.BooleanTypes.DifferenceBooleanType)
    # Keep a solid boss around the lower plate screw.
    for (xa, ya) in p['plate_screws']:
        if y0 < ya < y1:
            tbm().booleanOperation(cav, cyl((g.X(xa), ya, z0 - 1), (g.X(xa), ya, z1 + 1), p['boss_d']),
                                   adsk.fusion.BooleanTypes.DifferenceBooleanType)
    return cav


def plate_tools(g):
    p = g.p
    holes = [g.local_to_lying(sx * 22, sy * 22, 0)[:2] for sx in (-1, 1) for sy in (-1, 1)]
    holes += [(g.X(xa), ya) for (xa, ya) in p['plate_screws']]
    t = None
    for (x, y) in holes:
        h = cyl((x, y, -1), (x, y, p['plate_t'] + 1), p['screw_d'])
        union(h, cyl((x, y, -0.01), (x, y, p['csk_depth']), p['csk_d'], p['screw_d']))
        t = h if t is None else union(t, h)
    return t


def make_appearance(design, base_name, new_name, rgb):
    app = adsk.core.Application.get()
    existing = design.appearances.itemByName(new_name)
    if existing:
        return existing
    lib = app.materialLibraries.itemByName('Fusion Appearance Library')
    a = design.appearances.addByCopy(lib.appearances.itemByName(base_name), new_name)
    for prop in a.appearanceProperties:
        if prop.objectType == adsk.core.ColorProperty.classType() and prop.name.lower() in ('color', 'colour', 'diffuse'):
            prop.value = adsk.core.Color.create(rgb[0], rgb[1], rgb[2], 0)
            break
    return a


def build_lamp(root, design, name, s, rgb):
    p = PARAMS
    g = Geo(p, s)
    # Create the component already standing up (heart up -> world +Z, screen faces
    # world -Y). Moving it afterwards is unreliable: position snapshots reverted it.
    up = adsk.core.Matrix3D.create()
    up.setToRotation(math.pi / 2, adsk.core.Vector3D.create(1, 0, 0), adsk.core.Point3D.create(0, 0, 0))
    occ = root.occurrences.addNewComponent(up)
    comp = occ.component
    comp.name = name
    sk = heart_sketch(comp, g)
    prof = sk.profiles.item(0)
    shell_ext = extrude(comp, prof, g.z_stack, g.D - g.z_stack, 'Shell')
    plate_ext = extrude(comp, prof, 0.0, p['plate_t'], 'BackPlate')
    fillet_face_except_seam(comp, shell_ext.endFaces.item(0), p['front_fillet'])
    fillet_face_except_seam(comp, plate_ext.startFaces.item(0), p['back_fillet'])
    shell = comp.bRepBodies.itemByName('Shell')
    plate = comp.bRepBodies.itemByName('BackPlate')
    cut(comp, shell, shell_tools(g))
    cut(comp, plate, plate_tools(g))
    zm = (g.z_stack + g.D) / 2
    mag_items = [(cyl((g.X(0.1), ym, zm), (g.X(0.1 + p['mag_t']), ym, zm), p['mag_d']),
                  f'Magnet {p["mag_d"]:.0f}x{p["mag_t"]:.0f} seam ({"upper" if i == 0 else "lower"})')
                 for i, ym in enumerate(p['mag_y'])]
    if p['stand']:
        mag_items += [(cyl((g.X(p['tip_mag_x']), g.yb + 0.1, zm_), (g.X(p['tip_mag_x']), g.yb + 0.1 + p['mag_t'], zm_), p['mag_d']),
                       f'Magnet {p["mag_d"]:.0f}x{p["mag_t"]:.0f} tip ({"back" if i == 0 else "front"})')
                      for i, zm_ in enumerate(p['tip_mag_z'])]
    mags = add_temp(comp, mag_items)
    lib = adsk.core.Application.get().materialLibraries.itemByName('Fusion Appearance Library')
    shell.appearance = make_appearance(design, 'Plastic - Matte (White)', f'Lamp {name} colour', rgb)
    plate.appearance = lib.appearances.itemByName('Plastic - Matte (White)')
    for m in mags:
        m.appearance = lib.appearances.itemByName('Paint - Enamel Glossy (Grey)')
    # Linked electronics stack
    m = adsk.core.Matrix3D.create()
    if s > 0:
        m.setToRotation(math.pi, adsk.core.Vector3D.create(0, 0, 1), adsk.core.Point3D.create(0, 0, 0))
    m.translation = adsk.core.Vector3D.create(s * g.pcx * MM, g.pcy * MM, g.z_stack * MM)
    # addByInsert into a rotated component interprets the matrix in assembly space
    # (it applies up^-1 . M . up), so pre-conjugate: pass up . M . up^-1.
    pass_m = up.copy()
    pass_m.invert()
    pass_m.transformBy(m)
    pass_m.transformBy(up)
    src = adsk.core.Application.get().data.findFileById(STACK_FILE_ID)
    comp.occurrences.addByInsert(src, pass_m, True)
    got = comp.occurrences.item(comp.occurrences.count - 1).transform2
    assert got.isEqualTo(m), f'stack placement mismatch: {got.asArray()} vs {m.asArray()}'
    # Hide keep-outs / reference meshes inside the linked stack (per-instance)
    for stack_occ in occ.childOccurrences:
        for ch in stack_occ.childOccurrences:
            ch.isLightBulbOn = ch.component.name in ('Core2_v1.3', 'M5GO_Bottom2')
    sk.isVisible = False
    return occ, g


def build_stand(root, design, name, g, appearance):
    """World-frame stand (Z up, screen faces -Y). Lying (x, y, z) -> world (x, -z, y)."""
    p, s = g.p, g.s
    W, r = p['stand_w'], p['stand_r']
    y0, y1 = -g.D - p['stand_front'], p['stand_back']
    z0, z1 = g.yb - p['stand_floor'], g.yb + p['socket_depth']
    U = adsk.fusion.BooleanTypes.UnionBooleanType
    Dif = adsk.fusion.BooleanTypes.DifferenceBooleanType
    T = tbm()
    blk = xbox(g, 0.0, W - r, y0, y1, z0, z1)                   # rounded on the outer side only
    T.booleanOperation(blk, xbox(g, 0.0, W, y0 + r, y1 - r, z0, z1), U)
    for yc in (y0 + r, y1 - r):
        T.booleanOperation(blk, cyl((g.X(W - r), yc, z0), (g.X(W - r), yc, z1), 2 * r), U)
    # V-groove: the heart's lower outline (offset by the clearance), open front and back
    groove = xbox(g, -1.0, W + 5.0, y0 - 1, y1 + 1, g.yb, z1 + 1)
    rx, ry = g.r
    nx, ny = ry, -rx
    big = 300.0
    ox, oz = nx * p['stand_clr'], -p['P'] + ny * p['stand_clr']
    outside = T.createBox(adsk.core.OrientedBoundingBox3D.create(
        P3(s * (ox + nx * big / 2), (y0 + y1) / 2, oz + ny * big / 2),
        adsk.core.Vector3D.create(s * rx, 0, ry), adsk.core.Vector3D.create(s * nx, 0, ny),
        big * 2 * MM, big * MM, (y1 - y0 + 10) * MM))
    T.booleanOperation(groove, outside, Dif)
    T.booleanOperation(blk, groove, Dif)
    # Magnet pockets in the groove floor, under the tip magnets
    for zm_ in p['tip_mag_z']:
        T.booleanOperation(blk, cyl((g.X(p['tip_mag_x']), -zm_, g.yb + 0.5),
                                    (g.X(p['tip_mag_x']), -zm_, g.yb - p['mag_t'] - p['mag_fit']),
                                    p['mag_d'] + p['mag_fit']), Dif)
    occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    comp = occ.component
    comp.name = name
    items = [(blk, 'Stand')]
    for i, zm_ in enumerate(p['tip_mag_z']):
        items.append((cyl((g.X(p['tip_mag_x']), -zm_, g.yb - 0.1 - p['mag_t']), (g.X(p['tip_mag_x']), -zm_, g.yb - 0.1), p['mag_d']),
                      f'Magnet {p["mag_d"]:.0f}x{p["mag_t"]:.0f} stand ({"back" if i == 0 else "front"})'))
    bodies = add_temp(comp, items)
    bodies[0].appearance = appearance
    lib = adsk.core.Application.get().materialLibraries.itemByName('Fusion Appearance Library')
    for m in bodies[1:]:
        m.appearance = lib.appearances.itemByName('Paint - Enamel Glossy (Grey)')
    return occ


def build():
    app = adsk.core.Application.get()
    design = adsk.fusion.Design.cast(app.activeProduct)
    design.designType = adsk.fusion.DesignTypes.ParametricDesignType
    design.fusionUnitsManager.distanceDisplayUnits = adsk.fusion.DistanceUnits.MillimeterDistanceUnits
    root = design.rootComponent
    # Colours from the firmware defaults: hers 0xFF4080, mine 0x40A0FF
    hers, g = build_lamp(root, design, 'Lamp_Hers', -1, (255, 64, 128))
    mine, _ = build_lamp(root, design, 'Lamp_Mine', +1, (64, 160, 255))
    if PARAMS['stand']:
        for lamp_occ, nm, s in ((hers, 'Stand_Hers', -1), (mine, 'Stand_Mine', +1)):
            shell_app = lamp_occ.component.bRepBodies.itemByName('Shell').appearance
            build_stand(root, design, nm, Geo(PARAMS, s), shell_app)
    print(f'heart half: W={PARAMS["R"] + PARAMS["c"]:.1f}  H={PARAMS["R"] - g.yb:.1f}  D={g.D:.1f}  '
          f'cleft={g.ycl:.1f}  foot y={g.yb:.1f}  T=({g.T[0]:.1f},{g.T[1]:.1f})  pocket centre=({g.pcx:.1f},{g.pcy:.1f})')
    app.activeViewport.fit()
