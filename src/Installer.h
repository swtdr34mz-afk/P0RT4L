// Installing, finding and removing the plugins.
//
// Everything goes into the user's own plugin folders, so no admin rights are needed:
//   Windows  VST3  %LOCALAPPDATA%\Programs\Common\VST3
//   Mac      VST3  ~/Library/Audio/Plug-Ins/VST3      AU  ~/Library/Audio/Plug-Ins/Components
//   Linux    VST3  ~/.vst3                            LV2 ~/.lv2
// (CLAP, if a plugin ever has one: the CLAP folder of the system.) The standalone apps are left out: the hub is for
// the DAW. What P0RT4L installed is written down in installed.json (in its settings folder), with the version; a
// plugin put there by hand is found too (by its name and the swtdr34mz in its bundle) and its version read from it.
#pragma once
#include "Catalog.h"
#include <functional>

namespace p0rt4l
{
enum class Kind { vst3, au, lv2, clap, app };   // app: the SWTD AUDIO tools' own programs
juce::String kindName (Kind);

struct Places
{
    juce::File vst3, au, lv2, clap;     // where P0RT4L installs (au only on the Mac, lv2 only on Linux)
    juce::File apps;                    // the tools' programs: Windows %LOCALAPPDATA%\Programs\SWTD AUDIO, Mac ~/Applications,
                                        // Linux ~/.local/opt/swtd-audio (with a menu entry in ~/.local/share/applications)
    juce::File menuEntries;             // (Linux) where the .desktop files go
    juce::Array<juce::File> alsoLook;   // the system-wide folders: only looked at, to find copies put there by hand

    // this computer's folders; home is the user's home folder (a made-up one in the tests)
    static Places defaults (const juce::File& home);
    juce::File folderFor (Kind) const;
    juce::Array<Kind> kinds() const;    // the formats this system uses, and app
    juce::Array<Kind> pluginKinds() const;   // the same without app
};

struct Installed
{
    juce::String version;       // empty: installed, but which version is not known
    juce::StringArray paths;    // every bundle of it (and a tool's program folder and menu entry)
    juce::String launch;        // a tool's program, to start it (empty: none)
    bool byHub = false;         // in installed.json
    bool any() const { return ! paths.isEmpty(); }
};

// how far it is (0..1, or -1 when not known) and what happens; return false to stop
using Progress = std::function<bool (double, const juce::String&)>;

class Installer
{
public:
    Installer (const juce::File& dataFolder, const Places& places);

    const Places& getPlaces() const { return places; }
    void setPlaces (const Places& p);

    Installed find (const PluginInfo&) const;
    juce::Result install (const PluginInfo&, const Progress&);
    // removes every copy it finds; a copy in a system folder (put there by hand or by a .pkg "for all users") is
    // removed with the administrator's permission: the system asks for it (Windows UAC, the Mac's password, pkexec)
    juce::Result remove (const PluginInfo&);

    // true if one of these is in a folder P0RT4L may not change on its own (removing it will ask for permission)
    static bool needsAdmin (const juce::StringArray& paths);
    // how the copies in system folders are deleted with the administrator's permission (the tests put a stand-in here)
    std::function<juce::Result (const juce::StringArray& paths, const juce::String& name)> deleteAsAdmin;

    juce::File getManifestFile() const { return data.getChildFile ("installed.json"); }

private:
    juce::var loadManifest() const;
    void saveManifest (const juce::var&) const;
    juce::Array<juce::File> lookIn (Kind) const;

    juce::File data;
    Places places;
    juce::CriticalSection lock;
};

// for the tests and the UI
juce::String normalise (const juce::String& name);
bool isOurBundle (const juce::File& bundle);
juce::String bundleVersion (const juce::File& bundle);
} // namespace p0rt4l
