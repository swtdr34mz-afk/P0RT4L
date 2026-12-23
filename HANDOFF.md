# HANDOFF – P0RT4L

## State (12.12.2026)
- Branch `tray-notify`: P0RT4L in the background.
  - Closing the window: asked once (KEEP RUNNING / QUIT, `background.asked`); then Windows hides to the tray, Mac to the menu bar (no Dock icon), Linux minimises (not every desktop has a tray; the JUCE tray icon shows where there is one).
  - Tray icon (`src/Tray.*`): click = open (at the plugin of the last note), right-click: Open / Check now / Quit.
  - Every 3 h (15 min after a failed load) the same hub.json again; `src/Watch.*` `findNews` decides what is news (updates of installed plugins, new plugins; told once, kept in settings `background.known` / `background.told`). Notes only while the window is closed. Windows: info bubble (clicking it does nothing in JUCE: the tray icon then opens at the plugin); Mac: osascript notification (click opens nothing); Linux: notify-send with an Open action.
  - FOLDERS > IN THE BACKGROUND: keep running, start with the computer (Run key / LaunchAgent / ~/.config/autostart, with `--tray`), notify updates / new releases.
  - Self-update from the background passes `--tray` on; a second start brings the window to the front (`--tray` starts: nothing).
  - `--shot x.png --tab folders`: a picture of the FOLDERS window. Tests: "--- news".

- D4WN COLLECTION (23.12.2026): the strip above the FX list (`CollectionStrip`, `installCollection`) installs every plugin whose hub.json
  entry has a `collection` name (hub_catalog.py on the homepage: every card with `data-pack`). Gone once all are there.
  Tests by hand: `--tab fx-all --install collection`, with `--home`/`--data` in a scratch folder.

## Open
- Not tried on a real Windows/Mac desktop (only built by CI); Mac: opening P0RT4L from the Finder while it is in the menu bar shows no window (use the menu bar icon).

## Next
- Nothing planned for P0RT4L after this.
