// The icon in the tray (Windows: bottom right; Mac: the menu bar; Linux: where the desktop has a tray) and the notes
// about updates (Windows: the tray's info bubble; Mac: a notification; Linux: notify-send).
#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

namespace p0rt4l
{
class TrayIcon : public juce::SystemTrayIconComponent
{
public:
    // open: show the window (at the plugin of the last note, if any); check: load the list now; quit: quit
    TrayIcon (std::function<void (const juce::String& pluginId)> open, std::function<void()> check, std::function<void()> quit);

    // a note; pluginId: where clicking it (or the icon, on Windows) opens P0RT4L
    void notify (const juce::String& text, const juce::String& pluginId);

    void mouseDown (const juce::MouseEvent&) override;

private:
    std::function<void (const juce::String&)> onOpen;
    std::function<void()> onCheck, onQuit;
    juce::String lastNoted;
};

// a note without the tray (Mac, Linux): what the system offers
void systemNotification (const juce::String& title, const juce::String& text, std::function<void()> clicked);
} // namespace p0rt4l
