"""Turns the solid hooded-figure statue into a body for the desk bot.

Takes enclosure/reference/jawa.stl (a solid figurine, not kept in the
repository) and:

  * hollows it, open underneath, keeping at least WALL of material;
  * replaces the sculpted face with a recess in the hood, closed by a wall
    with a window for the OLED glass;
  * carves, behind that wall, the pocket the screen carrier
    (screen_frame_test.py) sits in;
  * cuts it under the hood into a head and a body that plug together;
  * adds a round base under it for the battery, the charger and the switch.

It makes three printable pieces: jawa_head, jawa_body (with the round foot
that closes the base) and jawa_base.

Everything is built into a "JawaBody" collection, which is rebuilt on each
run, so the script can be run again and again in an open Blender session.
Wireframe boxes in "JawaBody.Reference" show the parts that go inside.

Headless run, which also writes the .stl and .blend into enclosure/out/:

    blender --background --factory-startup --python enclosure/jawa_body.py

Units are millimetres. Axes: X is the width, -Y is the front (the face),
Z is up; the statue stands on Z = 0 and the base hangs below it.

The sizes of the battery holder and the charger, and the openings for the
USB socket and the switch, are typical values, NOT measured yet.
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

# --- Screen carrier, from screen_frame_test.py (mm) -------------------------
CARRIER_W = 32.15
CARRIER_H = 32.30
CARRIER_DEPTH = 6.75
GLASS_W = 24.70
GLASS_H = 16.60
GLASS_CENTER_ABOVE_CARRIER_CENTER = 1.025

# --- Parts that must fit inside; typical sizes, to be measured (mm) ---------
HOLDER_SIZE = (77.0, 21.0, 19.0)  # single 18650 holder: length, width, height
CHARGER_SIZE = (22.0, 30.0, 6.0)  # charge and boost board: width, length, height
# Wemos D1 mini: width, height, thickness. The thickness assumes NO pin
# headers soldered on (wires go straight to the pads); with headers it is
# about 13 mm.
D1_MINI_SIZE = (25.6, 34.2, 7.0)
# Layout. Round base: the battery holder lies across the front and the
# charger sits behind it, its USB socket at the back wall, next to the
# switch. Head: the board stands behind the screen, clear of the screen's
# plug, and its USB is reached by lifting the head. Only the two power
# wires run from the base up through the body.
D1_MINI_FRONT_Y = 8.0
D1_MINI_BOTTOM_Z = 86.0

# --- Round base (mm) --------------------------------------------------------
# A tray under the figure. The body gets a round flange at its foot, which
# drops into a step at the top of the tray wall and closes it like a lid.
BASE_TOP_Z = 0.5         # top of the base; the foot of the statue is not flat
BASE_INNER_R = 43.0      # room for the holder lying down
BASE_INNER_H = 20.0
BASE_FLOOR = 2.0
BASE_LEDGE = 1.4         # step the flange rests on
BASE_RIM = 1.4           # wall left around the flange
FLANGE = 2.4             # thickness of the flange
FLANGE_CLEARANCE = 0.2   # gap between the flange and the rim around it
BASE_SEGMENTS = 128
# Openings in the back wall. Sizes and heights are placeholders until the
# charger and the switch are measured.
USB_SLOT = (10.0, 4.5)       # width, height: a USB-C plug with clearance
USB_SLOT_CENTER_UP = 5.2     # above the floor: board on 2 mm supports
SWITCH_SLOT = (7.0, 3.0)     # lever of an SS12D00 slide switch and its travel
SWITCH_SLOT_CENTER_UP = 12.0
SWITCH_ANGLE = 35.0          # degrees round from the back, towards +X

# --- Hollowing (mm) ---------------------------------------------------------
WALL = 2.4
AXIS_Y = -1.5        # the hollow is measured outwards from this vertical line
CAVITY_STEP = 1.0    # height between the rings of the hollow
CAVITY_SEGMENTS = 180
CAVITY_MIN_R = 0.3
# The hollow is measured at points about 1 mm apart; the wall may be a
# little thinner between them, so they are kept this much further in.
CAVITY_CLEARANCE = WALL + 0.4

# --- Face, measured on the statue (mm) --------------------------------------
# The opening of the hood is an arch; the recess follows it.
FACE_HALF_W = 21.0
FACE_BOTTOM = 92.0
FACE_TOP = 124.0
FACE_TOP_CORNER = 19.0
FACE_BOTTOM_CORNER = 5.0
FACE_RIM = 2.4           # solid kept around the recess, inside the head
FACE_WALL_FRONT = -18.0  # Y of the front of the wall the screen looks through
FACE_WALL = 2.0
FACE_Z = 105.0           # height of the centre of the glass
WINDOW_MARGIN = 1.5      # carrier front plate left visible around the glass
POCKET_CLEARANCE = 0.2   # gap on each side between carrier and pocket
# The carrier is pressed into its pocket from behind and held by crush
# ribs: thin ridges on the side walls, slightly tighter than the carrier,
# that give way as it goes in. Push it out through the window to remove it.
RIB_INTERFERENCE = 0.15  # how much each rib is tighter than the carrier
RIB_HALF_WIDTH = 0.7
RIB_LEAD_IN = 1.5        # ramp at the mouth of the pocket
RIB_HEIGHTS = (-9.0, 9.0)  # above the centre of the carrier, on each side

# --- Split into head and body (mm) ------------------------------------------
# A level cut just under the hem of the hood. The body gets a collar that
# goes up into the head, so the head locates on it and cannot turn.
SPLIT_Z = 75.0
COLLAR_HEIGHT = 4.0      # how far the collar goes up into the head
COLLAR_WALL = 1.6
COLLAR_CLEARANCE = 0.25  # gap between the collar and the inside of the head
COLLAR_ROOT = 10.0       # how far down the collar is rooted in the body wall
COLLAR_LEAD_IN = 0.6     # bevel at the top of the collar, to start it easily

COLLECTION = "JawaBody"
REFERENCE = "JawaBody.Reference"
NAME = "jawa_body"
HEAD_NAME = "jawa_head"
BASE_NAME = "jawa_base"
TEST_NAME = "jawa_pocket_test"

BASE_OUTER_R = BASE_INNER_R + BASE_LEDGE + BASE_RIM
FLANGE_R = BASE_INNER_R + BASE_LEDGE - FLANGE_CLEARANCE
BASE_LEDGE_Z = BASE_TOP_Z - FLANGE
BASE_FLOOR_Z = BASE_LEDGE_Z - BASE_INNER_H   # top of the floor
BASE_BOTTOM_Z = BASE_FLOOR_Z - BASE_FLOOR
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "reference", "jawa.stl")
OUT_DIR = os.path.join(HERE, "out")

CARRIER_FRONT = FACE_WALL_FRONT + FACE_WALL
CARRIER_Z = FACE_Z - GLASS_CENTER_ABOVE_CARRIER_CENTER
# The head stays solid in front of this Y: as far back as the carrier
# reaches, so the pocket holds its whole depth.
FACE_BLOCK_BACK = CARRIER_FRONT + CARRIER_DEPTH
FRONT = -200.0  # a Y well in front of the figure, where cutters start


def collection(name, parent=None):
    """Returns the named collection emptied of objects, creating it if needed."""
    found = bpy.data.collections.get(name)
    if found is None:
        found = bpy.data.collections.new(name)
        (parent or bpy.context.scene.collection).children.link(found)
    for obj in list(found.objects):
        remove(obj)
    return found


def remove(obj):
    mesh = obj.data
    bpy.data.objects.remove(obj, do_unlink=True)
    if mesh is not None and mesh.users == 0:
        bpy.data.meshes.remove(mesh)


def new_object(name, verts, faces, target):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    work = bmesh.new()
    work.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(work, faces=work.faces)
    work.to_mesh(mesh)
    work.free()
    obj = bpy.data.objects.new(name, mesh)
    target.objects.link(obj)
    return obj


def box(name, x0, x1, y0, y1, z0, z1, target):
    verts = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    faces = [(0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4),
             (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)]
    return new_object(name, verts, faces, target)


def wedge_x(name, x0, x1, outline_yz, target):
    """Triangle in YZ, extruded from x0 to x1."""
    verts = [(x, y, z) for x in (x0, x1) for y, z in outline_yz]
    faces = [(0, 1, 2), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)]
    return new_object(name, verts, faces, target)


def arch_prism(name, grow, y0, y1, target):
    """The arch of the face, `grow` mm larger all round, from y0 to y1."""
    half_w = FACE_HALF_W + grow
    top, bottom = FACE_TOP + grow, FACE_BOTTOM - grow
    outline = []
    corners = ((1, 1, 0, FACE_TOP_CORNER + grow), (-1, 1, 90, FACE_TOP_CORNER + grow),
               (-1, -1, 180, FACE_BOTTOM_CORNER + grow), (1, -1, 270, FACE_BOTTOM_CORNER + grow))
    for sx, sz, start, radius in corners:
        cx = sx * (half_w - radius)
        cz = (top - radius) if sz > 0 else (bottom + radius)
        for step in range(13):
            angle = math.radians(start + 90 * step / 12)
            outline.append((cx + radius * math.cos(angle), cz + radius * math.sin(angle)))
    count = len(outline)
    verts = [(x, y, z) for y in (y0, y1) for x, z in outline]
    faces = [tuple(range(count)), tuple(range(count, 2 * count))]
    for i in range(count):
        j = (i + 1) % count
        faces.append((i, j, count + j, count + i))
    return new_object(name, verts, faces, target)


def boolean(target, tool, operation="DIFFERENCE"):
    """Applies a boolean with `tool` to `target` and removes the tool."""
    modifier = target.modifiers.new(name="boolean", type="BOOLEAN")
    modifier.operation = operation
    modifier.solver = "MANIFOLD"
    modifier.object = tool
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    remove(tool)


def import_statue(target):
    if not os.path.exists(SOURCE):
        sys.exit("Missing " + SOURCE + ": put the statue STL there first.")
    before = set(bpy.data.objects)
    bpy.ops.wm.stl_import(filepath=SOURCE)
    statue = next(obj for obj in bpy.data.objects if obj not in before)
    for owner in list(statue.users_collection):
        owner.objects.unlink(statue)
    target.objects.link(statue)
    statue.name = NAME
    statue.data.name = NAME
    return statue


def surface_tree(obj):
    """Search tree of the statue's skin, without the flat underside.

    The underside is left out because the hollow goes through it: the base
    is open.
    """
    work = bmesh.new()
    work.from_mesh(obj.data)
    underside = [face for face in work.faces
                 if face.normal.z < -0.5 and max(v.co.z for v in face.verts) < 1.0]
    bmesh.ops.delete(work, geom=underside, context="FACES_ONLY")
    tree = BVHTree.FromBMesh(work)
    top = max(v.co.z for v in work.verts)
    work.free()
    return tree, top


def direction(index):
    angle = 2 * math.pi * index / CAVITY_SEGMENTS
    return Vector((math.cos(angle), math.sin(angle), 0.0))


def polar_solid(name, heights, rows, target):
    """Closed solid through rings of radii measured from the vertical axis.

    Each row holds one radius per direction; the top closes in a point.
    """
    verts = []
    for z, row in zip(heights, rows):
        for index, radius in enumerate(row):
            reach = direction(index) * max(radius, CAVITY_MIN_R)
            verts.append((reach.x, AXIS_Y + reach.y, z))
    n = CAVITY_SEGMENTS
    faces = [tuple(range(n))]
    for ring in range(len(heights) - 1):
        low, high = ring * n, (ring + 1) * n
        for i in range(n):
            j = (i + 1) % n
            faces.append((low + i, low + j, high + j, high + i))
    pole = len(verts)
    verts.append((0.0, AXIS_Y, heights[-1] + CAVITY_MIN_R))
    last = (len(heights) - 1) * n
    for i in range(n):
        faces.append((last + i, last + (i + 1) % n, pole))
    return new_object(name, verts, faces, target)


def face_block(grow, target):
    """The part of the head kept solid around the face, `grow` mm larger."""
    half_w = FACE_HALF_W + FACE_RIM + grow
    return box("face_block", -half_w, half_w, FRONT, FACE_BLOCK_BACK + grow,
               FACE_BOTTOM - FACE_RIM - grow, FACE_TOP + FACE_RIM + grow, target)


def face_wedge(grow, target):
    """45 degree wedge under the face block, so its underside prints."""
    half_w = FACE_HALF_W + FACE_RIM + grow
    back = FACE_BLOCK_BACK + grow * (1 + math.sqrt(2))
    top = FACE_BOTTOM - FACE_RIM + 0.01
    return wedge_x("face_wedge", -half_w, half_w,
                   [(back, top), (FRONT, top), (FRONT, top - (back - FRONT))], target)


class Cavity:
    """The hollow, as rings of radii measured from a vertical axis.

    For every height and direction it goes as far out as it can while
    leaving WALL of material, and it never narrows upwards faster than
    45 degrees, so its ceilings print without supports.
    """

    def __init__(self, tree, top):
        self.tree = tree
        count = int((top - 1.0) / CAVITY_STEP)
        self.heights = [1.0 + CAVITY_STEP * i for i in range(count)]
        self.radii = [[self.reach(z, j) for j in range(CAVITY_SEGMENTS)] for z in self.heights]
        self.limit_overhangs()
        self.trim_top()

    def point(self, ring, index):
        return Vector((0.0, AXIS_Y, self.heights[ring])) + direction(index) * self.radii[ring][index]

    def reach(self, z, index):
        """How far out from the axis one can go and stay clear of the skin.

        Walks outwards, each step as long as the room left at that point,
        so the whole way out is clear, not only its end: a fold of the
        robe that comes close to the path stops it.
        """
        origin, way = Vector((0.0, AXIS_Y, z)), direction(index)
        travelled = 0.0
        for _ in range(200):
            room = self.tree.find_nearest(origin + way * travelled)[3] - CAVITY_CLEARANCE
            if room < 0.02:
                break
            travelled += room
        return travelled

    def limit_overhangs(self):
        above = [0.0] * CAVITY_SEGMENTS
        for ring in reversed(range(len(self.heights))):
            row = self.radii[ring]
            for index in range(CAVITY_SEGMENTS):
                row[index] = min(row[index], above[index] + CAVITY_STEP)
            above = row

    def trim_top(self):
        last = max(ring for ring, row in enumerate(self.radii) if max(row) >= 1.0)
        self.heights = self.heights[:last + 1]
        self.radii = [[max(r, CAVITY_MIN_R) for r in row] for row in self.radii[:last + 1]]

    def thinnest_wall(self):
        """Smallest distance from the surface of the hollow to the skin.

        Checked at every point of the hollow and halfway to its neighbours.
        """
        thinnest = float("inf")
        for ring in range(len(self.heights)):
            for index in range(CAVITY_SEGMENTS):
                here = self.point(ring, index)
                probes = [here, (here + self.point(ring, (index + 1) % CAVITY_SEGMENTS)) / 2]
                if ring + 1 < len(self.heights):
                    probes.append((here + self.point(ring + 1, index)) / 2)
                for probe in probes:
                    thinnest = min(thinnest, self.tree.find_nearest(probe)[3])
        return thinnest

    def holds(self, x0, x1, y0, y1, z0, z1):
        """Whether an upright box is entirely inside the hollow."""
        for ring, z in enumerate(self.heights):
            if not z0 - CAVITY_STEP <= z <= z1 + CAVITY_STEP:
                continue
            for x in (x0, x1):
                for y in (y0, y1):
                    offset = Vector((x, y - AXIS_Y, 0.0))
                    turn = math.atan2(offset.y, offset.x) / (2 * math.pi) * CAVITY_SEGMENTS
                    low = math.floor(turn) % CAVITY_SEGMENTS
                    room = min(self.radii[ring][low], self.radii[ring][(low + 1) % CAVITY_SEGMENTS])
                    if offset.length > room:
                        return False
        return z1 <= self.heights[-1]

    def solid(self, name, target):
        """The hollow as a closed mesh, reaching below the base to open it."""
        return polar_solid(name, [-1.0] + self.heights, [self.radii[0]] + self.radii, target)

    def row(self, z):
        """Radii of the ring nearest to height z."""
        ring = min(max(round(z - self.heights[0]), 0), len(self.heights) - 1)
        return self.radii[ring]

    def narrowest(self, z0, z1):
        """Per direction, the smallest radius between two heights."""
        rows = [row for z, row in zip(self.heights, self.radii)
                if z0 - CAVITY_STEP <= z <= z1 + CAVITY_STEP]
        return [min(column) for column in zip(*rows)]


def build(target):
    body = import_statue(target)
    tree, top = surface_tree(body)
    cavity = Cavity(tree, top)
    hollow = cavity.solid("hollow", target)

    # Keep the head solid around the face, and put a 45 degree wedge under
    # that block so its underside prints without supports.
    boolean(hollow, face_block(0.0, target))
    boolean(hollow, face_wedge(0.0, target))
    boolean(body, hollow)

    # The recess of the hood, which removes the sculpted face.
    boolean(body, arch_prism("face_recess", 0.0, FRONT, FACE_WALL_FRONT, target))
    # The statue has grooves around the face deeper than the recess; this
    # plate fills them so the wall behind the recess has no holes.
    boolean(body, arch_prism("face_plate", 1.5, FACE_WALL_FRONT, FACE_BLOCK_BACK, target),
            operation="UNION")

    carve_screen_seat(body, target)
    return body, cavity


def crush_rib(name, side, z, target):
    """Ridge along one side wall of the pocket; `side` is -1 or +1."""
    wall = side * (CARRIER_W / 2 + POCKET_CLEARANCE)
    peak = wall - side * (POCKET_CLEARANCE + RIB_INTERFERENCE)
    root = wall + side * 0.3  # inside the wall, so the rib merges with it
    mouth, end = FACE_BLOCK_BACK, CARRIER_FRONT
    points = [(root, y, z + dz) for y in (mouth, end)
              for dz in (-RIB_HALF_WIDTH, RIB_HALF_WIDTH)]
    points += [(wall, mouth, z), (peak, mouth - RIB_LEAD_IN, z), (peak, end, z)]
    work = bmesh.new()
    bmesh.ops.convex_hull(work, input=[work.verts.new(point) for point in points])
    bmesh.ops.recalc_face_normals(work, faces=work.faces)
    mesh = bpy.data.meshes.new(name)
    work.to_mesh(mesh)
    work.free()
    rib = bpy.data.objects.new(name, mesh)
    target.objects.link(rib)
    return rib


def carve_screen_seat(obj, target):
    """Pocket for the screen carrier, its crush ribs, and the window."""
    pocket_x = CARRIER_W / 2 + POCKET_CLEARANCE
    pocket_z = CARRIER_H / 2 + POCKET_CLEARANCE
    boolean(obj, box("carrier_pocket", -pocket_x, pocket_x,
                     CARRIER_FRONT, FACE_BLOCK_BACK + 1.0,
                     CARRIER_Z - pocket_z, CARRIER_Z + pocket_z, target))
    for side in (-1, 1):
        for height in RIB_HEIGHTS:
            boolean(obj, crush_rib("crush_rib", side, CARRIER_Z + height, target),
                    operation="UNION")

    # Window through the wall: the glass plus a rim of the carrier front.
    window_x = GLASS_W / 2 + WINDOW_MARGIN
    window_z = GLASS_H / 2 + WINDOW_MARGIN
    boolean(obj, box("window", -window_x, window_x, FACE_WALL_FRONT - 1, CARRIER_FRONT + 1,
                     FACE_Z - window_z, FACE_Z + window_z, target))


def build_pocket_test(target):
    """Small frame with the same pocket, ribs and window as the head.

    Printed standing up, as the pocket stands in the head, it checks how
    tightly the carrier goes in before printing the whole head.
    """
    frame = 3.5
    half_w = CARRIER_W / 2 + POCKET_CLEARANCE + frame
    half_h = CARRIER_H / 2 + POCKET_CLEARANCE + frame
    test = box(TEST_NAME, -half_w, half_w, FACE_WALL_FRONT, FACE_BLOCK_BACK,
               CARRIER_Z - half_h, CARRIER_Z + half_h, target)
    carve_screen_seat(test, target)
    return test


def collar_opening(cavity):
    """Per direction, the radius of the hole through the collar."""
    inside_head = cavity.narrowest(SPLIT_Z, SPLIT_Z + COLLAR_HEIGHT)
    return [r - COLLAR_CLEARANCE - COLLAR_WALL for r in inside_head]


def build_collar(cavity, target):
    """Ring that stands on the body and goes up into the head.

    Above the cut it is a sleeve that fits the inside of the head. Below
    it thickens at 45 degrees until it merges with the body wall, so it
    prints without supports.
    """
    opening = collar_opening(cavity)
    sleeve = [r + COLLAR_WALL for r in opening]
    top = SPLIT_Z + COLLAR_HEIGHT

    below = [SPLIT_Z - COLLAR_ROOT + CAVITY_STEP * i
             for i in range(int(COLLAR_ROOT / CAVITY_STEP) + 1)]
    heights = below + [SPLIT_Z, top - COLLAR_LEAD_IN, top]
    rows = [[r + 0.6 for r in cavity.row(z)] for z in below]  # into the wall
    rows += [sleeve, sleeve, [r - COLLAR_LEAD_IN for r in sleeve]]
    collar = polar_solid("collar", heights, rows, target)

    flare_from = SPLIT_Z - 2.0
    bore_heights = [below[0] - 1.0] + below + [top + 1.0]
    bore_rows = [[r + max(flare_from - z, 0.0) for r in opening] for z in bore_heights]
    boolean(collar, polar_solid("collar_bore", bore_heights, bore_rows, target))

    # Keep clear of what is solid inside the head, around the face.
    boolean(collar, face_block(COLLAR_CLEARANCE, target))
    boolean(collar, face_wedge(COLLAR_CLEARANCE, target))
    return collar


def loose_parts(obj):
    """Separates the unconnected pieces of a mesh, largest first."""
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    parts = sorted(bpy.context.selected_objects, key=lambda part: -len(part.data.vertices))
    bpy.ops.object.select_all(action="DESELECT")
    return parts


FAR = 400.0  # beyond the figure in every direction


def parts_above(shell, z, target):
    """The unconnected pieces of the shell above height z, largest first."""
    upper = shell.copy()
    upper.data = shell.data.copy()
    target.objects.link(upper)
    boolean(upper, box("below_cut", -FAR, FAR, -FAR, FAR, -FAR, z, target))
    return loose_parts(upper)


def split(shell, cavity, target):
    """Cuts the shell into head and body, and adds the collar to the body."""
    head, *not_hood = parts_above(shell, SPLIT_Z, target)
    for part in not_hood:
        remove(part)
    head.name = HEAD_NAME
    head.data.name = HEAD_NAME

    # Bits of the body that reach above the cut (the tip of the blaster)
    # are not part of the hood and stay on the body. They are taken from
    # slightly below the cut so they overlap the body and merge with it.
    hood, *strays = parts_above(shell, SPLIT_Z - 0.2, target)
    remove(hood)
    boolean(shell, box("above_cut", -FAR, FAR, -FAR, FAR, SPLIT_Z, FAR, target))
    for stray in strays:
        boolean(shell, stray, operation="UNION")

    boolean(shell, build_collar(cavity, target), operation="UNION")
    shell.name = NAME
    for piece in (head, shell):
        remove_specks(piece)
    return head, shell


def disc(name, radius, z0, z1, target):
    """Upright cylinder centred on the axis of the figure."""
    ring = [(radius * math.cos(2 * math.pi * i / BASE_SEGMENTS),
             AXIS_Y + radius * math.sin(2 * math.pi * i / BASE_SEGMENTS))
            for i in range(BASE_SEGMENTS)]
    n = BASE_SEGMENTS
    verts = [(x, y, z) for z in (z0, z1) for x, y in ring]
    faces = [tuple(range(n)), tuple(range(n, 2 * n))]
    for i in range(n):
        j = (i + 1) % n
        faces.append((i, j, n + j, n + i))
    return new_object(name, verts, faces, target)


def wall_slot(name, angle, size, center_up, target):
    """Cutter for an opening through the wall of the base.

    `angle` is measured in degrees round from the back (+Y) towards +X.
    """
    width, height = size
    turn = math.radians(angle)
    outwards = Vector((math.sin(turn), math.cos(turn), 0.0))
    across = Vector((math.cos(turn), -math.sin(turn), 0.0))
    middle = Vector((0.0, AXIS_Y, BASE_FLOOR_Z + center_up))
    verts = []
    for up in (-height / 2, height / 2):
        for reach in (BASE_INNER_R - 1.0, BASE_OUTER_R + 1.0):
            for side in (-width / 2, width / 2):
                verts.append(tuple(middle + outwards * reach + across * side
                                   + Vector((0.0, 0.0, up))))
    faces = [(0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4),
             (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)]
    return new_object(name, verts, faces, target)


def add_flange(body, cavity, target):
    """Gives the body a round foot that closes the base, open in the middle."""
    boolean(body, disc("flange", FLANGE_R, BASE_LEDGE_Z, BASE_TOP_Z, target),
            operation="UNION")
    foot = cavity.radii[0]
    boolean(body, polar_solid("flange_hole", [BASE_LEDGE_Z - 1.0, 1.5], [foot, foot], target))
    remove_specks(body)


def build_base(target):
    """The tray: floor, wall with a step for the flange, and its openings."""
    base = disc(BASE_NAME, BASE_OUTER_R, BASE_BOTTOM_Z, BASE_TOP_Z, target)
    boolean(base, disc("base_room", BASE_INNER_R, BASE_FLOOR_Z, BASE_TOP_Z + 1.0, target))
    boolean(base, disc("base_step", FLANGE_R + FLANGE_CLEARANCE,
                       BASE_LEDGE_Z, BASE_TOP_Z + 1.0, target))
    boolean(base, wall_slot("usb_slot", 0.0, USB_SLOT, USB_SLOT_CENTER_UP, target))
    boolean(base, wall_slot("switch_slot", SWITCH_ANGLE, SWITCH_SLOT,
                            SWITCH_SLOT_CENTER_UP, target))
    return base


def holder_box():
    """The battery holder lying across the base, as far forward as it goes."""
    length, width, height = HOLDER_SIZE
    reach = BASE_INNER_R - 0.5
    forward = math.sqrt(reach ** 2 - (length / 2) ** 2) - width / 2
    center = AXIS_Y - forward
    return (-length / 2, length / 2, center - width / 2, center + width / 2,
            BASE_FLOOR_Z, BASE_FLOOR_Z + height)


def charger_box():
    """The charger behind the holder, its end against the back wall."""
    width, length, height = CHARGER_SIZE
    back = AXIS_Y + math.sqrt(BASE_INNER_R ** 2 - (width / 2) ** 2)
    return (-width / 2, width / 2, back - length, back,
            BASE_FLOOR_Z + 2.0, BASE_FLOOR_Z + 2.0 + height)


def in_base(x0, x1, y0, y1, z0, z1):
    """Whether an upright box is inside the room of the base."""
    corners_in = all(math.hypot(x, y - AXIS_Y) <= BASE_INNER_R
                     for x in (x0, x1) for y in (y0, y1))
    return corners_in and z0 >= BASE_FLOOR_Z and z1 <= BASE_LEDGE_Z


def d1_mini_box():
    """The board standing on its short edge, in the head behind the screen."""
    width, height, thickness = D1_MINI_SIZE
    return (-width / 2, width / 2, D1_MINI_FRONT_Y, D1_MINI_FRONT_Y + thickness,
            D1_MINI_BOTTOM_Z, D1_MINI_BOTTOM_Z + height)


def build_reference(target):
    """Wireframe volumes of the parts that go inside, to check the fit."""
    made = [box("ref_screen_carrier", -CARRIER_W / 2, CARRIER_W / 2,
                CARRIER_FRONT, CARRIER_FRONT + CARRIER_DEPTH,
                CARRIER_Z - CARRIER_H / 2, CARRIER_Z + CARRIER_H / 2, target),
            box("ref_18650_holder", *holder_box(), target),
            box("ref_charger_assumed", *charger_box(), target),
            box("ref_d1_mini", *d1_mini_box(), target)]
    for obj in made:
        obj.display_type = "WIRE"
        obj.hide_render = True


def islands(work):
    """The groups of connected vertices of a mesh."""
    seen = set()
    for vert in work.verts:
        if vert.index in seen:
            continue
        seen.add(vert.index)
        group, pending = [vert], [vert]
        while pending:
            for edge in pending.pop().link_edges:
                for other in edge.verts:
                    if other.index not in seen:
                        seen.add(other.index)
                        group.append(other)
                        pending.append(other)
        yield group


def remove_specks(obj, smaller_than=1.0):
    """Deletes loose crumbs the booleans can leave where surfaces graze."""
    work = bmesh.new()
    work.from_mesh(obj.data)
    crumbs = []
    for group in islands(work):
        spans = [max(v.co[axis] for v in group) - min(v.co[axis] for v in group)
                 for axis in range(3)]
        if max(spans) < smaller_than:
            crumbs.extend(group)
    bmesh.ops.delete(work, geom=crumbs, context="VERTS")
    work.to_mesh(obj.data)
    work.free()
    return len(crumbs)


def piece_report(obj):
    """Size, volume and whether the mesh is one closed solid."""
    work = bmesh.new()
    work.from_mesh(obj.data)
    open_edges = sum(1 for edge in work.edges if not edge.is_manifold)
    volume = work.calc_volume()
    pieces = sum(1 for _ in islands(work))
    work.free()
    size = obj.dimensions
    return {"size_mm": [round(size.x, 2), round(size.y, 2), round(size.z, 2)],
            "volume_cm3": round(volume / 1000, 2),
            "open_edges": open_edges,
            "pieces": pieces}


def report(head, body, base, test, cavity):
    holder, charger = holder_box(), charger_box()
    return {"head": piece_report(head),
            "body": piece_report(body),
            "base": piece_report(base),
            "pocket_test": piece_report(test),
            "thinnest_wall_mm": round(cavity.thinnest_wall(), 2),
            "collar_hole_mm": [round(2 * min(collar_opening(cavity)), 1),
                               round(2 * max(collar_opening(cavity)), 1)],
            "holder_fits_base": in_base(*holder),
            "charger_fits_base": in_base(*charger),
            "gap_holder_to_charger_mm": round(charger[2] - holder[3], 1),
            "d1_mini_fits_head": cavity.holds(*d1_mini_box())}


def export(obj, name):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.wm.stl_export(filepath=os.path.join(OUT_DIR, name + ".stl"),
                          export_selected_objects=True)


def main():
    target = collection(COLLECTION)
    shell, cavity = build(target)
    head, body = split(shell, cavity, target)
    add_flange(body, cavity, target)
    base = build_base(target)
    test = build_pocket_test(target)
    build_reference(collection(REFERENCE, parent=target))

    summary = report(head, body, base, test, cavity)
    print("REPORT", summary)
    test.location.x = 2 * BASE_OUTER_R  # shown beside the figure, not inside it

    if bpy.app.background:
        os.makedirs(OUT_DIR, exist_ok=True)
        export(head, HEAD_NAME)
        export(body, NAME)
        export(base, BASE_NAME)
        export(test, TEST_NAME)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT_DIR, NAME + ".blend"))
        for piece in (summary["head"], summary["body"], summary["base"],
                      summary["pocket_test"]):
            if piece["open_edges"] or piece["pieces"] != 1:
                sys.exit("A piece is not one closed solid.")
    return summary


REPORT = main()
