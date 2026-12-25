"""Predefined GUI scenarios. Each is a function(ui, rng) run on a fresh tab with the standard fixture.

A scenario passes when the application survives and logs no unexpected warnings.
Register new ones with @scenario (optionally @scenario(fixture=False) to start from an empty tab).
"""
import time

from . import layout
from .builder import build_machine, connect

SCENARIOS = {}

# Standard fixture layout (window coordinates, 100% zoom): parent P with child C, sibling S, P -> S transition
P_POINT = (600, 450)  # P body (a header click would start an inline rename)
C_POINT = (449, 238)
S_POINT = (919, 168)


def scenario(fn=None, *, fixture=True):
    def register(f):
        f.fixture = fixture
        SCENARIOS[f.__name__] = f
        return f

    return register(fn) if fn else register


def build_fixture(ui):
    """P (large parent) with child C, sibling S, and a transition P -> S."""
    ui.palette_drop("state", 300, 150)  # P: 300..538 x 150..288
    ui.click(419, 168)  # select P so its grips exist
    ui.drag(538, 288, 700, 520, steps=10)  # enlarge P: 300..700 x 150..520
    ui.palette_drop("state", 330, 220)  # C inside P
    ui.palette_drop("state", 800, 150)  # S
    ui.click(*P_POINT)
    ui.drag(720, 335, 900, 220)  # P east arrow -> S
    ui.click(*layout.CANVAS_SAFE_SPOT)


# ------------------------------------------------------------------ races between input and model changes
@scenario
def delete_during_move(ui, rng):
    ui.click(*C_POINT)
    ui.hold_drag(*C_POINT, 600, 400, lambda: ui.key("Delete"))


@scenario
def undo_during_move(ui, rng):
    ui.click(*C_POINT)
    ui.hold_drag(*C_POINT, 900, 600, lambda: [ui.key("ctrl+z") for _ in range(3)])


@scenario
def delete_parent_while_moving_child(ui, rng):
    ui.click(*C_POINT)
    ui.hold_drag(*C_POINT, 650, 450, lambda: ui.key("Escape"))
    ui.click(*P_POINT)
    ui.hold_drag(*C_POINT, 650, 450, lambda: ui.key("Delete"))


@scenario
def delete_during_connect(ui, rng):
    ui.click(*S_POINT)
    ui.hold_drag(1058, 219, 450, 260, lambda: ui.key("Delete"))


@scenario
def undo_during_connect(ui, rng):
    ui.click(*S_POINT)
    ui.hold_drag(1058, 219, 450, 260, lambda: [ui.key("ctrl+z") for _ in range(4)])


@scenario
def newtab_during_drag(ui, rng):
    ui.click(*C_POINT)
    ui.hold_drag(*C_POINT, 900, 600, lambda: ui.key("ctrl+n"))


@scenario
def palette_drop_then_undo_mid(ui, rng):
    ui.hold_drag(layout.PALETTE_X, layout.PALETTE["state"], 600, 400,
                 lambda: [ui.key(k) for k in ("ctrl+z", "Delete", "ctrl+a", "Delete")])


# ------------------------------------------------------------------ inline editing
@scenario
def inline_edit_then_undo(ui, rng):
    ui.click(*C_POINT)
    ui.key("F2")
    ui.type("Renaming")
    for _ in range(3):
        ui.key("ctrl+z")
    ui.type("zz")
    ui.key("Return")


@scenario
def inline_edit_then_delete_via_tree(ui, rng):
    """Regression: deleting a composite state from the tree while a rename is in progress crashed."""
    ui.click(*C_POINT)
    ui.key("F2")
    ui.type("Ren")
    ui.click(*layout.TREE_FIRST_ROWS[0])
    ui.key("Delete")
    ui.click(*layout.TREE_FIRST_ROWS[1])
    ui.key("Delete")
    ui.click(*layout.CANVAS_SAFE_SPOT)
    ui.key("Return")


@scenario
def inline_edit_then_tab_switch(ui, rng):
    ui.click(*C_POINT)
    ui.key("F2")
    ui.type("Ren")
    ui.click(200, layout.TAB_BAR_Y)
    ui.type("abc")
    ui.key("Return")
    ui.click(320, layout.TAB_BAR_Y)


# ------------------------------------------------------------------ hierarchy edits
@scenario
def delete_composite_on_canvas(ui, rng):
    """Regression: deleting a state that has children crashed in refreshOverlapWarnings."""
    ui.click(*P_POINT)
    ui.key("Delete")
    ui.key("ctrl+z")
    ui.key("ctrl+shift+z")


@scenario
def reparent_into_own_child(ui, rng):
    ui.click(*P_POINT)
    ui.hold_key("r", lambda: ui.hold_drag(*P_POINT, 460, 260, lambda: None))


