#include "Watch.h"

namespace p0rt4l
{
std::vector<NewsItem> findNews (const Catalog& catalog, const std::map<juce::String, juce::String>& installed,
                                juce::StringArray& known, juce::StringArray& told, bool updates, bool releases)
{
    std::vector<NewsItem> news;
    const bool firstTime = known.isEmpty();
    for (auto& p : catalog.plugins)
    {
        if (p.version.isEmpty() && ! p.isWeb())
            continue;   // (no release yet: told about once it has one)
        if (! known.contains (p.id))
        {
            bool renamed = false;   // (a renamed plugin is not new)
            for (auto& w : p.was)
                renamed = renamed || known.contains (w);
            known.add (p.id);
            if (! firstTime && ! renamed && releases)
                news.push_back ({ p.id, p.name, p.version, false });
        }
        auto it = installed.find (p.id);
        if (it == installed.end() || it->second.isEmpty() || compareVersions (p.version, it->second) <= 0)
            continue;
        auto key = p.id + "@" + p.version;
        if (told.contains (key))
            continue;
        // (an older version told about before: forgotten, only the newest one counts)
        for (int i = told.size(); --i >= 0;)
            if (told[i].upToLastOccurrenceOf ("@", false, false) == p.id)
                told.remove (i);
        told.add (key);
        if (updates)
            news.push_back ({ p.id, p.name, p.version, true });
    }
    return news;
}

juce::String newsText (const std::vector<NewsItem>& news)
{
    juce::StringArray lines;
    for (auto& n : news)
        lines.add (n.update ? n.name + " " + n.version + " is out" : "New: " + n.name);
    if (lines.size() > 3)
    {
        auto more = lines.size() - 2;
        lines.removeRange (2, lines.size());
        lines.add ("and " + juce::String (more) + " more");
    }
    return lines.joinIntoString ("\n");
}

//======================================================================================================================
#if JUCE_WINDOWS
static const char* runKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\\P0RT4L";
#endif

static juce::File autostartFile (const juce::File& home)
{
   #if JUCE_MAC
    return home.getChildFile ("Library/LaunchAgents/com.swtdr34mz.p0rt4l.plist");
   #else
    return home.getChildFile (".config/autostart/p0rt4l.desktop");
   #endif
}

bool setStartWithComputer (bool on, const juce::File& app, const juce::File& home)
{
   #if JUCE_WINDOWS
    juce::ignoreUnused (home);
    if (! on)
    {
        juce::WindowsRegistry::deleteValue (runKey);
        return true;
    }
    return juce::WindowsRegistry::setValue (runKey, "\"" + app.getFullPathName() + "\" --tray");
   #else
    auto f = autostartFile (home);
    if (! on)
        return ! f.exists() || f.deleteFile();
    f.getParentDirectory().createDirectory();
   #if JUCE_MAC
    auto esc = [] (const juce::String& s) { return s.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;"); };
    juce::String text;
    text << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
         << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
         << "<plist version=\"1.0\">\n<dict>\n"
         << "  <key>Label</key><string>com.swtdr34mz.p0rt4l</string>\n"
         << "  <key>ProgramArguments</key>\n  <array>\n"
         << "    <string>/usr/bin/open</string>\n    <string>-a</string>\n"
         << "    <string>" << esc (app.getFullPathName()) << "</string>\n"
         << "    <string>--args</string>\n    <string>--tray</string>\n"
         << "  </array>\n  <key>RunAtLoad</key><true/>\n</dict>\n</plist>\n";
   #else
    auto path = app.getFullPathName();
    if (auto appImage = juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {}); appImage.isNotEmpty())
        path = appImage;   // (an AppImage runs from a folder that is gone after it quits)
    juce::String text;
    text << "[Desktop Entry]\nType=Application\nName=P0RT4L\nComment=Tells you about plugin updates\n"
         << "Exec=\"" << path.replace ("\\", "\\\\").replace ("\"", "\\\"") << "\" --tray\n"
         << "Terminal=false\nX-GNOME-Autostart-enabled=true\n";
   #endif
    return f.replaceWithText (text);
   #endif
}

bool startsWithComputer (const juce::File& home)
{
   #if JUCE_WINDOWS
    juce::ignoreUnused (home);
    return juce::WindowsRegistry::valueExists (runKey);
   #else
    return autostartFile (home).existsAsFile();
   #endif
}
} // namespace p0rt4l
