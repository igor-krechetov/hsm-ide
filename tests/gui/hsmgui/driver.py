"""Process and input driver: Xvfb + openbox + hsm-ide (optionally under gdb) + xdotool input."""
import atexit
import hashlib
import os
import re
import shutil
import signal
import subprocess
import time
from pathlib import Path

from . import layout

GUI_DIR = Path(__file__).resolve().parent.parent
REPO = GUI_DIR.parent.parent

# Log lines that indicate a problem in the application
BAD_LOG = [
    re.compile(r"^\[(WARNING|CRITICAL|FATAL)\]"),
    re.compile(r"^Q[A-Za-z]+::"),  # raw Qt warnings: "QGraphicsScene::removeItem: ..."
    re.compile(r"ASSERT"),
    re.compile(r"Segmentation fault|SIGSEGV|SIGABRT"),
]


class Config:
    def __init__(self, display=None, binary=None, out=None, use_gdb=True):
        self.display = display or os.environ.get("HSM_GUI_DISPLAY", ":77")
        self.binary = str(binary or os.environ.get("HSM_IDE_BIN", REPO / "build/src/hsm_ide"))
        self.out = Path(out or os.environ.get("HSM_GUI_OUT", REPO / "build/gui-test"))
        self.use_gdb = use_gdb and shutil.which("gdb") is not None
        self.out.mkdir(parents=True, exist_ok=True)
        (self.out / "shots").mkdir(exist_ok=True)
        (self.out / "crashes").mkdir(exist_ok=True)
        self.env = dict(
            os.environ,
            DISPLAY=self.display,
            QT_QPA_PLATFORM="xcb",
            XDG_CONFIG_HOME=str(self.out / "xdg-config"),  # keep the user's real settings untouched
            XDG_DATA_HOME=str(self.out / "xdg-data"),
        )
        self.env.pop("WAYLAND_DISPLAY", None)

    @property
    def action_log(self):
        return self.out / "actions.log"


class ToolError(RuntimeError):
    pass


def require_tools(use_gdb=True):
    missing = [t for t in ("Xvfb", "openbox", "xdotool", "xwininfo", "import", "compare") if not shutil.which(t)]
    if missing:
        raise ToolError("missing tools: " + ", ".join(missing) +
                        "  (apt install xvfb openbox xdotool x11-utils imagemagick" + (" gdb" if use_gdb else "") + ")")


def sh(cfg, *cmd, check=False):
    return subprocess.run([str(c) for c in cmd], capture_output=True, text=True, env=cfg.env, check=check)


class XServer:
    """Starts Xvfb and openbox on cfg.display unless a server is already running there."""

    def __init__(self, cfg):
        self.cfg = cfg
        self.procs = []

    def start(self):
        sock = Path("/tmp/.X11-unix") / ("X" + self.cfg.display.lstrip(":"))
        if not sock.exists():
            self.procs.append(subprocess.Popen(["Xvfb", self.cfg.display, "-screen", "0", "1600x1000x24", "-nolisten", "tcp"],
                                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True))
            for _ in range(50):
                if sock.exists():
                    break
                time.sleep(0.1)
            else:
                raise ToolError(f"Xvfb did not start on {self.cfg.display}")
            self.procs.append(subprocess.Popen(["openbox"], env=self.cfg.env, stdout=subprocess.DEVNULL,
                                               stderr=subprocess.DEVNULL, start_new_session=True))
            time.sleep(0.5)
        atexit.register(self.stop)

    def stop(self):
        for p in reversed(self.procs):
            if p.poll() is None:
                p.terminate()
        self.procs = []


