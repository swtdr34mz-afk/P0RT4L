# P0RT4L

The plugin hub of **swtdr34mz**: one window for all the plugins and the SWTD AUDIO tools. It shows every plugin from the website and whether
it is installed, and it can install, update and remove each one with one click. For **Windows**, the **Mac** (Apple
Silicon and Intel) and **Linux**. Part of the SWTD AUDIO series.

## Download

[Releases](https://github.com/swtdr34mz-afk/P0RT4L/releases/latest): `P0RT4L-<version>-Windows.zip`,
`P0RT4L-<version>-macOS.zip`, `P0RT4L-<version>-Linux.tar.gz`.

## What it does

- Lists every plugin from [the website](https://swtdr34mz-afk.github.io) with its picture, text and newest version,
  and under **SWTD AUDIO** every tool from [the SWTD AUDIO page](https://swtdr34mz-afk.github.io/SWTD.audio/).
- Installs the tools' programs too (Windows `%LOCALAPPDATA%\Programs\SWTD AUDIO`, Mac `~/Applications`, Linux
  `~/.local/opt/swtd-audio` with a menu entry) and starts them with **START**; W1R3D opens in the browser.
- Shows for each one: **not installed**, **installed** (with the version) or **update** waiting.
- **INSTALL**, **UPDATE**, **REMOVE**, and **UPDATE ALL** for everything at once.
- **D4WN COLLECTION**: one button in FX installs all of its effects (or the ones still missing).
- Installs into the usual plugin folders (on Windows the one every DAW looks into: Windows asks once for the rights):

  | | VST3 | AU | LV2 |
  |---|---|---|---|
  | Windows | `C:\Program Files\Common Files\VST3` | | |
  | Mac | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` | |
  | Linux | `~/.vst3` | | `~/.lv2` |

  Other folders can be chosen under **FOLDERS**. Most DAWs look in these folders by themselves; if yours does not,
  add the folder in its plugin settings. The standalone apps are not installed: the hub is for the DAW.
- **REMOVE** also finds copies put into the system-wide folders by hand or by a Mac installer "for all users"
  (`C:\Program Files\Common Files\VST3`, `/Library/Audio/Plug-Ins/...`). Those need an administrator's permission:
  Windows asks (UAC), the Mac asks for the password, Linux asks through pkexec.
- Sort by **newest**, **most downloaded** or **A - Z**; tabs for all, installed and updates; a search.
- Finds plugins you installed by hand, too, and reads their version.
- **RELEASE NOTES** for every plugin in the window; after an update it shows what is new since your version.
- Updates itself when a new P0RT4L is out. Works offline with the list from last time.

## Starting it the first time (auf Deutsch)

P0RT4L ist (noch) nicht signiert. Darum fragt das System beim ersten Start nach:

**Windows:** Zip entpacken, `P0RT4L.exe` doppelklicken. Kommt „Der Computer wurde durch Windows geschützt“:
auf **Weitere Informationen** klicken, dann auf **Trotzdem ausführen**. Das ist nur beim ersten Mal nötig.

**Mac:** Zip doppelklicken, `P0RT4L.app` in den Programme-Ordner ziehen. Beim ersten Mal **mit Rechtsklick →
Öffnen** starten und im Fenster nochmal **Öffnen** klicken. Geht das nicht (neuere macOS-Versionen): Systemeinstellungen
→ Datenschutz & Sicherheit → ganz unten bei P0RT4L **Trotzdem öffnen**.

**Linux:** `.tar.gz` entpacken und `P0RT4L` starten. Für den Eintrag im Startmenü `p0rt4l.desktop` nach
`~/.local/share/applications/` und `p0rt4l.png` nach `~/.local/share/icons/` kopieren.

## How it works

The list is `hub.json` on the website, made by its `tools/hub_catalog.py` from the plugin cards and the newest
releases every time the website is built. The downloads come straight from the GitHub releases. What P0RT4L installed
is noted in `installed.json` in its settings folder (Windows `%APPDATA%\P0RT4L`, Mac
`~/Library/Application Support/P0RT4L`, Linux `~/.config/P0RT4L`), together with the window's size and the last list.

## Building

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build/P0RT4LTests_artefacts/Release/P0RT4LTests    # the installer tests
```

JUCE 8 comes from GitHub. On Linux: `libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev
libxcomposite-dev libxrender-dev libfreetype-dev libfontconfig1-dev libcurl4-openssl-dev`.

For testing, the app takes `--catalog <url or file>`, `--home <folder>` (a made-up home for the plugin folders),
`--data <folder>`, `--install ID,ID` and `--shot picture.png` (a picture of the window, then it quits).

Releasing: raise `VERSION`, write the notes in `CHANGES.md`, merge. The release and its downloads follow by
themselves.

## Licence

MPL-2.0. Fonts: Space Grotesk and JetBrains Mono, both under the SIL Open Font License (`fonts/`).
