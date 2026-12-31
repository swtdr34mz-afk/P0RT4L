// The hub's window content: the header, the tabs (ALL / INSTALLED / UPDATES) with the search, the list of plugins,
// and the footer with the folders.
#pragma once
#include "Catalog.h"
#include "Installer.h"
#include "Look.h"
#include "Notes.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace p0rt4l
{
struct Options
{
    juce::String catalogUrl = Catalog::defaultUrl;
    juce::File home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    juce::File data;                 // the settings folder (installed.json, the pictures, the last list)
    juce::File shot;                 // --shot: a picture of the window into this file, then quit (for the website/tests)
    juce::String shotTab;            // --tab [tools-|drums-|fx-|all-]all|installed|notinstalled|updates for the picture
    juce::String autoInstall;        // --install ID,ID: install these at the start (with --shot: for the tests); "collection": the whole one
    juce::StringArray args;          // the options P0RT4L was started with (passed on to the updated P0RT4L)
    bool updated = false;            // --updated: started by the self-update (no second try in this run)
};

class PluginRow;
class CollectionStrip;

// the settings of the background (FOLDERS > IN THE BACKGROUND; see Watch.h)
namespace background
{
    constexpr const char* keep = "background.keep";            // keep running after the window is closed
    constexpr const char* asked = "background.asked";          // asked once, at the first close
    constexpr const char* updates = "background.notifyUpdates";
    constexpr const char* releases = "background.notifyNew";
    constexpr const char* autostart = "background.autostart";
    constexpr const char* known = "background.known";          // the plugins seen (comma-separated ids)
    constexpr const char* told = "background.told";            // the updates told about (ID@version)
}

class MainComponent : public juce::Component, private juce::Timer
{
public:
    MainComponent (const Options&, juce::PropertiesFile& settings);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // the row asks for these
    void installPlugin (const juce::String& id);
    void removePlugin (const juce::String& id);
    void stopPlugin (const juce::String& id);
    void startPlugin (const juce::String& id);
    void showNotes (const juce::String& id);
    const Catalog& getCatalog() const { return catalog; }
    juce::Image imageFor (const juce::String& url);

    bool isBusy() const;

    // the background (Main.cpp): the window hidden (only timers that matter run), a list loaded again (ok: it could
    // be read), the settings changed under FOLDERS, and showing one plugin (a note clicked)
    void setInBackground (bool);
    void checkNow() { loadCatalog(); }
    // the list again when the window comes to the front and the last one is older than a few minutes
    // (a release that came while P0RT4L was open shows at once, not after the next timer)
    void checkIfStale() { if (! loading && juce::Time::getMillisecondCounter() - lastLoad > 5u * 60u * 1000u) loadCatalog(); }
    std::function<void (bool ok)> onFreshList;
    std::function<void()> onBackgroundChanged;
    void showPlugin (const juce::String& id);
    std::map<juce::String, juce::String> installedVersions() const;   // id -> version, of what is installed

private:
    enum class Tab { all, installed, notInstalled, updates };
    enum class Sort { newest, name };
    enum class Section { synths, drums, fx, tools, instruments, everything };   // everything: all sections at once (ALL)
    Section section = Section::synths;
    void setSection (Section);
    static Section sectionOf (const PluginInfo&);
    juce::TextButton sectionSynths { "SYNTHS" }, sectionDrums { "DRUMS" }, sectionFx { "FX" }, sectionTools { "TOOLS" }, sectionInstruments { "INSTRUMENTS" }, sectionAll { "ALL" };
    juce::Array<juce::TextButton*> sectionButtons() { return { &sectionSynths, &sectionDrums, &sectionFx, &sectionTools, &sectionInstruments, &sectionAll }; }
    bool inSection (const PluginInfo& p) const { return section == Section::everything || sectionOf (p) == section; }

    void timerCallback() override;
    void loadCatalog();
    void catalogArrived (const juce::String& json, const juce::String& error, bool fromCache);
    void rebuildRows();
    void layoutRows();
    void refreshCounts();
    void showFolders();
    Places folders() const;
    void applyFolders();
    void updateAll();
    // the collection (the D4WN COLLECTION: 20 effects that belong together): a strip above the FX list installs all of it
    // that is missing, one after the other; gone once everything is there
    std::unique_ptr<CollectionStrip> strip;
    juce::StringArray collectionRun;      // what the strip's button is installing (ids), empty: nothing
    void installCollection();
    void stopCollection();
    void refreshCollection();
    // INSTALL in the footer: the plugin formats to install (only those the system has; only shown with more than one)
    void setupFormats();
    void formatClicked (int index);
    void removeFormat (Kind);
    juce::OwnedArray<juce::ToggleButton> formatToggles;
    juce::Array<Kind> formatKinds;
    void takeShot();
    void startSelfUpdate();
    void moveOldInstalls();
    bool movedOld = false;
    // one plugin, one copy: older copies a DAW would list beside the right one (old versions, old names, copies outside
    // P0RT4L's folder) go by themselves at the start - after asking, when the user chose folders of their own
    void tidyCopies();
    bool tidied = false;
    bool selfUpdating = false;
    bool inBackground = false;
    int selfUpdateTries = 0;            // (failed self-updates in this run)
    void showUpdateButton();
    std::vector<NotesEntry> pendingNotes;   // (the updates done while others still run: shown together at the end)
    juce::StringArray launchArgs;

    Options options;
    juce::PropertiesFile& settings;
    std::unique_ptr<Installer> installer;
    Catalog catalog;
    juce::String catalogError;
    bool loading = true, offline = false;
    juce::uint32 lastLoad = 0;   // (when the list was last asked for: checkIfStale)

    juce::Image logo;
    juce::TextButton refreshButton { "REFRESH" }, updateAllButton { "UPDATE ALL" };
    juce::TextButton tabAll { "ALL" }, tabInstalled { "INSTALLED" }, tabNotInstalled { "NOT INSTALLED" }, tabUpdates { "UPDATES" };
    juce::TextEditor search;
    juce::TextButton sortButton;
    Sort sort = Sort::newest;
    void setSort (Sort);
    juce::TextButton bannerButton, foldersButton { "FOLDERS" }, openButton { "OPEN FOLDER" };
    juce::String bannerText;
    juce::Colour bannerColour;
    Tab tab = Tab::all;
    std::function<void (Tab)> setTab;
    juce::StringArray stays;             // installed or updated in this tab: listed until the tab changes

    juce::Viewport viewport;
    juce::Component listHolder;
    juce::OwnedArray<PluginRow> rows;

    juce::ThreadPool jobs { 1 };       // installs and removes, one after the other
    juce::ThreadPool fetches { 3 };    // the list and the pictures
    std::map<juce::String, juce::Image> images;
    juce::StringArray imagesAsked;
    juce::CriticalSection imageLock;

    int shotWait = 0, tabsBottom = 0;
    juce::Rectangle<int> footArea, bannerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace p0rt4l
