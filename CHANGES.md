# P0RT4L – changes

The newest first. Pull requests write their notes under "## Unreleased" and leave VERSION alone: after the merge
into main the release is made by itself (auto-release.yml) and the downloads are built into it.

## Unreleased

## 3.5
- Release notes: text a bit smaller again (it was too big), the window a little smaller with it

## 3.4
- REMOVE is back in the middle, between the top button and RELEASE NOTES

## 3.3
- Fixed on the Mac: P0RT4L installed with the .pkg closed itself at 95 % of its own update and did not come back, at every start. The new installer sets the rights so that it can update itself, and P0RT4L never closes any more before the new one has really started. If you are stuck on 3.2 or older: download the .pkg once more and install it over the old one, nothing else gets lost
- Fixed on the Mac: installing an older .pkg over a newer P0RT4L left no P0RT4L at all

## 3.2
- Fixed: the buttons of a plugin jumped while it was updating, and a click on RELEASE NOTES could land on REMOVE. Every button keeps its place now. RELEASE NOTES sits right under UPDATE, REMOVE below it, grey while something is running
- UPDATES and NOT INSTALLED: what is done stays in the list until you open another tab, so the plugins below don't slide under your mouse, and its RELEASE NOTES are right there

## 3.1
- Release notes / What's new: the text is now almost twice as big, the window a bit larger

## 3.0
- Linux: settings and lists now live in ~/.local/share/P0RT4L (or $XDG_DATA_HOME) instead of a P0RT4L folder in the home folder; an old one moves over by itself

## 2.9
- P0RT4L starts again for everyone who had a plugin installed that has a new name since (2.8 closed right at the start). If 2.8 does not open for you, download 2.9 once from the homepage: it cannot update itself while it does not start.

## 2.8
- **The D4WN COLLECTION in one go**: FX has one button that installs all 20 effects. If you have some of them already, it installs only the rest.

