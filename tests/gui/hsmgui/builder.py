"""Builds multi-layer (nested) state machines through the GUI.

The layout is computed up front (so every element's rectangle is known), then executed top-down:
a state is dropped from the palette at its top-left corner, enlarged with its bottom-right grip when it
has children, and the children are dropped inside its body. All sizes assume 100% zoom (Ctrl+0).
"""
from . import layout

W0, H0 = layout.DEFAULT_STATE_SIZE
IX, IY = layout.BODY_INSET
PAD = layout.CONTAINER_PAD
ROOT_ORIGIN = (layout.CANVAS[0] + 40, layout.CANVAS[1] + 40)
MAX_W = layout.CANVAS[2] - ROOT_ORIGIN[0] - 20
MAX_H = layout.CANVAS[3] - ROOT_ORIGIN[1] - 20


class Node:
    def __init__(self, children=None):
        self.children = children or []
        self.x = self.y = 0
        self.w, self.h = W0, H0
        self.vertical = False  # children stacked in a column instead of a row

    # geometry helpers (valid after Node.place)
    @property
    def right(self):
        return self.x + self.w

    @property
    def bottom(self):
        return self.y + self.h

    def header_point(self):
        return self.x + layout.HEADER_CLICK[0], self.y + layout.HEADER_CLICK[1]

    def east_arrow_point(self):
        return self.right + layout.ARROW_OFFSET, self.y + self.h // 2

    def walk(self, depth=0):
        yield self, depth
        for c in self.children:
            yield from c.walk(depth + 1)

    def depth(self):
        return 1 + max((c.depth() for c in self.children), default=0)

    # layout
    def measure(self):
        for c in self.children:
            c.measure()

        if not self.children:
            self.w, self.h = W0, H0
            return

        cw = [c.w for c in self.children]
        ch = [c.h for c in self.children]
        gaps = PAD * (len(self.children) - 1)

        if self.vertical:
            self.w = IX + max(cw) + PAD
            self.h = IY + sum(ch) + gaps + PAD
        else:
            self.w = IX + sum(cw) + gaps + PAD
            self.h = IY + max(ch) + PAD

    def place(self, x, y):
        self.x, self.y = x, y
        cx, cy = x + IX, y + IY

        for c in self.children:
            c.place(cx, cy)

            if self.vertical:
                cy += c.h + PAD
            else:
                cx += c.w + PAD


class Machine:
    """A built state machine: the root node (top-level container) plus the extra top-level elements."""

    def __init__(self, root):
        self.root = root
        self.transitions = []  # (source Node, target Node)

    def nodes(self):
        return [n for n, _ in self.root.walk()]

    def containers(self):
        return [n for n in self.nodes() if n.children]

    def leaves(self):
        return [n for n in self.nodes() if not n.children]

    def depth(self):
        return self.root.depth()


def random_tree(rng, depth, max_children=3):
    """Random nesting tree. The first `depth` levels always have at least one child (multi-layer guarantee)."""
    if depth <= 0:
        return Node()

    n = rng.randint(1, max_children)
    return Node([random_tree(rng, depth - 1, max_children) for _ in range(n)])


def _fit(root, rng):
    """Choose child directions randomly, then prune until the whole tree fits the canvas."""
    for n, _ in root.walk():
        n.vertical = rng.random() < 0.5

    while True:
        root.measure()

        if root.w <= MAX_W and root.h <= MAX_H:
            return

        # try flipping directions of containers first, then drop a child of the largest container
        containers = [n for n, _ in root.walk() if n.children]
        if rng.random() < 0.5:
            rng.choice(containers).vertical ^= True
            root.measure()

            if root.w <= MAX_W and root.h <= MAX_H:
                return

        victim = max(containers, key=lambda n: n.w * n.h if len(n.children) > 1 else 0)

        if len(victim.children) > 1:
            victim.children.pop()
        else:
            # every container has one child: collapse the deepest chain end
            deepest = max(((n, d) for n, d in root.walk() if n.children), key=lambda t: t[1])[0]
            deepest.children = []


def build_machine(ui, rng, depth=3, max_children=3, transitions=True):
    """Creates a nested state machine on the current (empty, 100% zoom) tab. Returns the Machine."""
    root = random_tree(rng, depth, max_children)
    _fit(root, rng)
    root.place(*ROOT_ORIGIN)
    machine = Machine(root)

    ui.log(f"BUILD machine depth={root.depth()} nodes={len(machine.nodes())}")

    for node, _ in root.walk():
        ui.palette_drop("state", node.x, node.y)

        if node.children:
            ui.click(*node.header_point())  # select, so the resize grips exist
            ui.drag(node.x + W0, node.y + H0, node.right, node.bottom, steps=10)

    ui.deselect()

    if transitions:
        for parent in machine.containers():
            sibs = parent.children

            for _ in range(rng.randint(0, 2)):
                if len(sibs) >= 2:
                    a, b = rng.sample(sibs, 2)
                    connect(ui, a, b)
                    machine.transitions.append((a, b))

    return machine


def connect(ui, a, b):
    """Draws a transition from node a to node b using a's east connection arrow."""
    ui.click(*a.header_point())
    ui.drag(*a.east_arrow_point(), *b.header_point(), steps=12)
    ui.deselect()
