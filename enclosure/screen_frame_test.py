"""Carrier frame for the 0.96" OLED module.

A small plate with a window for the glass and a pocket for the board. It
started as a fit test for the printer and is now the piece that presses
into the head of the body (see jawa_body.py).

Run with Blender (no window needed):

    blender --background --factory-startup --python enclosure/screen_frame_test.py

Writes screen_frame_test.stl, .blend and (when rendering works) front and
back preview images into enclosure/out/. Units are millimetres. Print it with the front face on the
bed: no supports needed.

Axes: X is the width, +Y is the edge with the pin header, Z is the depth
(the front face is at Z = 0, the board goes in from the back).
"""

import os
import sys

import bmesh
import bpy

# --- Measured on the module (mm) -------------------------------------------
# Second module: SSD1315, yellow and blue, measured with a caliper. The
# first one (SSD1306, board 27.75 x 27.90, glass 26.70 x 19.30) is in the
# history of this file.
BOARD_W = 26.10
BOARD_H = 26.15
GLASS_W = 24.70
GLASS_H = 16.60
GLASS_FROM_PIN_EDGE = 3.75  # board edge (pin side) to the glass edge
TOTAL_THICKNESS = 2.70      # back of the board to the front of the glass
FLEX_W = 12.0               # flex cable below the glass

# --- Design choices (mm) ---------------------------------------------------
# Outside of the frame. The pocket in the body was printed and checked
# against this size, so it stays fixed whatever board goes inside; a
# smaller board only makes the walls thicker.
OUTER_W = 32.15
OUTER_H = 32.30
BOARD_CLEARANCE = 0.20  # gap on each side between board and pocket
GLASS_CLEARANCE = 0.30  # gap on each side between glass and window
# Front plate. Thicker than the glass stands proud of the board (less than
# TOTAL_THICKNESS), so the glass sits recessed in its window and the
# recesses cut into the back of the plate keep a printable skin.
FRONT_PLATE = 2.75
POCKET_DEPTH = 4.0      # board thickness plus room to grip it
# Recess for the header's solder joints, which stick out on the glass side.
SOLDER_RELIEF_W = 14.0
SOLDER_RELIEF_DEPTH = 1.5
SOLDER_RELIEF_FROM_WINDOW = 0.8  # wall left between the window and the recess
# Room for the flex cable, which leaves the glass at its lower edge, runs
# down the front of the board and folds round its edge. Squeezing it
# blanks the screen and can break it.
FLEX_RELIEF_W = FLEX_W + 3.0  # 1.5 mm free on each side
FLEX_RELIEF_DEPTH = 1.75  # into the back of the front plate, below the window
FLEX_NOTCH_DEPTH = 1.2    # into the pocket wall, for the fold

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
NAME = "screen_frame_test"


def box(name, x0, x1, y0, y1, z0, z1):
    """Adds an axis-aligned box given its two opposite corners."""
    bpy.ops.mesh.primitive_cube_add(size=1)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (x1 - x0, y1 - y0, z1 - z0)
    obj.location = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return obj


def cut(target, cutter):
    """Subtracts `cutter` from `target` and removes the cutter."""
    modifier = target.modifiers.new(name="cut", type="BOOLEAN")
    modifier.operation = "DIFFERENCE"
    modifier.solver = "EXACT"
    modifier.object = cutter
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    bpy.data.objects.remove(cutter, do_unlink=True)