## 2.7
- **Smaller updates**: a program with a big data file that did not change (D4WN's dance clips) no longer downloads it again with every update. D4WN is the first, from its next versions on.

## 2.6
- New section **INSTRUMENTS** for real instruments (pianos and more), GRAIN PIANO first; new installs go into the VST3 folder INSTRUMENTS.
- **SWTD AUDIO** is called **TOOLS** now.

## 2.5
- **Installed plugins stay where they are**, also when updated: Ableton Live remembers plugins by their location, so moving them made them go missing in projects. Only new installs go into SYNTHS, DRUMS, FX or TOOLS.
- Plugins are placed with fresh file dates, like a copy made in Explorer. Ableton Live 11 skipped plugins with the download's old dates.

## 2.4
- **VST3 sorted by kind**: SWTD PLUGINS/SYNTHS, /DRUMS, /FX and /TOOLS, so DAW browsers that show folders group them. Plugins already installed move over once by themselves; your projects keep loading them (rescan the plugins in your DAW once). AU and LV2 stay where they are, they have to.

## 2.3
- Mac: fixed "The old ... could not be replaced" when updating an AU in the folder for all users. P0RT4L now gives itself the right to replace its own plugins there, and asks for the password once if that is not enough.

## 2.2
- **ALL** next to SYNTHS, DRUMS, FX and SWTD AUDIO: everything in one list.
- **NOT INSTALLED** next to INSTALLED: what you don't have yet, at a glance (together with ALL: across all categories).

## 2.1
- Windows: the plugins now go into VST3\SWTD PLUGINS – Ableton Live did not list them in the folder VST3\SWTDR34MZ. Your installed plugins are moved over by themselves the next time P0RT4L starts.

## 2.0
- Windows: plugins installed or updated by P0RT4L now show up in Ableton Live again (they get the normal rights of the VST3 folder, like a plugin copied there by hand). Already installed plugins are fixed with their next update or a reinstall.

## 1.9
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.8.8
- The list of plugins is loaded again whenever you bring P0RT4L to the front (and every hour in the background), so a new update shows up right away instead of hours later.

## 1.8.7
- Fixed: after P0RT4L updated itself, starting it again opened a second P0RT4L (two icons in the taskbar). Now the updated one is the only one.

## 1.8.6
- Mac: older copies from the website installers (in /Library) are now explained before the password question, and all of them go with one password instead of one per plugin
- If an older copy stays (password not given), P0RT4L now says where it is and how to remove it

## 1.8.5
- Fix: the self-update could stop with "Could not move the running P0RT4L aside" (e.g. when a leftover from the last update was still locked by a virus scanner). P0RT4L now tries again and, if the running copy really cannot be moved, swaps in the new version right after it has closed

## 1.8.4
- Fix: on some computers P0RT4L removed the installed plugins themselves at every start ("Tidied up: … older copies removed", everything NOT INSTALLED). It took one plugin, seen under two spellings of the same folder, for two copies. Now only real older copies are removed – install your plugins once more and they stay

## 1.8.3
- Mac: AU is now ticked under INSTALL by default (also once for everyone updating), so the plugins show up in Logic Pro and GarageBand. Untick it if you only want VST3

## 1.8.2
- Mac: plugins in the folders for all users no longer need the password for every install and update. P0RT4L asks once and sets up access for your user only, then installs and updates go in without asking. The plugins stay in the standard system folders

## 1.8.1
- Fix (Windows 11): with many plugins installed, P0RT4L could take minutes to open and then freeze ("Not Responding"). It now reads your plugin folders once instead of once per plugin, so it opens and refreshes right away

## 1.8.0
- New: P0RT4L can keep running in the tray (Mac: menu bar) after its window is closed and tells you when an installed plugin has an update or a new plugin is out; it can also start with the computer. Asked once at the first close, changeable under FOLDERS.

## 1.7.0
- New: one plugin, one copy – at the start P0RT4L removes older copies your DAW would list twice (an old version, an old name, a copy outside the SWTDR34MZ folder); if you chose your own folders, it asks first
- CRUISE (formerly ARIA): the old ARIA files are found and replaced

## 1.6.1
- The sort MOST DOWNLOADED is gone, as download counts are no longer shown. A saved MOST DOWNLOADED setting falls back to NEWEST.

## 1.6.0
- **Choose your formats.** INSTALL in the footer (VST3, CLAP, and AU on the Mac or LV2 on Linux) sets which plugin formats are installed and updated; new installs start with VST3 only. Unticking a format asks once whether to remove its copies or keep them. A community wish.

## 1.5.1
- **UPDATE ALL and the sections agree.** UPDATE ALL counts every section, the UPDATES tab only the open one, so an update under DRUMS or SWTD AUDIO was easy to miss. Now a section with updates shows the number on its button, e.g. DRUMS (1).

## 1.5.0
- VST3 (and CLAP) now go into a folder of their own: VST3/SWTDR34MZ. What P0RT4L put right into VST3 before is moved over by itself; other copies there are replaced on the next update, so your DAW never sees a plugin twice. Projects keep working (worst case: one plugin rescan). Idea by AndrewS.
- Mac, ALL USERS: plugins a .pkg installed could not be updated or removed ("The old ….component could not be replaced"). P0RT4L now asks for the password and replaces or removes them. Thanks Zelman.

## 1.4.0
- Fix: renamed plugins (FAKE5, GALA SH-1T, JD-NEIN, JP8888/ACHTACHT, NIQUE D0, PEEK, HYDRATE, ULIS-DMNA, PROPHET 67, KONSEQUENT 37, DROMEDAR, SOLARIS-23) - an update now takes out the old AU/VST3 under the old name, so the DAW no longer shows both. (Thanks irishmoss413 for the report!)
- **Mac and Linux: install into the folders for all users.** Under FOLDERS each format now has an ALL USERS button (Mac: /Library/Audio/Plug-Ins/..., Linux: /usr/local/lib/...). P0RT4L then installs and updates there and asks for your password each time (the Mac's password window, pkexec on Linux). DEFAULT goes back to your own folders. (Windows already installs into C:\Program Files\Common Files.)

## 1.3.4
- **Plugins installed by hand are found in subfolders too.** The Windows downloads come as a folder (e.g. PROBLEM12-Windows); whoever dragged that whole folder into VST3 saw the plugin as not installed in P0RT4L. Now it is found there (up to two folders deep), and UPDATE puts the new version straight into the VST3 folder and clears out the old copy with its folder.

## 1.3.3
- **UPDATE NOW** instead of GET IT: a new P0RT4L is installed right in P0RT4L, no GitHub page any more. If it did not work by itself, the banner says why and UPDATE NOW tries again.
- **P0RT4L in a protected folder** (e.g. C:\Program Files): Windows asks once for the rights, then P0RT4L updates itself there too.

## 1.3.2
- The release notes window is tidier: no ON GITHUB button any more, everything is right there in P0RT4L.

## 1.3.1
- **"Show after every update"**: a tick in the WHAT'S NEW window. Untick it and updates go through quietly - the notes are still there under RELEASE NOTES. Switch it back on there or under FOLDERS.

## 1.3.0
- **RELEASE NOTES** for every plugin and tool, right in P0RT4L (where DETAILS was): what is new in each version, no file to download and no web page to open. The versions newer than yours are marked NEW.
- **After an update** P0RT4L shows by itself what is new since your version - also over several versions at once, and after UPDATE ALL for all the updated plugins in one window.

## 1.2.0
- **Sections:** SYNTHS, DRUMS, FX and SWTD AUDIO at the top, sorted like the website. FX shows up as soon as the first effect is out.
- **Updates itself:** when a new P0RT4L is out, it downloads it, puts it in place of the old one and starts again by itself. No more downloading and unpacking by hand (from this version on).
- **Windows: the plugins now go into `C:\Program Files\Common Files\VST3`**, the folder every DAW looks into. Windows asks once for the rights (the usual "allow this app to make changes" question); after that, P0RT4L installs there without asking.
- Plugins that P0RT4L 1.0 or 1.1 put into the old folder (`%LOCALAPPDATA%\Programs\Common\VST3`) are moved over by themselves at the first start.

## 1.1.2
- REMOVE now also removes plugins that were copied into the folders for all users by hand or with a Mac installer (Windows `C:\Program Files\Common Files\VST3`, Mac `/Library/Audio/Plug-Ins`): your computer asks for permission (Windows: "Do you want to allow...", Mac: your password) and then they are gone. Before, P0RT4L could only say "delete it by hand".
- Removing runs in the background, so the window stays usable while the system asks.

## 1.1.1
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and P0RT4L goes into Applications - no Gatekeeper trouble with the app. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 1.1.0
- **SWTD AUDIO**: next to PLUGINS at the top, all the SWTD AUDIO tools: BR41NROD, V0LN4, SL1D3, SYNC0P, R3W1ND, T0X1C and W1R3D. New tools on the SWTD AUDIO page show up here by themselves.
- The tools' programs are installed too (Windows `%LOCALAPPDATA%\Programs\SWTD AUDIO`, Mac `~/Applications`, Linux `~/.local/opt/swtd-audio` with an entry in the applications menu), and START opens them right from P0RT4L. Tools that are also plugins (V0LN4, T0X1C) get both.
- W1R3D runs in the browser: OPEN opens it.
- The programs' folder can be changed under FOLDERS (APPS).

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
