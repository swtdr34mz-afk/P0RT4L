// P0RT4L in the background: after the window is closed it can stay in the tray (Windows), the menu bar (Mac) or
// minimised (Linux), load the list again every few hours and tell about updates and new plugins.
// This part has no windows (the tests use it): what is news in a list, the text of a note, and starting with the computer.
#pragma once
#include "Catalog.h"
#include <map>
#include <vector>

namespace p0rt4l
{
struct NewsItem
{
    juce::String id, name, version;
    bool update = false;        // false: a new plugin
};

// What is news in `catalog`: an update of an installed plugin (installed: id -> its version; a version not known is no
// news) or a plugin not seen before. `known` (the ids seen) and `told` ("ID@version" already told) are updated here,
// also for the kinds that are switched off (so switching them on later does not bring up old news). The first time
// (`known` empty) every plugin is only remembered: no "new" for the whole list.
std::vector<NewsItem> findNews (const Catalog& catalog, const std::map<juce::String, juce::String>& installed,
                                juce::StringArray& known, juce::StringArray& told, bool updates, bool releases);

// the note's text: "TREEGONE 1.11 is out" / "New: HOLYMOLY"; several in lines, more than three shortened
juce::String newsText (const std::vector<NewsItem>&);

// starting with the computer (with --tray, so P0RT4L starts without a window):
//   Windows  HKCU\Software\Microsoft\Windows\CurrentVersion\Run\P0RT4L
//   Mac      ~/Library/LaunchAgents/com.swtdr34mz.p0rt4l.plist
//   Linux    ~/.config/autostart/p0rt4l.desktop
// `app` is the program (Mac: the .app); `home` the home folder (the tests use a made-up one)
bool setStartWithComputer (bool on, const juce::File& app, const juce::File& home);
bool startsWithComputer (const juce::File& home);
} // namespace p0rt4l
