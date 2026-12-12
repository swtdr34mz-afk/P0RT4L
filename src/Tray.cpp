#include "Tray.h"
#include <BinaryData.h>

namespace p0rt4l
{
// the Mac's menu bar wants a black shape on nothing (the system colours it): a ring with a dot, the portal
static juce::Image templateImage()
{
    juce::Image img (juce::Image::ARGB, 36, 36, true);
    juce::Graphics g (img);
    g.setColour (juce::Colours::black);
    g.drawEllipse (5.0f, 5.0f, 26.0f, 26.0f, 4.0f);
    g.fillEllipse (13.0f, 13.0f, 10.0f, 10.0f);
    return img;
}

TrayIcon::TrayIcon (std::function<void (const juce::String&)> open, std::function<void()> check, std::function<void()> quit)
    : onOpen (std::move (open)), onCheck (std::move (check)), onQuit (std::move (quit))
{
    auto icon = juce::ImageCache::getFromMemory (BinaryData::icon_png, BinaryData::icon_pngSize)
                    .rescaled (32, 32, juce::Graphics::highResamplingQuality);
    setIconImage (icon, templateImage());
    setIconTooltip ("P0RT4L");
}

void TrayIcon::notify (const juce::String& text, const juce::String& pluginId)
{
    lastNoted = pluginId;
   #if JUCE_WINDOWS
    showInfoBubble ("P0RT4L", text);
   #else
    juce::Component::SafePointer<TrayIcon> safe (this);
    systemNotification ("P0RT4L", text, [safe, pluginId]
    {
        if (safe != nullptr)
        {
            safe->lastNoted.clear();
            safe->onOpen (pluginId);
        }
    });
   #endif
}

void TrayIcon::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
    {
        auto id = lastNoted;
        lastNoted.clear();
        onOpen (id);
        return;
    }
    juce::Component::SafePointer<TrayIcon> safe (this);
    juce::PopupMenu m;
    m.addItem ("Open", [safe]
    {
        if (safe == nullptr)
            return;
        auto id = safe->lastNoted;
        safe->lastNoted.clear();
        safe->onOpen (id);
    });
    m.addItem ("Check now", [safe] { if (safe != nullptr) safe->onCheck(); });
    m.addSeparator();
    m.addItem ("Quit", [safe] { if (safe != nullptr) safe->onQuit(); });
   #if JUCE_MAC
    showDropdownMenu (m);   // (the menu bar's own menu)
   #else
    juce::Process::makeForegroundProcess();   // (Windows: else the menu does not close when clicked elsewhere)
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
   #endif
}

void systemNotification (const juce::String& title, const juce::String& text, std::function<void()> clicked)
{
   #if JUCE_MAC
    // (AppleScript's notification; clicking it cannot open P0RT4L - the icon in the menu bar does)
    juce::ignoreUnused (clicked);
    auto lit = [] (const juce::String& t) { return "\"" + t.replace ("\\", "\\\\").replace ("\"", "\\\"").replace ("\n", ", ") + "\""; };
    juce::ChildProcess cp;
    cp.start (juce::StringArray { "/usr/bin/osascript", "-e", "display notification " + lit (text) + " with title " + lit (title) }, 0);
   #elif JUCE_LINUX || JUCE_BSD
    // notify-send with an action waits until the note is clicked or closed; on its own thread (no busy waiting)
    juce::Thread::launch ([title, text, clicked]
    {
        juce::ChildProcess cp;
        if (! cp.start (juce::StringArray { "notify-send", "-a", "P0RT4L", "-A", "open=Open", title, text }))
            return;   // (no notify-send)
        auto out = cp.readAllProcessOutput().trim();
        if (cp.getExitCode() != 0 && ! out.contains ("open"))
        {
            juce::ChildProcess plain;   // (an older notify-send without actions)
            if (plain.start (juce::StringArray { "notify-send", "-a", "P0RT4L", title, text }))
                plain.waitForProcessToFinish (5000);
            return;
        }
        if (out == "open" || out.endsWith ("\nopen"))
            juce::MessageManager::callAsync (clicked);
    });
   #else
    juce::ignoreUnused (title, text, clicked);
   #endif
}
} // namespace p0rt4l
