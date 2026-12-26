"""Every screen coordinate used by the GUI tests lives here.

All coordinates are WINDOW-relative for the main window maximized to WINDOW size at (0, 0).
When the UI layout changes, this is the only file that should need editing.
"""

WINDOW = (1400, 900)

# Palette (HSM elements side panel): drag from PALETTE_X, PALETTE[kind] onto the canvas.
PALETTE_X = 99
PALETTE = {"initial": 100, "final": 181, "state": 262, "include": 343, "entry": 424, "exit": 505, "history": 586}
PALETTE_Y = list(PALETTE.values())

# Drawing canvas (x1, y1, x2, y2). Drag targets stay inside this rectangle.
CANVAS = (165, 90, 1110, 855)
CANVAS_SAFE_SPOT = (1000, 800)  # empty canvas point used to deselect

# Elements dropped on the canvas get this default size, with (x, y) being the top-left corner.
DEFAULT_STATE_SIZE = (238, 138)
# Drop offset that lands inside a container's body (below its header)
BODY_INSET = (30, 70)
CONTAINER_PAD = 20
# Connection arrows appear this far outside the element edge, centered on the edge
ARROW_OFFSET = 20
HEADER_CLICK = (80, 18)  # offset from an element's top-left that hits its header

TREE_AREA = (1150, 100, 1390, 460)
TREE_FIRST_ROWS = [(1210, 124), (1240, 142)]
PROPERTY_AREA = (1285, 528, 1370, 650)
PROPERTY_ROWS_RECT = (1141, 520, 1397, 700)  # rows below the Property/Value header
PROPERTY_NAME_CELL = (1320, 534)
PROPERTY_ADD_X = 1385
PROPERTY_ADD_Y = [566, 582, 598, 614]
FILTER_X = 1268
FILTER_Y = [80, 487]

TOOLBAR_Y = 36
TOOLBAR_X = [43, 115, 192, 270, 360]  # search, zoom out, zoom in, fit, reset zoom (no file actions)
SIDEBAR_X = 19
SIDEBAR_WORKSPACE_Y = 71
SIDEBAR_DESIGN_Y = 103
SIDEBAR_DEBUG_Y = 135
TAB_BAR_Y = 68
TAB_X_RANGE = (165, 900)
# Menu bar titles that are safe to open: Edit and View (never File or Help)
MENU_Y = 9
MENU_X = [58, 100]
