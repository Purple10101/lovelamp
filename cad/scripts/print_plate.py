"""Print plate for one half of Lovelamp - Heart Case v1.

Run inside Fusion with "Lovelamp - Heart Case v1" as the active document:

    ns = {}
    exec(compile(open(GEN).read(), GEN, 'exec'), ns)
    ns['build_plate']('Hers')        # or 'Mine'

It copies the printable bodies of one lamp into a new (unsaved) direct-modelling
design, laid out for FDM, then exports to cad/print/:

    Shell      front face (screen side) down; the stack pocket opens upward
    BackPlate  inner face down, so the countersinks face up
    Stand      base down

Magnets are not printed. They press into their pockets after printing.
"""
import math
import os

import adsk.core
import adsk.fusion

PRINT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'print'))
GAP = 8.0  # mm between parts on the plate

# Case world frame: Z up, the screen faces -Y. Rotating +90 deg about X sends -Y to -Z,
# so the front face (Shell) and the inner face (BackPlate) land on the bed.
FACE_DOWN = 'face_down'
AS_IS = 'as_is'


def _cm(mm):
    return mm / 10.0


def _src_body(design, comp_name, body_name):
    for occ in design.rootComponent.allOccurrences:
        if occ.component.name == comp_name:
            b = occ.bRepBodies.itemByName(body_name)
            if b:
                return b  # assembly-context proxy, world coordinates
    raise RuntimeError('body not found: %s / %s' % (comp_name, body_name))


def _orient(tbody, how):
    tbm = adsk.fusion.TemporaryBRepManager.get()
    if how == FACE_DOWN:
        m = adsk.core.Matrix3D.create()
        m.setToRotation(math.pi / 2, adsk.core.Vector3D.create(1, 0, 0), adsk.core.Point3D.create(0, 0, 0))
        tbm.transform(tbody, m)
    return tbody


def _move_to(tbody, x_mm, y_mm):
    """Translate so the bounding box min corner sits at (x, y, 0)."""
    tbm = adsk.fusion.TemporaryBRepManager.get()
    bb = tbody.boundingBox
    m = adsk.core.Matrix3D.create()
    m.translation = adsk.core.Vector3D.create(_cm(x_mm) - bb.minPoint.x, _cm(y_mm) - bb.minPoint.y, -bb.minPoint.z)
    tbm.transform(tbody, m)
    return tbody


def _size_mm(tbody):
    bb = tbody.boundingBox
    return ((bb.maxPoint.x - bb.minPoint.x) * 10, (bb.maxPoint.y - bb.minPoint.y) * 10, (bb.maxPoint.z - bb.minPoint.z) * 10)


def overhang_report(body, limit_deg=45.0):
    """Downward-facing faces that are not on the bed (sampled at one point per face)."""
    cos_lim = -math.cos(math.radians(90 - limit_deg))  # normal.z below this = steeper than limit
    bed, over = 0.0, []
    for f in body.faces:
        ok, n = f.evaluator.getNormalAtPoint(f.pointOnFace)
        if not ok:
            continue
        z = f.boundingBox.minPoint.z * 10
        if n.z < -0.999 and z < 0.01:
            bed += f.area * 100
        elif n.z < cos_lim and f.boundingBox.maxPoint.z * 10 > 0.01:
            over.append((f.area * 100, z, f.geometry.surfaceType, n.z))
    over.sort(reverse=True)
    return bed, over


def build_plate(side='Hers', export=True):
    app = adsk.core.Application.get()
    src = adsk.fusion.Design.cast(app.activeProduct)
    tbm = adsk.fusion.TemporaryBRepManager.get()

    parts = [
        ('Shell', 'Lamp_' + side, 'Shell', FACE_DOWN),
        ('BackPlate', 'Lamp_' + side, 'BackPlate', FACE_DOWN),
        ('Stand', 'Stand_' + side, 'Stand', AS_IS),
    ]
    temps = {}
    for name, comp, body, how in parts:
        temps[name] = _orient(tbm.copy(_src_body(src, comp, body)), how)

    # Layout: Shell | BackPlate on the first row, Stand on the second.
    sw, sd, _ = _size_mm(temps['Shell'])
    _move_to(temps['Shell'], 0, 0)
    _move_to(temps['BackPlate'], sw + GAP, 0)
    _move_to(temps['Stand'], 0, sd + GAP)

    doc = app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
    des = adsk.fusion.Design.cast(app.activeProduct)
    des.designType = adsk.fusion.DesignTypes.DirectDesignType
    root = des.rootComponent
    bodies = {}
    for name, *_ in parts:
        b = root.bRepBodies.add(temps[name])
        b.name = name
        bodies[name] = b

    lo = [1e9, 1e9]
    hi = [-1e9, -1e9]
    for name, b in bodies.items():
        bb = b.boundingBox
        lo = [min(lo[0], bb.minPoint.x * 10), min(lo[1], bb.minPoint.y * 10)]
        hi = [max(hi[0], bb.maxPoint.x * 10), max(hi[1], bb.maxPoint.y * 10)]
        bed, over = overhang_report(b)
        print('%-9s %5.1f x %5.1f x %4.1f mm  vol %5.1f cm3  bed contact %6.0f mm2  overhang faces >45deg: %d (%.0f mm2)'
              % ((name,) + _size_mm(b) + (b.volume, bed, len(over), sum(o[0] for o in over))))
        for a, z, st, nz in over[:6]:
            print('            %6.1f mm2 at z=%5.1f  surface type %d  normal.z %.2f' % (a, z, st, nz))
    print('plate footprint %.1f x %.1f mm' % (hi[0] - lo[0], hi[1] - lo[1]))

    if export:
        os.makedirs(PRINT_DIR, exist_ok=True)
        em = des.exportManager
        stem = 'heart_case_v1_%s' % side.lower()
        for name, b in bodies.items():
            path = os.path.join(PRINT_DIR, '%s__%s.stl' % (stem, name.lower()))
            o = em.createSTLExportOptions(b, path)
            o.meshRefinement = adsk.fusion.MeshRefinementSettings.MeshRefinementHigh
            em.execute(o)
            print('wrote', path)
        path = os.path.join(PRINT_DIR, '%s__plate.3mf' % stem)
        em.execute(em.createC3MFExportOptions(root, path))
        print('wrote', path)
    return doc
