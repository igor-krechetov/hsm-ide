#!/usr/bin/env python3
"""GUI fuzzing, scenario and property tests for hsm-ide.

  hsm_gui_test.py scenarios [name ...]            predefined scenarios (all when no name is given)
  hsm_gui_test.py fuzz --seed 1 --actions 500     random UI fuzzing; --seeds N runs N consecutive seeds
  hsm_gui_test.py props [name ...] --seeds 5      property (round-trip) tests on random multi-layer machines
  hsm_gui_test.py all                             scenarios, then props, then a short fuzz run
  hsm_gui_test.py list                            list scenarios, properties and fuzz modes

Starts its own Xvfb and openbox unless the display is already running. The application is started from
build/src/hsm_ide (run `just build` first). File operations (open, save, close) are never exercised.
Results, screenshots, crash backtraces and the action log go to build/gui-test/ (see --out).
"""
import argparse
import random
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from hsmgui import driver, fuzz, props, scenarios  # noqa: E402


class Runner:
    def __init__(self, args):
        self.cfg = driver.Config(display=args.display, binary=args.binary, out=args.out, use_gdb=not args.no_gdb)
        driver.require_tools(self.cfg.use_gdb)

        if not Path(self.cfg.binary).exists():
            sys.exit(f"application not found: {self.cfg.binary} (run `just build`)")

        self.results = []  # (kind, name, ok, detail)
        self.x = driver.XServer(self.cfg)

        if not args.no_xserver:
            self.x.start()

        self.app = driver.App(self.cfg)
        self.app.start("session")
        self.ui = driver.UI(self.cfg, self.app)

    def close(self):
        self.app.stop()
        self.x.stop()

    def record(self, kind, name, failures):
        ok = not failures
        self.results.append((kind, name, ok, "; ".join(failures)))
        print(f"{'PASS' if ok else 'FAIL'}  {kind}: {name}" + ("" if ok else "\n      " + "\n      ".join(failures)), flush=True)

    def health(self, context):
        """Failures visible after a test step: crash or unexpected log output. Restarts a crashed application."""
        lines = self.app.unexpected_log_lines()
        failures = [f"{context}: unexpected log output: {line}" for line in lines[:5]]

        if any("SIGSEGV" in line or "SIGABRT" in line for line in lines):
            time.sleep(3)  # gdb is still printing the backtrace

        if not self.app.alive():
            tag = f"{context}_{int(time.time())}".replace(" ", "_").replace("/", "_")
            (self.cfg.out / "crashes" / f"{tag}.actions").write_text(
                "\n".join(self.cfg.action_log.read_text().splitlines()[-60:]) + "\n")
            time.sleep(2)
            failures.append(f"{context}: application crashed (backtrace in {self.app.log_path})")
            (self.cfg.out / "crashes" / f"{tag}.applog").write_text(self.app.log_path.read_text(errors="replace"))
            self.app.start(tag)
            self.ui.refresh()

        return failures

    # ------------------------------------------------------------------------------------------
    def run_scenarios(self, names):
        for name in names or scenarios.SCENARIOS:
            fn = scenarios.SCENARIOS[name]
            self.ui.log(f"=== scenario {name}")
            self.app.start("scenario_" + name)  # fresh process: no state leaks between scenarios
            self.ui.refresh()
            self.ui.new_tab()
            self.app.new_log_lines()  # discard output of tab creation
            failures = []

            try:
                if fn.fixture:
                    scenarios.build_fixture(self.ui)

                fn(self.ui, random.Random(1))
            except Exception as e:
                failures.append(f"harness exception: {e!r}")

            time.sleep(0.5)
            self.ui.dismiss_stray_windows()
            self.ui.shot("scenario_" + name)
            self.record("scenario", name, failures + self.health(name))

    def run_props(self, names, seed, count):
        for name in names or props.PROPERTIES:
            for s in range(seed, seed + count):
                label = f"{name} seed={s}"
                self.ui.log(f"=== property {label}")
                self.ui.new_tab()
                self.app.new_log_lines()
                failures = []

                try:
                    msg = props.PROPERTIES[name](self.ui, random.Random(s), f"{name}_{s}")

                    if msg:
                        failures.append(msg)
                except Exception as e:
                    failures.append(f"harness exception: {e!r}")

                self.ui.dismiss_stray_windows()
                self.record("property", label, failures + self.health(label))

    def run_fuzz(self, seed, count, actions, mode):
        for s in range(seed, seed + count):
            self.ui.new_tab()
            self.app.new_log_lines()
            fz = fuzz.Fuzzer(self.cfg, self.app, self.ui, s, mode)
            self.record("fuzz", f"seed={s} mode={mode} actions={actions}", fz.run(actions))

    def summary(self):
        failed = [r for r in self.results if not r[2]]
        print(f"\n{len(self.results) - len(failed)} passed, {len(failed)} failed. Output: {self.cfg.out}")
        return 1 if failed else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["scenarios", "fuzz", "props", "all", "list"])
    ap.add_argument("names", nargs="*", help="scenario or property names")
    ap.add_argument("--seed", type=int, default=1, help="first seed (fuzz, props)")
    ap.add_argument("--seeds", type=int, default=None, help="number of consecutive seeds (default: 1 fuzz, 3 props)")
    ap.add_argument("--actions", type=int, default=300, help="fuzz actions per seed")
    ap.add_argument("--mode", choices=fuzz.MODES, default="mixed", help="fuzz mode")
    ap.add_argument("--display", help="X display to use (default :77 or $HSM_GUI_DISPLAY)")
    ap.add_argument("--binary", help="application binary (default build/src/hsm_ide or $HSM_IDE_BIN)")
    ap.add_argument("--out", help="output directory (default build/gui-test or $HSM_GUI_OUT)")
    ap.add_argument("--no-gdb", action="store_true", help="do not run the application under gdb")
    ap.add_argument("--no-xserver", action="store_true", help="use an X server that is already running")
    args = ap.parse_args()

    if args.command == "list":
        print("scenarios:\n  " + "\n  ".join(scenarios.SCENARIOS))
        print("properties:\n  " + "\n  ".join(props.PROPERTIES))
        print("fuzz modes:\n  " + "\n  ".join(fuzz.MODES))
        return 0

    for n in args.names:
        if n not in scenarios.SCENARIOS and n not in props.PROPERTIES:
            sys.exit(f"unknown name: {n} (see `list`)")

    r = Runner(args)

    try:
        if args.command in ("scenarios", "all"):
            r.run_scenarios([n for n in args.names if n in scenarios.SCENARIOS])

        if args.command in ("props", "all"):
            r.run_props([n for n in args.names if n in props.PROPERTIES], args.seed, args.seeds or 3)

        if args.command == "fuzz":
            r.run_fuzz(args.seed, args.seeds or 1, args.actions, args.mode)
        elif args.command == "all":
            r.run_fuzz(args.seed, 1, args.actions, args.mode)
    finally:
        r.close()

    return r.summary()


if __name__ == "__main__":
    sys.exit(main())