@scenario
def move_parent_into_child_plain(ui, rng):
    """Regression: moving a state into its own descendant overflowed the stack."""
    ui.click(*P_POINT)
    ui.drag(*P_POINT, 449, 245, steps=15)


@scenario
def paste_composite_into_child(ui, rng):
    ui.click(*P_POINT)
    ui.key("ctrl+c")
    ui.click(*C_POINT)
    for _ in range(3):
        ui.key("ctrl+v")


@scenario
def cut_paste_undo_storm(ui, rng):
    for k in ("ctrl+a", "ctrl+x", "ctrl+v", "ctrl+v"):
        ui.key(k)
    for _ in range(12):
        ui.key("ctrl+z")
    for _ in range(12):
        ui.key("ctrl+shift+z")
    for k in ("ctrl+a", "ctrl+d", "ctrl+d", "Delete", "ctrl+z"):
        ui.key(k)


@scenario
def delete_transition_endpoints_chain(ui, rng):
    ui.click(*S_POINT)
    ui.key("Delete")
    ui.key("ctrl+z")
    ui.click(*P_POINT)
    ui.key("Delete")
    ui.key("ctrl+z")
    ui.key("ctrl+z")
    for _ in range(3):
        ui.key("ctrl+shift+z")


@scenario
def history_into_history(ui, rng):
    ui.palette_drop("history", 340, 300)
    ui.palette_drop("history", 350, 310)
    ui.palette_drop("initial", 345, 305)
    ui.palette_drop("final", 345, 305)
    ui.palette_drop("entry", 345, 305)


@scenario
def transition_to_pseudostates(ui, rng):
    ui.palette_drop("initial", 800, 500)
    ui.palette_drop("final", 950, 500)
    ui.palette_drop("history", 900, 650)
    ui.click(819, 519)
    ui.drag(819, 557, 969, 519)  # initial south -> final
    ui.click(969, 519)
    ui.drag(1007, 519, 819, 519)  # final east -> initial
    ui.click(919, 669)
    ui.drag(957, 669, 919, 168)  # history -> S


# ------------------------------------------------------------------ view, zoom, geometry
@scenario
def extreme_zoom(ui, rng):
    for _ in range(80):
        ui.key("ctrl+equal")
    ui.palette_drop("state", 600, 400)
    for _ in range(160):
        ui.key("ctrl+minus")
    ui.palette_drop("state", 600, 400)
    ui.key("ctrl+shift+0")
    ui.key("ctrl+0")


@scenario
def wheel_zoom_extreme(ui, rng):
    ui.wheel(600, 400, up=True, n=120, mods="ctrl")
    ui.wheel(600, 400, up=False, n=240, mods="ctrl")
    ui.key("ctrl+0")


@scenario
def shrink_state_negative(ui, rng):
    ui.click(*S_POINT)
    ui.drag(1038, 288, 700, 100, steps=12)
    ui.drag(800, 150, 1100, 700, steps=12)
    ui.key("ctrl+z")


@scenario
def select_all_move_out_of_scene(ui, rng):
    ui.key("ctrl+a")
    ui.drag(*P_POINT, 165, 92, steps=6)
    ui.key("ctrl+a")
    ui.drag(300, 170, 1110, 855, steps=6)


@scenario
def find_and_type(ui, rng):
    ui.key("ctrl+f")
    ui.type("State")
    for k in ("Return", "Down", "Return", "Delete", "Escape", "ctrl+f", "ctrl+f"):
        ui.key(k)


# ------------------------------------------------------------------ side panels
@scenario
def debug_panel_clicks(ui, rng):
    ui.click(layout.SIDEBAR_X, layout.SIDEBAR_DEBUG_Y)
    time.sleep(0.5)
    for x, y in [(80, 90), (80, 130), (80, 200), (80, 300), (600, 100), (600, 400), (1250, 100), (1250, 500)]:
        ui.click(x, y)
        ui.click(x, y, count=2)
        ui.key("Escape")
    ui.click(layout.SIDEBAR_X, layout.SIDEBAR_DESIGN_Y)


@scenario
def workspace_panel_clicks(ui, rng):
    """Clicks in the workspace file tree. Never double-clicks (that would open a file)."""
    ui.click(layout.SIDEBAR_X, layout.SIDEBAR_WORKSPACE_Y)
    time.sleep(0.5)
    for x, y in [(80, 90), (80, 130), (80, 200), (80, 300)]:
        ui.click(x, y)
        ui.click(x, y, button=3)
        ui.key("Escape")
    ui.click(layout.SIDEBAR_X, layout.SIDEBAR_DESIGN_Y)


