# Changelog
All notable changes to project will be documented in this file.

## [0.25.5] - 2026-12-25
### Fix
- property panel kept showing (and allowing edits to) a deleted state, and the last state after the selection became empty

## [0.25.4] - 2026-12-20
### Fix
- opening an already open file through a different path spelling (symlink, relative path) created a second tab instead of switching to the existing one

## [0.25.3] - 2026-12-20
### Fix
- log noise: "parentNode is null" critical for initial/history states without transitions
- log noise: QGraphicsScene removeItem/addItem warnings caused by connection arrows

## [0.25.2] - 2026-12-20
### Fix
- crash when deleting a state that has nested states
- stack overflow when moving a state into its own descendant

## [0.25.1] - 2026-11-03
### Fix
- text overlap in About dialog
- crash on copy-pasting element from opened scxml
- copy-paste of multiple elements results in loss of geometry information
- all transtions would disaper after doing undo operation

## [0.25.0] - 2026-11-01
### New
- Add ability to start hsm-ide with a file of workspace path

## [0.24.0] - 2026-10-30
### New
- Highlight overlapping elements.

## [0.23.0] - 2026-10-28
### New
- Highlight structurally invalid transitions.

## [0.22.3] - 2026-10-28
### Fix
- A child element flush against the parent's edge no longer makes the parent impossible to resize

## [0.22.2] - 2026-10-27
### Fix
- Regression in resizing parent by moving the child element to the left (caused by 0.21.0)

## [0.22.1] - 2026-10-25
### Fix
- Correctly resolve an include element's path
- Fix layout deserialisation for xi:include elements
- Handle xi:include with invalid path
- Drop the `event` attribute from top-level final states

## [0.22.0] - 2026-10-21
### New
- Load the `<onentry>` and `<invoke>` actions declared on a top-level final state when importing an SCXML file; previously these actions were silently discarded and lost on the next save
### Fix
- Preserve a state's callback action when copying or duplicating it; a plain callback name is no longer dropped during the copy

## [0.21.1] - 2026-10-18
### Fix
- Fixed a transition's endpoints jumping away from its states when a composite state was resized by dragging an origin-moving border (any edge except the bottom-right); the connection now stays anchored to its states throughout the resize, including fast drags.
- Fixed a transition being rendered twice (a duplicate, orphaned line left on the diagram) when its graphics item was created; adding a transition now produces a single connection.

## [0.21.0] - 2026-10-13
### Fix
- Improved elements geometry to align with the grid
- Importing transitions geometry from QtCreator made files.
- Improved rendering logic for transition end points.
- Fixed diagram not being marked as modified on element position change.
- Stop emitting a spurious "unparseable child element: script" warning for transitions with a `<script>` callback

## [0.20.0] - 2026-10-15
### New
- Drag-and-drop of external files into the workspace or editor

## [0.19.0] - 2026-10-09
### New
- [REQ-301a1.3] Report SCXML parse errors to the user: a dialog lists every problem found while importing a file, with its severity, line/column location, and message. The report is shown even when the import fails fatally, and reserved-uid conflicts (uid=1 is reserved for the initial state) are reported with an explicit message

## [0.18.0] - 2026-10-09
### New
- [REQ-204d6] Warn about unsaved changes when closing the application: a prompt lists the affected projects and lets you save them, discard the changes, or cancel the close

## [0.17.1] - 2026-10-09
### Fix
- Fix the viewport "jumping" when adding the first element to a newly created (empty) document: the graphics view now installs a fixed, origin-centered scene rect so the scene-to-view mapping stays stable across the first element placement

## [0.17.0] - 2026-10-09
### New
- Add a Keyboard Shortcuts dialog, available from the Help menu, listing the application's keyboard shortcuts

## [0.16.0] - 2026-10-05
### New
- [REQ-103f7] Enforce unique state names across the whole model: generated and dropped states are auto-uniquified, and duplicate names are highlighted with a visual warning

## [0.15.1] - 2026-02-10
### Fix
- Fix copy/paste of elements carrying an `hsm:uid` attribute: the pasted SCXML wrapper now declares the `hsm` namespace, so pasting no longer aborts on an undeclared prefix; pasted elements always receive fresh, non-colliding ids
### Refactoring
- Reimplement `StateMachineModel::hasStateWithName` on top of `findChildStateByName` with an optional `excludeId` argument
- Move `reassignImportedIds` from `StateMachineModel` to `ModelUtils` as a free function

## [0.15.0] - 2026-09-06
### New
- [REQ-103f6] Restrict the model root to a single initial state; adding, dropping, or pasting a second one is rejected

## [0.14.0] - 2026-09-04
### New
- [REQ-104e] Support multiple ordered actions per state onEntry and onExit slot and per transition
### Fix
- Omit trailing separator when serializing a send-event action without arguments (`transition(EVENT)` instead of `transition(EVENT, )`)
- Preserve action type when deep-copying or deserializing action lists (bare-callback actions were previously dropped)

## [0.13.1] - 2026-09-03
### Fix
- New application icon
### Documentation
- Add MVP backlog requirements (REQ-103f6, REQ-103f7, REQ-204d6, REQ-204f, REQ-301a1.3) and implementation plan (req/plans/mvp.md)


## [0.13.0] - 2026-09-02
### New
- [REQ-301] HSM-native SCXML metadata format with UID-based element identification
- [REQ-301a] Automatic serialization format detection (HSM vs Qt Creator)
- [REQ-301] Pluggable metadata serialization strategies
### Fix
- Correct serialization/deserialization of SCXML with Qt Creator specific geometry tags
### Refactoring
- Extract EntityIdGenerator for deterministic entity ID assignment
- Reorganize model element sources under src/model/elements and serializers under src/model/private/serializer

