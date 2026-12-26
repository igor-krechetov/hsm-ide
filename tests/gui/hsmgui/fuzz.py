"""Seeded random UI fuzzer.

Modes: mixed | build (palette and transition heavy) | edit (keys, undo, clipboard heavy)
       nest (drops land inside each other) | layers (starts from a random multi-layer machine, then mixed)
Never uses the File menu, Ctrl+O / Ctrl+S / Ctrl+W / Ctrl+G, or double-clicks in the workspace panel.
"""
import random
import shutil
import time

from . import layout
from .builder import build_machine

MODES = ("mixed", "build", "edit", "nest", "layers")
WEIGHTS = {"build": (0.35, 0.25), "edit": (0.12, 0.08), "mixed": (0.2, 0.15), "nest": (0.3, 0.1), "layers": (0.1, 0.2)}
TEXTS = ["", "a", "State", "Ünïcødé_ß", "with space", "x" * 300, "<tag>&amp;", "\"q'", "123", "NEW_EVENT", "a.b-c", "/",
         "%s%n", "\\", "e" * 40]
KEYS = ["Delete", "ctrl+z", "ctrl+z", "ctrl+shift+z", "ctrl+x", "ctrl+c", "ctrl+v", "ctrl+v", "ctrl+d", "ctrl+a", "F2",
        "Escape", "Return", "Tab", "ctrl+f", "ctrl+equal", "ctrl+minus", "ctrl+0", "ctrl+shift+0", "ctrl+n", "Up",
        "Down", "Left", "Right", "BackSpace", "space", "r"]


