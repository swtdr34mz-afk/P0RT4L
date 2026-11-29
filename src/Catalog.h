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

struct PluginInfo
{
    juce::String id;            // the repo name, e.g. PROBLEM-12 (also the key in installed.json)
    juce::String name;          // as on the card, e.g. PROBLEM 12
    juce::String description;
    juce::String image;         // URL of the panel picture
    juce::String version;       // the newest release, without the v ("1.0.1"); empty: no release yet
    juce::String date;
    juce::String notes;         // the newest release's notes
    juce::String page;          // the GitHub page
    int downloads = 0;          // all downloads of all its releases (MPC files not counted)
    juce::StringArray tags;
    std::map<juce::String, FileRef> files;   // "windows" / "mac" / "linux"

    FileRef fileFor (const juce::String& system) const;
};

struct Catalog
{
    juce::String hubVersion, hubPage;
    FileRef hubFile;
    std::vector<PluginInfo> plugins;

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
