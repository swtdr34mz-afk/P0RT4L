# P0RT4L – changes

The newest first. To release a new version: raise the number in VERSION and put its notes here under
"## <the new number>". After the merge into main the release is made by itself (auto-release.yml) and the downloads
are built into it.

## 1.0.1
- SORT next to the search: NEWEST (the newest releases at the top, like on the website), MOST DOWNLOADED or A - Z. P0RT4L remembers the choice.
- Each plugin shows how often it was downloaded.

## 1.0.0
The first P0RT4L: one window for all the swtdr34mz plugins.
- Every plugin from the website with its picture, its text and its newest version.
- For each one: not installed, installed (which version) or an update waiting. INSTALL, UPDATE and REMOVE with one click, UPDATE ALL for everything at once.
- Installs into your own plugin folders, so no admin rights are needed: Windows `%LOCALAPPDATA%\Programs\Common\VST3`, Mac `~/Library/Audio/Plug-Ins/VST3` and `Components` (AU), Linux `~/.vst3` and `~/.lv2`. Other folders can be chosen under FOLDERS.
- Finds plugins you installed by hand too, and reads their version.
- Tabs for ALL, INSTALLED and UPDATES, and a search.
- Tells you when there is a new P0RT4L.
- Works offline with the list from last time.
- The window remembers its size and place.
- Windows, Mac (Apple Silicon and Intel) and Linux.