# ------------------------------------------------------------------ property panel
@scenario
def property_edit_after_undo(ui, rng):
    ui.click(*S_POINT)
    for _ in range(3):
        ui.key("ctrl+z")
    ui.click(*layout.PROPERTY_NAME_CELL, count=2)
    ui.key("ctrl+a")
    ui.type("ghost")
    ui.key("Return")
    ui.click(layout.PROPERTY_ADD_X, layout.PROPERTY_ADD_Y[0])
    time.sleep(0.3)
    ui.key("Escape")
    ui.key("ctrl+shift+z")
    ui.key("ctrl+shift+z")


@scenario
def property_edit_after_tab_switch(ui, rng):
    ui.click(*S_POINT)
    ui.key("ctrl+n")
    time.sleep(0.3)
    ui.click(*layout.PROPERTY_NAME_CELL, count=2)
    ui.key("ctrl+a")
    ui.type("ghost2")
    ui.key("Return")
    ui.click(layout.PROPERTY_ADD_X, layout.PROPERTY_ADD_Y[0])
    ui.key("Escape")


@scenario
def property_edit_then_delete_element(ui, rng):
    ui.click(*S_POINT)
    ui.click(*layout.PROPERTY_NAME_CELL, count=2)
    ui.type("abc")
    ui.click(*S_POINT)
    ui.key("Delete")
    ui.click(*layout.PROPERTY_NAME_CELL)
    ui.key("Return")


# ------------------------------------------------------------------ multi-layer machines
@scenario(fixture=False)
def multilayer_delete_every_level(ui, rng):
    """Deep nesting: delete containers from the outside in, then undo everything."""
    m = build_machine(ui, rng, depth=4, max_children=2)

    for node in m.containers():
        ui.click(*node.header_point())
        ui.key("Delete")

    for _ in range(len(m.nodes()) + 5):
        ui.key("ctrl+z")


@scenario(fixture=False)
def multilayer_delete_every_level_inside_out(ui, rng):
    m = build_machine(ui, rng, depth=4, max_children=2)

    for node in reversed(m.nodes()):
        ui.click(*node.header_point())
        ui.key("Delete")


@scenario(fixture=False)
def multilayer_move_root_into_deepest_leaf(ui, rng):
    """Moving the outermost state into its deepest descendant must be rejected, not recurse."""
    m = build_machine(ui, rng, depth=4, max_children=2, transitions=False)
    deepest = max(((n, d) for n, d in m.root.walk()), key=lambda t: t[1])[0]
    ui.click(*m.root.header_point())
    ui.hold_key("r", lambda: ui.drag(*m.root.header_point(), *deepest.header_point(), steps=15))
    ui.drag(*m.root.header_point(), *deepest.header_point(), steps=15)


@scenario(fixture=False)
def multilayer_copy_paste_into_descendants(ui, rng):
    m = build_machine(ui, rng, depth=3, max_children=2)
    ui.click(*m.root.header_point())
    ui.key("ctrl+c")

    for node in m.nodes()[1:]:
        ui.click(*node.header_point())
        ui.key("ctrl+v")

    ui.key("ctrl+a")
    ui.key("ctrl+d")


@scenario(fixture=False)
def multilayer_cut_paste_between_levels(ui, rng):
    m = build_machine(ui, rng, depth=3, max_children=2)
    nodes = m.nodes()

    for _ in range(6):
        src, dst = rng.sample(nodes, 2)
        ui.click(*src.header_point())
        ui.key("ctrl+x")
        ui.click(*dst.header_point())
        ui.key("ctrl+v")

    for _ in range(10):
        ui.key("ctrl+z")


@scenario(fixture=False)
def multilayer_resize_and_move_containers(ui, rng):
    m = build_machine(ui, rng, depth=3, max_children=2)

    for node in m.containers():
        ui.click(*node.header_point())
        ui.drag(node.right, node.bottom, node.right - rng.randint(0, 150), node.bottom - rng.randint(0, 150))
        ui.drag(*node.header_point(), node.x + rng.randint(-60, 60), node.y + rng.randint(-40, 40))


@scenario(fixture=False)
def multilayer_undo_redo_storm(ui, rng):
    build_machine(ui, rng, depth=3, max_children=3)

    for _ in range(40):
        ui.key(rng.choice(["ctrl+z", "ctrl+shift+z"]))


@scenario(fixture=False)
def multilayer_select_all_delete_undo(ui, rng):
    build_machine(ui, rng, depth=3, max_children=3)
    ui.key("ctrl+a")
    ui.key("Delete")
    ui.key("ctrl+z")
    ui.key("ctrl+a")
    ui.key("ctrl+x")
    ui.key("ctrl+v")
