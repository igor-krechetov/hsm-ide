# GUI tests

Drive the real `hsm-ide` window on a virtual display (Xvfb + openbox) with `xdotool`.
They find crashes, unexpected warnings in the application log, and broken undo/redo/clipboard/zoom
round-trips. File operations (open, save, close) are never exercised.

```
just gui_test list                               # scenarios, properties, fuzz modes
just gui_test scenarios [name ...]               # predefined scenarios
just gui_test props [name ...] --seeds 5         # property tests on random multi-layer machines
just gui_test fuzz --seed 1 --seeds 3 --actions 500 --mode layers
just gui_test all
```

`just gui_test` builds first. To run without building: `python3 tests/gui/hsm_gui_test.py <command> ...`.
Options: `--display`, `--binary`, `--out`, `--no-gdb`, `--no-xserver` (see `--help`).

## Requirements

`Xvfb`, `openbox`, `xdotool`, `xwininfo` (x11-utils), ImageMagick (`import`, `convert`, `compare`) and
optionally `gdb`. On Debian/Ubuntu: `apt install xvfb openbox xdotool x11-utils imagemagick gdb`.
The application is run under gdb in batch mode when gdb is available, so a crash leaves a backtrace.

## What is checked

A test fails when the application crashes, or writes a log line that looks like a problem
(`[WARNING]`, `[CRITICAL]`, `[FATAL]`, raw `Qt...::` warnings, asserts). Lines matching a pattern in
`known_noise.txt` are ignored; add one only for a known, reported problem.

* **scenarios** (`hsmgui/scenarios.py`): hand-written sequences, each in a fresh application process on a fresh
  tab. Includes a regression for the composite-delete crash, input races (delete or undo while dragging),
  zoom extremes, panels, and multi-layer machines.
* **props** (`hsmgui/props.py`): a seeded random nested machine is built, an operation is applied, and the canvas
  must look the same again: undo of everything leaves nothing drawn, undo + redo, delete + undo,
  copy/paste + undo, duplicate + undo, cut + undo, zoom reset; plus the property panel must be empty when
  nothing is selected or the shown element was deleted. The background grid is masked out because it
  shifts with the scene rectangle.
* **fuzz** (`hsmgui/fuzz.py`): seeded random actions. Modes: `mixed`, `build`, `edit`, `nest`, and `layers`
  (starts from a random multi-layer machine).

Multi-layer machines come from `hsmgui/builder.py`: it lays out a random tree of nested states, drops each
state from the palette, enlarges containers with their resize grip, and adds transitions between siblings.

## Reproducing a failure

Every run writes to `build/gui-test/` (`--out` to change):

* `actions.log`: every input action, in order
* `app_<tag>.log`: application output and gdb backtrace
* `crashes/`: last actions and application log of each crash
* `shots/`: screenshots (one per scenario, every 50 fuzz actions, canvas images of properties)

Re-run with the same seed or scenario name, for example `just gui_test fuzz --seed 7 --mode nest`.
Input timing matters for races, so a fuzz crash does not always replay.

## When the UI layout changes

All screen coordinates are in `hsmgui/layout.py` (palette, canvas, panels, element geometry such as the
default state size). The standard scenario fixture is in `scenarios.py` (`build_fixture`, `P_POINT`, ...).
Tests assume the main window at 1400x900 and 100% zoom.

## Limits

* Coordinates are pixel based, so a theme or layout change needs `layout.py` updated.
* The move-into-own-descendant crash is only reproduced by the model unit test
  (`StateMachineModelTest`). No GUI sequence has triggered it so far.
* Property checks compare element pixels, not model contents.