def build():
    plate = FRONT_PLATE
    depth = plate + POCKET_DEPTH
    margin = 1.0  # how far cutters overshoot the faces they go through

    pocket_x = BOARD_W / 2 + BOARD_CLEARANCE
    pocket_y = BOARD_H / 2 + BOARD_CLEARANCE
    frame = box(NAME, -OUTER_W / 2, OUTER_W / 2,
                -OUTER_H / 2, OUTER_H / 2, 0, depth)

    # Pocket for the board, open at the back.
    cut(frame, box("pocket", -pocket_x, pocket_x, -pocket_y, pocket_y,
                   plate, depth + margin))

    # Window for the glass, through the front plate.
    glass_top = BOARD_H / 2 - GLASS_FROM_PIN_EDGE
    glass_bottom = glass_top - GLASS_H
    window_x = GLASS_W / 2 + GLASS_CLEARANCE
    window_top = glass_top + GLASS_CLEARANCE
    cut(frame, box("window", -window_x, window_x,
                   glass_bottom - GLASS_CLEARANCE, window_top, -margin, plate + margin))

    # Recess for the solder joints, cut into the back of the front plate.
    cut(frame, box("solder_relief", -SOLDER_RELIEF_W / 2, SOLDER_RELIEF_W / 2,
                   window_top + SOLDER_RELIEF_FROM_WINDOW, pocket_y,
                   plate - SOLDER_RELIEF_DEPTH, plate + margin))

    # Room for the flex cable: a recess in the back of the front plate from
    # the window down, and a notch in the pocket wall for the fold. The
    # front face and the outside of the frame stay closed.
    flex_x = FLEX_RELIEF_W / 2
    flex_floor = plate - FLEX_RELIEF_DEPTH
    notch_bottom = -pocket_y - FLEX_NOTCH_DEPTH
    cut(frame, box("flex_relief", -flex_x, flex_x,
                   notch_bottom, glass_bottom - GLASS_CLEARANCE + 0.1,
                   flex_floor, plate + margin))
    cut(frame, box("flex_notch", -flex_x, flex_x,
                   notch_bottom, -pocket_y + 0.1,
                   flex_floor, depth + margin))
    tidy(frame)
    return frame


def tidy(obj):
    """Triangulates and drops the zero-area faces the cuts leave behind.

    Left in, they are lost when the STL is read back and open a few edges.
    """
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    bmesh.ops.dissolve_degenerate(mesh, dist=1e-4, edges=mesh.edges)
    mesh.to_mesh(obj.data)
    mesh.free()


def report(obj):
    """Prints size and checks the mesh is a closed solid a slicer accepts."""
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    open_edges = sum(1 for edge in mesh.edges if not edge.is_manifold)
    volume = mesh.calc_volume()
    mesh.free()
    size = obj.dimensions
    print(f"SIZE {size.x:.2f} x {size.y:.2f} x {size.z:.2f} mm")
    print(f"VOLUME {volume / 1000:.2f} cm3")
    print(f"OPEN_EDGES {open_edges}")
    return open_edges == 0


def render(obj, path, camera_location):
    """Best-effort preview image; rendering needs a GPU context."""
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=camera_location)
    camera = bpy.context.active_object
    constraint = camera.constraints.new(type="TRACK_TO")
    constraint.target = obj
    constraint.track_axis = "TRACK_NEGATIVE_Z"
    constraint.up_axis = "UP_Y"
    camera.data.clip_end = 1000
    scene.camera = camera
    scene.render.resolution_x = 900
    scene.render.resolution_y = 700
    scene.render.filepath = path
    for engine in ("BLENDER_WORKBENCH", "BLENDER_EEVEE"):
        try:
            scene.render.engine = engine
            bpy.ops.render.render(write_still=True)
            print(f"RENDER ok with {engine}")
            return True
        except Exception as error:  # noqa: BLE001 - report and try the next engine
            print(f"RENDER failed with {engine}: {error}")
    return False


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUT_DIR, exist_ok=True)

    frame = build()
    solid = report(frame)

    bpy.ops.object.select_all(action="DESELECT")
    frame.select_set(True)
    bpy.context.view_layer.objects.active = frame
    bpy.ops.wm.stl_export(filepath=os.path.join(OUT_DIR, NAME + ".stl"),
                          export_selected_objects=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT_DIR, NAME + ".blend"))
    render(frame, os.path.join(OUT_DIR, NAME + "_front.png"), (45, -55, -60))
    render(frame, os.path.join(OUT_DIR, NAME + "_back.png"), (45, -55, 70))

    if not solid:
        sys.exit("The mesh is not a closed solid.")


main()
