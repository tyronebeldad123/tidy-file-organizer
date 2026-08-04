# Tidy — GUI File Organizer + Duplicate Finder (v2)

A real **desktop app** with a window, tabs, a file table, and confirmation modals.
Built in C++ with Dear ImGui.

## New in v2
- **Undo** — every organize is logged to `.tidy_log`; one button restores files to
  their exact original names and locations, and removes the empty category folders.
- **Browse** — native Windows "pick a folder" dialog (no typing paths).
- **Sort modes** — organize by **Type** (Images/, Code/…) or by **Date** (`2026/08/`).
- **Delete duplicates** — keeps one copy of each group, deletes the rest (confirm modal).
- **Settings tab** — toggle which categories are active + pick an accent color.

## Files
- `main.cpp`     — the GUI (window, tabs, table, modals, browse/undo/settings)
- `organizer.h`  — sorting, duplicate detection, undo log, delete logic
- `CMakeLists.txt` — auto-downloads ImGui + GLFW; links Windows shell libs

## Rebuild (you already have the tools installed!)
In VS Code with the `Tidy` folder open:
1. `F1` → **CMake: Configure**
2. `F1` → **CMake: Build**  (or the Build button on the blue bottom bar)
3. Double-click `build\TidyGUI.exe`

That's it — no need to reinstall anything. The new `Browse` button needs the
`shell32/ole32` libraries, which the updated `CMakeLists.txt` now links automatically.

## Using it
1. **Browse** to a folder (or paste a path) → it scans automatically.
2. Pick **Sort by: Type** or **Date**.
3. **Organize tab** → untick anything to skip → **Organize selected files** → confirm.
4. Changed your mind? Hit **Undo last organize** → confirm → everything goes back.
5. **Duplicates tab** → **Delete duplicates** to reclaim space (this one is NOT undoable).
6. **Settings tab** → turn off categories you never want touched, or change the color.

## Notes
- Files move **within the same folder**. Name clashes get `_1`, `_2` — nothing overwritten.
- Undo only covers the **most recent** organize (the log is replaced each run).
- Delete duplicates is permanent — the confirm modal warns you.
- The MinGW build is static + `-mwindows`: one portable `.exe`, no console window.