class App:
    """The application under test. Runs under gdb (batch) so crashes leave a backtrace in the log."""

    def __init__(self, cfg):
        self.cfg = cfg
        self.proc = None
        self.log_path = None
        self._scan_pos = 0
        self.noise = self._load_noise()

    @staticmethod
    def _load_noise():
        path = GUI_DIR / "known_noise.txt"
        pats = []
        if path.exists():
            for line in path.read_text().splitlines():
                line = line.strip()
                if line and not line.startswith("#"):
                    pats.append(re.compile(line))
        return pats

    def start(self, tag, args=()):
        self.stop()
        self.log_path = self.cfg.out / f"app_{tag}.log"
        logf = open(self.log_path, "w")
        if self.cfg.use_gdb:
            cmd = ["gdb", "-q", "-batch", "-ex", "set pagination off", "-ex", "run", "-ex", "bt 40", "-ex", "bt -45",
                   "-ex", "info threads", "--args", self.cfg.binary, *args]
        else:
            cmd = [self.cfg.binary, *args]
        self.proc = subprocess.Popen(cmd, cwd=REPO, env=self.cfg.env, stdout=logf, stderr=subprocess.STDOUT,
                                     start_new_session=True)
        self._scan_pos = 0
        log(self.cfg, f"### started app ({tag}) pid={self.proc.pid}")
        for _ in range(120):
            time.sleep(0.25)
            if not self.alive():
                raise ToolError(f"application exited during start-up, see {self.log_path}")
            w = self.main_window()
            if w:
                sh(self.cfg, "xdotool", "windowsize", w, *layout.WINDOW)
                sh(self.cfg, "xdotool", "windowmove", w, 0, 0)
                time.sleep(0.5)
                return w
        raise ToolError(f"main window did not appear, see {self.log_path}")

    def alive(self):
        return self.proc is not None and self.proc.poll() is None

    def stop(self):
        if self.proc is not None and self.proc.poll() is None:
            try:
                os.killpg(self.proc.pid, signal.SIGTERM)
                self.proc.wait(timeout=5)
            except (ProcessLookupError, subprocess.TimeoutExpired):
                try:
                    os.killpg(self.proc.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
        self.proc = None

    def main_window(self):
        # the display only hosts our own instance, so no pid filtering (gdb pid != app pid)
        for w in sh(self.cfg, "xdotool", "search", "--name", "HSM IDE").stdout.split():
            info = sh(self.cfg, "xwininfo", "-id", w).stdout
            if "IsViewable" in info and "Width: 10\n" not in info:
                return w
        return None

    def new_log_lines(self):
        """Lines the application wrote since the previous call."""
        if not self.log_path or not self.log_path.exists():
            return []
        with open(self.log_path, errors="replace") as f:
            f.seek(self._scan_pos)
            data = f.read()
            self._scan_pos = f.tell()
        return data.splitlines()

    def unexpected_log_lines(self):
        """New log lines that look like problems and are not listed in known_noise.txt."""
        res = []
        for line in self.new_log_lines():
            if any(p.search(line) for p in BAD_LOG) and not any(p.search(line) for p in self.noise):
                res.append(line)
        return res


def log(cfg, msg):
    with open(cfg.action_log, "a") as f:
        f.write(f"{time.strftime('%H:%M:%S')} {msg}\n")


class UI:
    """Mouse and keyboard input relative to the main window."""

    def __init__(self, cfg, app):
        self.cfg = cfg
        self.app = app
        self.w = None
        self.ox = self.oy = 0
        self.refresh()

    # ---- window handling
    def refresh(self):
        self.w = self.app.main_window()
        if self.w:
            geo = {}
            for line in sh(self.cfg, "xwininfo", "-id", self.w).stdout.splitlines():
                key, _, val = line.strip().partition(":")
                if key in ("Absolute upper-left X", "Absolute upper-left Y"):
                    geo[key] = int(val)
            self.ox, self.oy = geo["Absolute upper-left X"], geo["Absolute upper-left Y"]

    def _xd(self, *a):
        return sh(self.cfg, "xdotool", *a)

    def _pt(self, x, y):
        return int(self.ox + x), int(self.oy + y)

    def log(self, msg):
        log(self.cfg, msg)

    # ---- input
    def move(self, x, y):
        self._xd("mousemove", *self._pt(x, y))

    def click(self, x, y, button=1, count=1):
        self.log(f"click b{button} x{count} @({x},{y})")
        self._xd("mousemove", *self._pt(x, y))
        time.sleep(0.03)
        self._xd("click", "--repeat", count, "--delay", 60, button)
        time.sleep(0.08)

    def drag(self, x1, y1, x2, y2, steps=10, button=1):
        self.log(f"drag b{button} ({x1},{y1})->({x2},{y2})")
        a, b = self._pt(x1, y1)
        c, d = self._pt(x2, y2)
        self._xd("mousemove", a, b)
        time.sleep(0.05)
        self._xd("mousedown", button)
        time.sleep(0.08)
        for i in range(1, steps + 1):
            self._xd("mousemove", int(a + (c - a) * i / steps), int(b + (d - b) * i / steps))
            time.sleep(0.02)
        time.sleep(0.08)
        self._xd("mouseup", button)
        time.sleep(0.12)

    def hold_drag(self, x1, y1, x2, y2, during, steps=8):
        """Drag, performing `during()` while the mouse button is held halfway through."""
        self.log(f"hold_drag ({x1},{y1})->({x2},{y2})")
        a, b = self._pt(x1, y1)
        c, d = self._pt(x2, y2)
        self._xd("mousemove", a, b)
        self._xd("mousedown", 1)
        time.sleep(0.1)
        for i in range(1, steps // 2):
            self._xd("mousemove", int(a + (c - a) * i / steps), int(b + (d - b) * i / steps))
            time.sleep(0.03)
        during()
        for i in range(steps // 2, steps + 1):
            self._xd("mousemove", int(a + (c - a) * i / steps), int(b + (d - b) * i / steps))
            time.sleep(0.03)
        self._xd("mouseup", 1)
        time.sleep(0.2)

    def key(self, *keys):
        self.log("key " + " ".join(keys))
        self._xd("key", "--delay", 30, *keys)
        time.sleep(0.08)

    def hold_key(self, key, action):
        self.log(f"hold {key}")
        self._xd("keydown", key)
        try:
            action()
        finally:
            self._xd("keyup", key)

    def type(self, text):
        self.log(f"type {text!r}")
        self._xd("type", "--delay", 10, text)
        time.sleep(0.08)

    def wheel(self, x, y, up=True, n=1, mods=None):
        self.log(f"wheel {'up' if up else 'down'} x{n} mods={mods} @({x},{y})")
        self.move(x, y)
        if mods:
            self._xd("keydown", mods)
        self._xd("click", "--repeat", n, "--delay", 30, 4 if up else 5)
        if mods:
            self._xd("keyup", mods)
        time.sleep(0.08)

    # ---- helpers
    def palette_drop(self, kind, x, y, steps=10):
        self.drag(layout.PALETTE_X, layout.PALETTE[kind], x, y, steps=steps)

    def new_tab(self):
        self.key("Escape")
        self.key("ctrl+n")
        time.sleep(0.4)
        self.click(*layout.CANVAS_SAFE_SPOT)
        self.key("ctrl+0")

    def deselect(self):
        self.click(*layout.CANVAS_SAFE_SPOT)
        self.move(*layout.CANVAS_SAFE_SPOT)

    def dismiss_stray_windows(self):
        """Close any dialog that is not the main window (a safety net; the tests never open files)."""
        name = self._xd("getactivewindow", "getwindowname").stdout.strip()
        if name and not name.startswith("HSM IDE"):
            self.log(f"stray window {name!r}, sending Escape")
            self.key("Escape")
            return True
        return False

    def shot(self, name):
        time.sleep(0.3)
        path = self.cfg.out / "shots" / (name + ".png")
        sh(self.cfg, "import", "-window", "root", "-crop", "%dx%d+0+0" % layout.WINDOW, path)
        self.log(f"shot {path}")
        return path

    def canvas_image(self, name):
        """Screenshot of the canvas only, with the mouse parked away so no hover arrows are drawn."""
        self.deselect()
        self.move(layout.WINDOW[0] - 5, layout.WINDOW[1] - 5)
        time.sleep(0.4)
        x1, y1, x2, y2 = layout.CANVAS
        path = self.cfg.out / "shots" / (name + ".png")
        sh(self.cfg, "import", "-window", "root", "-crop", f"{x2 - x1}x{y2 - y1}+{self.ox + x1}+{self.oy + y1}", path)
        return self.element_mask(path)

    def region_pixels(self, rect, name):
        """Number of non-background pixels (text, icons, fills) in a window-relative rectangle."""
        x1, y1, x2, y2 = rect
        self.move(layout.WINDOW[0] - 5, layout.WINDOW[1] - 5)
        time.sleep(0.3)
        path = self.cfg.out / "shots" / (name + ".png")
        sh(self.cfg, "import", "-window", "root", "-crop", f"{x2 - x1}x{y2 - y1}+{self.ox + x1}+{self.oy + y1}", path)
        return self.count_pixels(self.element_mask(path))

    def element_mask(self, path):
        """Black/white image of everything that is not the background grid.

        The grid is light gray and shifts when the scene rectangle changes, so it must not take part in
        comparisons. Elements are either colored (state fills) or dark (outlines, text, arrows).
        """
        mask = path.with_name(path.stem + "_mask.png")
        sh(self.cfg, "convert", path, "-fx", "((max(max(r,g),b)-min(min(r,g),b)) > 0.04 || luminance < 0.45) ? 1 : 0", mask)
        return mask

    def count_pixels(self, mask):
        """Number of white pixels in a mask image."""
        r = sh(self.cfg, "convert", mask, "-format", "%[fx:round(mean*w*h)]", "info:")
        try:
            return int(float(r.stdout.strip()))
        except ValueError:
            return -1

    def diff_pixels(self, a, b):
        """Number of differing pixels between two images (ImageMagick compare)."""
        r = sh(self.cfg, "compare", "-metric", "AE", "-fuzz", "3%", a, b, "null:")
        m = re.match(r"\s*(\d+)", r.stderr)
        return int(m.group(1)) if m else -1


def file_hash(path):
    return hashlib.md5(Path(path).read_bytes()).hexdigest()
