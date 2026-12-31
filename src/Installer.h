// Installing, finding and removing the plugins.
//
// The plugins go into the usual plugin folders:
//   Windows  VST3  C:\Program Files\Common Files\VST3  (where every DAW looks; Windows asks once for the rights)
//   Mac      VST3  ~/Library/Audio/Plug-Ins/VST3      AU  ~/Library/Audio/Plug-Ins/Components
//   Linux    VST3  ~/.vst3                            LV2 ~/.lv2
// VST3 and CLAP in a folder of their own inside it (VST3\SWTDR34MZ): every DAW looks in there too, and the folder stays
// tidy. (AU and LV2 not: the Mac and many LV2 hosts look only right in their folder.)
// (CLAP, if a plugin ever has one: the CLAP folder of the system.) The standalone apps are left out: the hub is for
// the DAW. What P0RT4L installed is written down in installed.json (in its settings folder), with the version; a
// plugin put there by hand is found too (by its name and the swtdr34mz in its bundle) and its version read from it.
#pragma once
#include "Catalog.h"
#include <functional>
#include <map>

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
    juce::Array<juce::File> alsoLook;   // other folders: only looked at, to find copies put there by hand
    juce::Array<juce::File> moveFrom;   // where an older P0RT4L put the plugins (Windows: the user's own VST3 folder):
                                        // what it installed there is moved to the folder used now

    // this computer's folders; home is the user's home folder (a made-up one in the tests)
    static Places defaults (const juce::File& home);
    // VST3 and CLAP into the folder SWTDR34MZ inside the one chosen (unless it already is that folder); what an older
    // P0RT4L put right in the chosen folder is moved in there, what someone else put there is still found
   #if JUCE_WINDOWS
    // Windows: not named like the maker - Ableton Live did not list the plugins in a VST3 subfolder called SWTDR34MZ
    // (renamed, they showed up); P0RT4L 1.x/2.0 used that name, its plugins are moved over once
    static constexpr const char* ownFolder = "SWTD PLUGINS";
    static constexpr const char* oldOwnFolder = "SWTDR34MZ";
   #else
    static constexpr const char* ownFolder = "SWTDR34MZ";
    static constexpr const char* oldOwnFolder = nullptr;
   #endif
    void useOwnFolders();
    juce::File folderFor (Kind) const;
    // where a plugin of this kind goes: VST3 into a folder for its kind of plugin inside the own folder
    // (SWTD PLUGINS/SYNTHS, /DRUMS, /FX, /TOOLS), so DAW browsers that show folders group them; the others as folderFor
    // (AU and LV2 must lie right in their folder, or the DAW does not find them)
    juce::File targetFor (Kind, const PluginInfo&) const;
    static juce::String categoryFolder (const PluginInfo&);
    juce::Array<Kind> kinds() const;    // the formats this system uses, and app
    juce::Array<Kind> pluginKinds() const;   // the same without app
    // (Mac, Linux) the folder for all users of a format, chosen under FOLDERS with ALL USERS: P0RT4L asks for the
    // administrator's password to write there. Windows: none (the plugins go into the system folder anyway)
    static juce::File systemFolderFor (Kind);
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
    // removes only the copies in these formats (a format no longer chosen under INSTALL); the rest stays installed
    juce::Result remove (const PluginInfo&, const juce::Array<Kind>& only);

    // the plugin formats to install (chosen in the footer; empty: all the system has). A tool's program always.
    // An update leaves a copy in a format not chosen as it is: removing it is asked once, when the format is unticked
    void setFormats (const juce::Array<Kind>&);
    juce::Array<Kind> getFormats() const;
    bool wants (Kind) const;
    // the plugin formats of what P0RT4L installed (to start the choice with what someone already has)
    juce::Array<Kind> installedKinds() const;
    // a plugin that got a new name: what is installed under an old name becomes its own (once), so its next update
    // replaces the old files instead of putting a second copy beside them
    void adoptRenamed (const std::vector<PluginInfo>&);

    // one plugin, one copy per format: every other bundle of it that a DAW would also list (an old version, an old
    // name, a copy outside the plugin folder P0RT4L uses). The one kept: the copy in P0RT4L's folder if there is one,
    // else the newest. outsideChosen: of those, the ones lying in another folder than the one the user chose
    juce::StringArray extraCopies (const PluginInfo&) const;
    // deletes those (a copy in a folder for all users with the administrator's permission) and forgets them
    juce::Result removeCopies (const PluginInfo&, const juce::StringArray& paths);
    // the copies among paths P0RT4L may not delete itself (a website installer's .pkg put them in a folder for all
    // users): all removed with ONE permission question; fails if any is still there
    juce::Result removeLocked (const juce::StringArray& paths);
    // true if P0RT4L may not delete one of these on its own (in a folder for all users, or a bundle a .pkg left there
    // that belongs to the system): removing it will ask for permission
    static bool needsAdmin (const juce::StringArray& paths);
    // how the copies in system folders are deleted with the administrator's permission (the tests put a stand-in here)
    std::function<juce::Result (const juce::StringArray& paths, const juce::String& name)> deleteAsAdmin;

    juce::File getManifestFile() const { return data.getChildFile ("installed.json"); }

    // installed by an older P0RT4L into a folder of moveFrom: moved to today's folder
    bool needsMove (const PluginInfo&) const;
    juce::Result move (const PluginInfo&);

    // the folder exists and P0RT4L may write into it - on Windows after asking once for the right to (a system folder)
    bool makeWritable (const juce::File& dir) const;

    // while one of these lives, find() looks into each plugin folder only once and remembers what is there: for
    // finding every plugin of the list in one go (read once per plugin, a big VST3 folder froze the window for minutes)
    struct Batch
    {
        explicit Batch (const Installer& x) : i (x) { const juce::ScopedLock sl (i.lock); ++i.batching; }
        ~Batch() { const juce::ScopedLock sl (i.lock); if (--i.batching == 0) i.scanned.clear(); }
        const Installer& i;
    };