## [0.12.0] - 2025-01-27
### New
- Change cursor to indicate when transition label can be moved
- Show transition grip nodes only when mouse cursor is over the transition

### Fix
- Dragged element rendered behind transitions and grip items due to incorrect z-order

## [0.11.4] - 2026-08-09

### New
- build configurable logs output
- added unit tests for drap operations

### Fix
- Moving elements with snap to grid is not working correctly.
- Automatic resizing of parent element incorrect with snap to grid enabled
- Moving elements with snap to grid is not working correctly.

## [0.11.3] - 2026-06-07
### Fix
- deserialisation of SCXML with Qt Creator specific tags

## [0.11.2] - 2026-05-23
### Fix
- configure app icon

## [0.11.1] - 2026-05-17
### Fix
- fix z-order for transition label

## [0.11.0] - 2026-05-17
### New
- [REQ-202a1] Show/hide grid
- [REQ-202a2] Snap to grid

### Fixed
- Use different color for selected/highlighted states
- Deleting multiple selected elements causing a crash due to grips trying to send notification to already deleted parent

## [0.10.5] - 2026-04-19
### Fixed
- Model structure view not updated when opening the project
- Extra transition created when changing transition source
- Delete linked transitions when deleting a state
- Transitions incorrectly rendered after resizing parent state with substate movement
- Self-transition label incorrectly positioned and not resized on value change
- Start changing title when user starts typing on a selected state/transition
- Start state/transition renaming on pressing F2

## [0.10.4] - 2026-04-18
### Fixed
- self-transition for a substate is added twice
- adding substates to selected states doesnt work
- connecting transitions rendered incorrectly in the zoomed out view
- connection arrows for substates are hidden too early

## [0.10.3] - 2026-04-18
### Fixed
- drop rich text formatting when pasting into HSM labels

## [0.10.2] - 2026-04-18
### Fixed
- Allow transitions without events.
- Don't add default event for transitions from initial or entry point states

## [0.10.1] - 2026-04-11
### Fix
- add new file to recently opened HSM files on save
- reset text selection from input field in HSM element or transition looses focus
- dont modify clipboard content when duplicating HSM elements
- dont scale connection arrows for HSM elements

## [0.10.0] - 2026-04-11
### New
- Added sidepanel shortcuts to View menu
- Implemented zoom, reset view, fit to view menu items

### Fix
- About dialog was not displaying correct version information

## [0.9.1] - 2026-04-05
### Fix
- About dialog was not displaying correct version information

## [0.9.0] - 2026-04-05
### New
- Duplicate state elements through menu or Ctrl+D

## [0.8.1] - 2026-04-05
### Fixed
- Sceene was loosing selection when interacting with main menu

## [0.8.0] - 2026-03-29
### New
- [REQ-204a6] Added Edit -> Select All action handling in MainWindow to select all HSM elements in the active canvas.

## [0.7.0] - 2026-03-29
### New
- Code restructuring to properly support element actions
- [REQ-205c6] UI editor for HSM element actions

## [0.6.0] - 2026-03-28
### New
- Workspace tree now lists nested subfolders recursively and shows SCXML files from all levels.
- Added toggle button to show/hide empty folders in workspace tree (default: hidden).
- Added workspace context menu actions for files/folders: New File, New Folder, Rename, Delete.
- Added collapse workspace tree button
- Enabled drag-and-drop move for files and folders inside the workspace tree.

## [0.5.1] - 2026-03-28
### Fix
- [REQ-103c3] Resolve paste parent correctly when multiple sibling states are selected. If there is no selected ancestor that contains all selected states, paste now targets their common direct parent (or root if parents differ).
- [REQ-103c3] Keeps existing cursor-anchor placement behavior while preserving relative positions for multi-element paste groups.
- [REQ-103c3] Recalculate transition grip geometry metadata during paste by applying paste offset to GEOMETRY points.
- [REQ-103c3] Ensures pasted transitions keep correct shape/location relative to moved pasted states.


## [0.5.0] - 2026-03-16
### New
- [REQ-103c1, REQ-103c2, REQ-103c3] Copy, cut, paste HSM elements through SCXML clipboard serialization/deserialization

## [0.4.0] - 2026-03-14
### New
- [REQ-204d4] List of recent files
- [REQ-204d5] List of recent workspaces

## [0.3.0] - 2026-03-14
### New
- [REQ-204c] Undo/Redo support

## [0.2.1] - 2026-02-22
### New
- [REQ-103b] Selection rendering for HSM elements

### Fixed
- Loading of nested elements from SCXML resulted in visual duplicates
- [REQ-103b] Incorrect cursor shapes when dragging/reparenting HSM elements
- [REQ-103b] Improved showing/hiding connection arrows for HSM elements
- [REQ-103b] Rendering and scaling of grip items

## [0.2.0] - 2026-02-22
### New
- [REQ-103f1] History state must have a parent state
- [REQ-103f2] Entry point must have a parent state
- [REQ-103f3] Exit point must have a parent state
- [REQ-103f4] Initial and final states shall be top level only
- [REQ-103f5] Visual indication of restricted move action
- [REQ-103f] All hierarchy restrictions implemented

## [0.1.0] - 2025-11-30
### New
- Rendering of transition callback and condition

### Fixed
- Improved label positioning for transitions
- Fixed HsmGraphicsView not giving some key presses to child elements (couldn't type spaces in labels)

## [0.0.1] - 2025-11-29
### New
- Start of the project versioning
- CI/CD configured
