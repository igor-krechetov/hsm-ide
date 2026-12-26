"""Property tests: a seeded random multi-layer machine is built, an operation sequence is applied, and an
invariant about the visible canvas is checked.

The invariants are round-trips (the canvas must look the same again), so no knowledge of the exact
rendering is needed: undo of everything restores the empty canvas, redo restores what undo took away,
delete + undo and paste + undo restore the previous picture, and zoom reset is idempotent.
Every property also fails when the application crashes or logs an unexpected warning (checked by the runner).
"""
from . import layout
from .builder import build_machine

PROPERTIES = {}
PIXEL_TOLERANCE = 40  # differing pixels allowed between two canvas images (text anti-aliasing, blinking caret)


def prop(fn):
    PROPERTIES[fn.__name__] = fn
    return fn


def _same(ui, a, b, what):
    diff = ui.diff_pixels(a, b)

    if diff < 0:
        return f"{what}: could not compare images {a} / {b}"

    if diff > PIXEL_TOLERANCE:
        return f"{what}: {diff} pixels differ ({a.name} vs {b.name})"

    return None


def _build(ui, rng, name):
    machine = build_machine(ui, rng, depth=rng.randint(2, 4), max_children=3)
    return machine, ui.canvas_image(name + "_built")


@prop
def undo_all_restores_empty_canvas(ui, rng, name):
    build_machine(ui, rng, depth=rng.randint(2, 4), max_children=3)

    for _ in range(300):  # more than the number of edits; extra undo steps must be harmless
        ui.key("ctrl+z")

    # the view may be scrolled differently than at the start, so check that nothing is drawn, not pixel equality
    left = ui.count_pixels(ui.canvas_image(name + "_undone"))

    if left < 0 or left > PIXEL_TOLERANCE:
        return f"after undoing every edit {left} element pixels remain on the canvas (see {name}_undone.png)"

    return None


@prop
def undo_then_redo_restores_canvas(ui, rng, name):
    _, built = _build(ui, rng, name)
    steps = rng.randint(1, 12)

    for _ in range(steps):
        ui.key("ctrl+z")

    for _ in range(steps + 20):
        ui.key("ctrl+shift+z")

    return _same(ui, built, ui.canvas_image(name + "_redone"), f"after {steps} undo + redo")


@prop
def delete_all_then_undo_restores_canvas(ui, rng, name):
    _, built = _build(ui, rng, name)
    ui.key("ctrl+a")
    ui.key("Delete")
    ui.key("ctrl+z")

    return _same(ui, built, ui.canvas_image(name + "_restored"), "after select-all, delete, undo")


@prop
def paste_then_undo_restores_canvas(ui, rng, name):
    _, built = _build(ui, rng, name)
    ui.key("ctrl+a")
    ui.key("ctrl+c")
    ui.key("ctrl+v")
    ui.key("ctrl+z")

    return _same(ui, built, ui.canvas_image(name + "_restored"), "after select-all, copy, paste, undo")


@prop
def duplicate_then_undo_restores_canvas(ui, rng, name):
    _, built = _build(ui, rng, name)
    ui.key("ctrl+a")
    ui.key("ctrl+d")
    ui.key("ctrl+z")

    return _same(ui, built, ui.canvas_image(name + "_restored"), "after select-all, duplicate, undo")


@prop
def cut_then_undo_restores_canvas(ui, rng, name):
    _, built = _build(ui, rng, name)
    ui.key("ctrl+a")
    ui.key("ctrl+x")
    ui.key("ctrl+z")

    return _same(ui, built, ui.canvas_image(name + "_restored"), "after select-all, cut, undo")


@prop
def zoom_reset_is_idempotent(ui, rng, name):
    build_machine(ui, rng, depth=rng.randint(2, 3), max_children=2)
    ui.key("ctrl+0")
    reference = ui.canvas_image(name + "_reference")

    for _ in range(rng.randint(1, 12)):
        ui.key(rng.choice(["ctrl+equal", "ctrl+minus"]))

    ui.key("ctrl+0")

    return _same(ui, reference, ui.canvas_image(name + "_reset"), "after zooming and resetting zoom")


@prop
def property_panel_follows_selection(ui, rng, name):
    """The property panel shows a selected element and nothing once it is deselected or deleted."""
    machine = build_machine(ui, rng, depth=rng.randint(2, 3), max_children=2, transitions=False)
    node = rng.choice(machine.nodes())
    rect = layout.PROPERTY_ROWS_RECT

    ui.deselect()
    nothing = ui.region_pixels(rect, name + "_none")

    if nothing > PIXEL_TOLERANCE:
        return f"property panel shows {nothing} pixels with nothing selected (see {name}_none.png)"

    ui.click(*node.header_point())
    ui.key("Escape")  # leave inline rename, keep the selection
    shown = ui.region_pixels(rect, name + "_selected")

    if shown <= PIXEL_TOLERANCE:
        return f"property panel is empty for a selected element (see {name}_selected.png)"

    ui.deselect()
    after_deselect = ui.region_pixels(rect, name + "_deselected")

    if after_deselect > PIXEL_TOLERANCE:
        return f"property panel still shows {after_deselect} pixels after the selection became empty (see {name}_deselected.png)"

    ui.click(*node.header_point())
    ui.key("Escape")
    ui.key("Delete")
    after_delete = ui.region_pixels(rect, name + "_deleted")

    if after_delete > PIXEL_TOLERANCE:
        return f"property panel still shows {after_delete} pixels after the shown element was deleted (see {name}_deleted.png)"

    return None