private:
    juce::var loadManifest() const;
    void saveManifest (const juce::var&) const;
    juce::Array<juce::File> lookIn (Kind) const;

    juce::File data;
    Places places;
    juce::Array<Kind> formats;
    juce::CriticalSection lock;
    mutable int batching = 0;
    mutable std::map<juce::String, juce::Array<juce::File>> scanned;   // folder + ending -> its bundles (in a Batch)
    juce::Array<juce::File> bundlesOf (const juce::File& dir, const juce::String& ext) const;
};

// the format of an installed path, by its ending (a program, a folder or a menu entry: app)
Kind kindOfPath (const juce::String& path);
// the formats in a settings line ("VST3,AU"), and back
juce::Array<Kind> formatsFrom (const juce::String&);
juce::String formatsText (const juce::Array<Kind>&);

// the pieces the installer and the self-update share
juce::Result runTool (const juce::StringArray& args, int timeoutMs = 180000);
juce::Result download (const juce::String& url, const juce::File& to, const Progress& progress);
juce::Result extract (const juce::File& archive, const juce::File& into);
bool moveOrCopy (const juce::File& from, const juce::File& to);
bool canWriteIn (const juce::File& dir);

// Mac: an app the .pkg put into Applications belongs to the system, this user may not even rename it. mayReplace: is it
// ours to replace; takeOver: makes it this user's, once, with the Mac's password window. (elsewhere: always yes)
bool mayReplace (const juce::File& app);
juce::Result takeOver (const juce::File& app);
// Windows: asks once (the admin question) to make the folder writable for this user; elsewhere: false
bool askForWriteRights (const juce::File& dir);

// (Windows) the copy or delete P0RT4L does with admin rights, when started with --elevated-copy FROM TO / --elevated-delete PATH
juce::Result elevatedCommand (const juce::StringArray& args);

// for the tests and the UI
juce::String normalise (const juce::String& name);
bool isOurBundle (const juce::File& bundle);
juce::String bundleVersion (const juce::File& bundle);
} // namespace p0rt4l
