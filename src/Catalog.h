// The list of plugins: hub.json on the website (written there by tools/hub_catalog.py from the cards and the
// newest releases). Read once at the start and again with REFRESH.
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <vector>

namespace p0rt4l
{
// the one download of a plugin for one system
struct FileRef
{
    juce::String name, url;
    bool isEmpty() const { return url.isEmpty(); }
};

// one release's notes (what is new in it)
struct ReleaseNote
{
    juce::String version, date, notes;
};

struct PluginInfo
{
    juce::String id;            // the repo name, e.g. PROBLEM-12 (also the key in installed.json)
    juce::StringArray was;      // the names it had before (a renamed plugin: what is installed under them is its own)
    juce::String name;          // as on the card, e.g. PROBLEM 12
    juce::String description;
    juce::String image;         // URL of the panel picture
    juce::String version;       // the newest release, without the v ("1.0.1"); empty: no release yet
    juce::String date;
    juce::String notes;         // the newest release's notes
    std::vector<ReleaseNote> releases;   // the last releases' notes, newest first (at least the newest)

    // the notes of the releases newer than `installed` (all of them when it is empty), newest first
    std::vector<ReleaseNote> notesSince (const juce::String& installed) const;
    juce::String page;          // the GitHub page
    int downloads = 0;          // all downloads of all its releases (MPC files not counted)
    juce::String category = "synth";   // (the plugins) "synth", "drum" or "fx" - the sections SYNTHS, DRUMS, FX
    juce::String kind = "plugin";  // "plugin" (a synth or drum machine), "app" (an SWTD AUDIO tool), "web" (runs in the browser)
    juce::String collection;    // (effects that belong together, e.g. "D4WN COLLECTION") its name: one button installs them all
    juce::String subtitle;      // (the tools) one line under the name
    juce::String openUrl;       // (web) the page to open
    bool isTool() const { return kind != "plugin"; }
    bool isWeb() const { return kind == "web"; }
    juce::StringArray tags;
    std::map<juce::String, FileRef> files;   // "windows" / "mac" / "linux"
    // (a program with a big data file, e.g. D4WN's dance clips) the same download without that file, for a computer that
    // has it already. needs: the first 8 digits of the file's SHA-256; it is called <something>-<needs>.pack
    struct SmallUpdate { FileRef file; juce::String needs; };
    std::map<juce::String, SmallUpdate> updates;

    FileRef fileFor (const juce::String& system) const;
};

struct Catalog
{
    juce::String hubVersion, hubPage;
    FileRef hubFile;
    std::vector<PluginInfo> plugins;   // the plugins first, then the SWTD AUDIO tools (kind app / web)

    static constexpr const char* defaultUrl = "https://swtdr34mz-afk.github.io/hub.json";

    // reads hub.json's text; false (and why) when it is not a list P0RT4L can read
    bool parse (const juce::String& json, juce::String& error);
    const PluginInfo* find (const juce::String& id) const;
};

// "windows", "mac" or "linux": the key of this computer's files in hub.json
juce::String thisSystem();

// 1 when a is newer than b, -1 when older, 0 the same ("1.10.0" > "1.9.2"; a leading v is ignored)
int compareVersions (const juce::String& a, const juce::String& b);

// a whole download (a web address or file://) into memory - for hub.json and the pictures
bool fetch (const juce::String& url, juce::MemoryBlock& into, juce::String& error, int timeoutMs = 20000);
} // namespace p0rt4l
