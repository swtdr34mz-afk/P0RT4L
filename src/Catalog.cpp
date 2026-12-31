#include "Catalog.h"

namespace p0rt4l
{
juce::String thisSystem()
{
   #if JUCE_WINDOWS
    return "windows";
   #elif JUCE_MAC
    return "mac";
   #else
    return "linux";
   #endif
}

int compareVersions (const juce::String& a, const juce::String& b)
{
    auto parts = [] (juce::String s)
    {
        s = s.trim().trimCharactersAtStart ("vV");
        juce::StringArray p;
        p.addTokens (s.upToFirstOccurrenceOf ("-", false, false), ".", {});
        return p;
    };
    auto pa = parts (a), pb = parts (b);
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
    {
        auto x = pa[i].getIntValue(), y = pb[i].getIntValue();
        if (x != y)
            return x > y ? 1 : -1;
    }
    return 0;
}

std::vector<ReleaseNote> PluginInfo::notesSince (const juce::String& installed) const
{
    std::vector<ReleaseNote> out;
    for (auto& r : releases)
        if (installed.isEmpty() || compareVersions (r.version, installed) > 0)
            out.push_back (r);
    return out;
}

FileRef PluginInfo::fileFor (const juce::String& system) const
{
    auto it = files.find (system);
    return it != files.end() ? it->second : FileRef {};
}

static FileRef readFile (const juce::var& v)
{
    return { v.getProperty ("name", {}).toString(), v.getProperty ("url", {}).toString() };
}

static std::map<juce::String, FileRef> readFiles (const juce::var& v)
{
    std::map<juce::String, FileRef> out;
    if (auto* o = v.getDynamicObject())
        for (auto& p : o->getProperties())
        {
            auto f = readFile (p.value);
            if (! f.isEmpty())
                out[p.name.toString()] = f;
        }
    return out;
}

bool Catalog::parse (const juce::String& json, juce::String& error)
{
    juce::var root;
    auto r = juce::JSON::parse (json, root);
    if (r.failed() || ! root.isObject())
    {
        error = "The plugin list could not be read (" + (r.failed() ? r.getErrorMessage() : juce::String ("not a list")) + ").";
        return false;
    }
    if ((int) root.getProperty ("format", 1) > 1)
    {
        error = "This plugin list is newer than this P0RT4L. Please get the new P0RT4L from the website.";
        return false;
    }

    auto hub = root.getProperty ("hub", {});
    hubVersion = hub.getProperty ("version", {}).toString();
    hubPage = hub.getProperty ("page", {}).toString();
    // (the Mac's is called "mac_self": a P0RT4L up to 3.2 that came with the .pkg closed itself while updating and never
    // came back, so the list must not offer those the file)
    auto hubFiles = readFiles (hub.getProperty ("files", {}));
    hubFile = hubFiles[thisSystem()];
    if (hubFiles.count (thisSystem() + "_self") > 0)
        hubFile = hubFiles[thisSystem() + "_self"];

    plugins.clear();
    auto readList = [this] (const juce::var& list, const juce::String& defaultKind)
    {
        if (auto* arr = list.getArray())
            for (auto& p : *arr)
            {
                PluginInfo info;
                info.id = p.getProperty ("id", {}).toString();
                if (info.id.isEmpty())
                    continue;
                info.name = p.getProperty ("name", info.id).toString();
                if (auto* w = p.getProperty ("was", {}).getArray())
                    for (auto& old : *w)
                        info.was.add (old.toString());
                info.description = p.getProperty ("description", {}).toString();
                info.image = p.getProperty ("image", {}).toString();
                info.version = p.getProperty ("version", {}).toString().trimCharactersAtStart ("vV");
                info.date = p.getProperty ("date", {}).toString();
                info.notes = p.getProperty ("notes", {}).toString();
                info.page = p.getProperty ("page", {}).toString();
                info.downloads = (int) p.getProperty ("downloads", 0);
                info.kind = p.getProperty ("kind", defaultKind).toString();
                info.category = p.getProperty ("category", "synth").toString().toLowerCase();
                info.collection = p.getProperty ("collection", {}).toString();
                info.subtitle = p.getProperty ("subtitle", {}).toString();
                info.openUrl = p.getProperty ("open", {}).toString();
                if (auto* tags = p.getProperty ("tags", {}).getArray())
                    for (auto& t : *tags)
                        info.tags.add (t.toString());
                info.files = readFiles (p.getProperty ("files", {}));
                if (auto* ups = p.getProperty ("updates", {}).getDynamicObject())
                    for (auto& u : ups->getProperties())
                    {
                        PluginInfo::SmallUpdate slim { readFile (u.value), u.value.getProperty ("needs", {}).toString().toLowerCase() };
                        if (! slim.file.isEmpty() && slim.needs.length() == 8 && slim.needs.containsOnly ("0123456789abcdef"))
                            info.updates[u.name.toString()] = slim;
                    }
                if (auto* rels = p.getProperty ("releases", {}).getArray())
                    for (auto& rl : *rels)
                        info.releases.push_back ({ rl.getProperty ("version", {}).toString().trimCharactersAtStart ("vV"),
                                                   rl.getProperty ("date", {}).toString(), rl.getProperty ("notes", {}).toString() });
                if (info.releases.empty() && info.version.isNotEmpty())   // (an older list: the newest release's notes)
                    info.releases.push_back ({ info.version, info.date, info.notes });
                plugins.push_back (std::move (info));
            }
    };
    readList (root.getProperty ("plugins", {}), "plugin");
    readList (root.getProperty ("tools", {}), "app");

    if (plugins.empty())
    {
        error = "The plugin list is empty.";
        return false;
    }
    return true;
}

const PluginInfo* Catalog::find (const juce::String& id) const
{
    for (auto& p : plugins)
        if (p.id.equalsIgnoreCase (id))
            return &p;
    return nullptr;
}

static juce::URL toUrl (const juce::String& s)
{
    if (juce::File::isAbsolutePath (s))
        return juce::URL (juce::File (s));
    return juce::URL (s);
}

bool fetch (const juce::String& url, juce::MemoryBlock& into, juce::String& error, int timeoutMs)
{
    into.reset();
    auto u = toUrl (url);
    if (u.isLocalFile())
    {
        if (u.getLocalFile().loadFileAsData (into))
            return true;
        error = "File not found: " + u.getLocalFile().getFullPathName();
        return false;
    }

    int status = 0;
    auto in = u.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                       .withConnectionTimeoutMs (timeoutMs)
                                       .withNumRedirectsToFollow (10)
                                       .withStatusCode (&status));
    if (in == nullptr)
    {
        error = "No connection (is the computer online?)";
        return false;
    }
    if (status >= 400)
    {
        error = "The server answered " + juce::String (status);
        return false;
    }
    in->readIntoMemoryBlock (into);
    if (into.isEmpty())
    {
        error = "Nothing came back from " + url;
        return false;
    }
    return true;
}
} // namespace p0rt4l
