"""Fit-test frame for the 0.96" SSD1306 OLED module.

A small plate with a window for the glass and a pocket for the board, to
check tolerances on the printer before designing a whole body around it.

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
BOARD_W = 27.75
BOARD_H = 27.90
BOARD_THICKNESS = 1.6
GLASS_W = 26.70
GLASS_H = 19.30
GLASS_FROM_PIN_EDGE = 3.75  # board edge (pin side) to the glass edge
GLASS_ABOVE_BOARD = 2.75    # how far the glass stands proud of the board

# --- Design choices (mm) ---------------------------------------------------
BOARD_CLEARANCE = 0.20  # gap on each side between board and pocket
GLASS_CLEARANCE = 0.30  # gap on each side between glass and window
WALL = 2.0              # wall around the pocket
POCKET_DEPTH = 4.0      # board thickness plus room to grip it
# Recess for the header's solder joints, which stick out on the glass side.
SOLDER_RELIEF_W = 14.0
SOLDER_RELIEF_DEPTH = 1.5
SOLDER_RELIEF_FROM_WINDOW = 0.8  # wall left between the window and the recess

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
    plate = GLASS_ABOVE_BOARD  # front plate as thick as the glass is proud
    depth = plate + POCKET_DEPTH
    margin = 1.0  # how far cutters overshoot the faces they go through

    pocket_x = BOARD_W / 2 + BOARD_CLEARANCE
    pocket_y = BOARD_H / 2 + BOARD_CLEARANCE
    frame = box(NAME, -pocket_x - WALL, pocket_x + WALL,
                -pocket_y - WALL, pocket_y + WALL, 0, depth)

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
    return frame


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
