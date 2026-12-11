# HANDOFF – P0RT4L

## State (11.12.2026)
- Branch `install-formats`: INSTALL format choice in the footer (VST3 and CLAP everywhere, plus AU on the Mac / LV2 on Linux; CLAP ships with ~8 plugins, e.g. TREEGONE, OASE, HARTERMIST).
  - Saved in settings as `formats` (e.g. `VST3,AU`). First start: VST3 plus the formats P0RT4L already installed (no one loses updates).
  - `Installer::setFormats` filters what an install/update puts in; a copy in an unticked format is left alone and stays in installed.json.
  - Unticking asks once: REMOVE (`Installer::remove (info, { kind })`) or KEEP. Ticking offers ADD NOW for the installed plugins.
  - Test: tests/installer_tests.cpp "--- formats".

## Open
- PR #24 (remove MOST DOWNLOADED sort) and #26 (one copy) are open from other chats.

## Next
- Nothing planned for P0RT4L after this.