class Fuzzer:
    def __init__(self, cfg, app, ui, seed, mode="mixed"):
        self.cfg, self.app, self.ui = cfg, app, ui
        self.seed, self.mode = seed, mode
        self.rng = random.Random(seed)
        self.last_drop = (300, 150)

    def point(self):
        x1, y1, x2, y2 = layout.CANVAS
        return self.rng.randint(x1, x2), self.rng.randint(y1, y2)

    def clamp(self, x, y):
        x1, y1, x2, y2 = layout.CANVAS
        return max(x1 - 3, min(x2 + 2, x)), max(y1 - 2, min(y2 + 1, y))

    def act(self):
        u, R = self.ui, self.rng
        w = WEIGHTS[self.mode]

        if self.mode == "nest" and R.random() < 0.35:
            # drop near the last drop point so items land inside each other, then maybe remove a parent
            x, y = self.last_drop
            x2, y2 = self.clamp(x + R.randint(-30, 60), y + R.randint(-10, 60))
            u.drag(layout.PALETTE_X, R.choice(layout.PALETTE_Y), x2, y2)
            self.last_drop = (x2, y2)

            if R.random() < 0.3:
                u.deselect()
                u.click(x + 60, y + 100)
                u.key(R.choice(["Delete", "ctrl+x", "ctrl+d", "ctrl+c"]))

            if R.random() < 0.15:
                self.last_drop = self.point()
            return

        k = R.random()

        if k < w[0]:
            x, y = self.point()
            u.drag(layout.PALETTE_X, R.choice(layout.PALETTE_Y), x, y, steps=R.randint(3, 12))
            return

        k -= w[0]

        if k < w[1]:  # canvas drag: move / resize / connect via arrows
            x, y = self.point()
            x2, y2 = self.point()

            if R.random() < 0.5:
                x2, y2 = x + R.randint(-120, 120), y + R.randint(-120, 120)

            u.drag(x, y, *self.clamp(x2, y2), steps=R.randint(2, 15))
            return

        r = R.random()
        t = layout

        if r < 0.18:
            u.click(*self.point())
        elif r < 0.24:
            u.click(*self.point(), count=2)
        elif r < 0.29:
            u.click(*self.point(), button=3)
            time.sleep(0.15)
            u.key("Escape")
        elif r < 0.50:
            u.key(R.choice(KEYS))
        elif r < 0.56:
            u.type(R.choice(TEXTS))
        elif r < 0.61:  # model tree
            x1, y1, x2, y2 = t.TREE_AREA
            u.click(R.randint(x1, x2), R.randint(y1, y2), count=R.choice([1, 1, 2]))
        elif r < 0.68:  # property panel edit
            x1, y1, x2, y2 = t.PROPERTY_AREA
            u.click(R.randint(x1, x2), R.randint(y1, y2), count=2)
            u.key("ctrl+a")
            u.type(R.choice(TEXTS))
            u.key(R.choice(["Return", "Return", "Escape", "Tab"]))
        elif r < 0.71:  # "+" buttons in the property panel
            u.click(t.PROPERTY_ADD_X, R.choice(t.PROPERTY_ADD_Y))
            time.sleep(0.2)
        elif r < 0.74:  # filters
            u.click(t.FILTER_X, R.choice(t.FILTER_Y))
            u.key("ctrl+a")
            u.type(R.choice(TEXTS[:6]))
        elif r < 0.78:  # toolbar (search and zoom only)
            u.click(R.choice(t.TOOLBAR_X), t.TOOLBAR_Y)
        elif r < 0.81:  # side panels, but never into the workspace tree (double click there opens files)
            u.click(t.SIDEBAR_X, R.choice([t.SIDEBAR_DESIGN_Y, t.SIDEBAR_DEBUG_Y]))
        elif r < 0.84:  # tabs
            u.click(R.randint(*t.TAB_X_RANGE), t.TAB_BAR_Y)
        elif r < 0.88:  # Edit / View menu item, then escape
            mx = R.choice(t.MENU_X)
            u.click(mx, t.MENU_Y)
            time.sleep(0.15)
            u.click(mx + 30, R.randint(30, 300))
            time.sleep(0.15)
            u.key("Escape")
        elif r < 0.92:
            u.wheel(*self.point(), up=R.random() < 0.5, n=R.randint(1, 6), mods=R.choice([None, "ctrl", "shift"]))
        elif r < 0.96:  # modifier drags: R reparent, space pan, ctrl/shift multi-select
            mod = R.choice(["r", "space", "ctrl", "shift"])
            x, y = self.point()
            x2, y2 = self.point()
            u.hold_key(mod, lambda: u.drag(x, y, x2, y2, steps=8))
        else:  # rapid undo/redo
            for _ in range(R.randint(3, 15)):
                u.key(R.choice(["ctrl+z", "ctrl+shift+z"]))

    # ----------------------------------------------------------------------------------------------
    def run(self, count):
        """Runs `count` actions. Returns a list of failure descriptions (crashes and unexpected log lines)."""
        cfg, app, u = self.cfg, self.app, self.ui
        failures = []
        u.log(f"######## fuzz seed={self.seed} actions={count} mode={self.mode}")

        if self.mode == "layers":
            u.new_tab()
            build_machine(u, self.rng, depth=self.rng.randint(2, 4), max_children=3)

        for i in range(count):
            if not u.w:
                u.refresh()

            try:
                self.act()
            except Exception as e:  # input driver hiccup; the crash check below decides pass/fail
                u.log(f"harness exception {e!r}")

            if i % 7 == 0:
                u.key("Escape")

            if i % 25 == 0:
                u.dismiss_stray_windows()

            bad = app.unexpected_log_lines()

            if bad:
                failures.append(f"seed {self.seed} action {i}: unexpected log output: {bad[0]}")

            if not app.alive():
                tag = self.save_crash(i)
                failures.append(f"seed {self.seed} action {i}: application crashed, see {tag}")
                app.start(f"after_{tag}")
                u.refresh()

            if i % 50 == 0:
                u.shot(f"fuzz_s{self.seed}_{i:05d}")

        return failures

    def save_crash(self, n):
        tag = f"s{self.seed}_a{n}_{int(time.time())}"
        lines = self.cfg.action_log.read_text().splitlines()[-60:]
        (self.cfg.out / "crashes" / f"{tag}.actions").write_text("\n".join(lines) + "\n")

        if self.app.log_path and self.app.log_path.exists():
            time.sleep(2)  # let gdb finish printing the backtrace
            shutil.copy(self.app.log_path, self.cfg.out / "crashes" / f"{tag}.applog")

        return tag
