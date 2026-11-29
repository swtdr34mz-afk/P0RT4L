#include "Installer.h"
#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

namespace p0rt4l
{
juce::String kindName (Kind k)
{
    switch (k)
    {
        case Kind::vst3: return "VST3";
        case Kind::au:   return "AU";
        case Kind::lv2:  return "LV2";
        case Kind::clap: return "CLAP";
        case Kind::app:  return "APPS";
    }
    return {};
}

static juce::String extensionOf (Kind k)
{
    switch (k)
    {
        case Kind::vst3: return ".vst3";
        case Kind::au:   return ".component";
        case Kind::lv2:  return ".lv2";
        case Kind::clap: return ".clap";
        case Kind::app:
           #if JUCE_MAC
            return ".app";
           #else
            return {};
           #endif
    }
    return {};
}

//======================================================================================================================
Places Places::defaults (const juce::File& home)
{
    Places p;
   #if JUCE_WINDOWS
    auto local = home == juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                     ? juce::File::getSpecialLocation (juce::File::windowsLocalAppData)
                     : home.getChildFile ("AppData/Local");
    p.vst3 = local.getChildFile ("Programs/Common/VST3");
    p.clap = local.getChildFile ("Programs/Common/CLAP");
    auto common = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files");
    p.alsoLook = { common.getChildFile ("VST3"), common.getChildFile ("CLAP") };
    p.apps = local.getChildFile ("Programs/SWTD AUDIO");
   #elif JUCE_MAC
    auto plugins = home.getChildFile ("Library/Audio/Plug-Ins");
    p.vst3 = plugins.getChildFile ("VST3");
    p.au = plugins.getChildFile ("Components");
    p.clap = plugins.getChildFile ("CLAP");
    p.alsoLook = { juce::File ("/Library/Audio/Plug-Ins/VST3"), juce::File ("/Library/Audio/Plug-Ins/Components"),
                   juce::File ("/Library/Audio/Plug-Ins/CLAP"), juce::File ("/Applications") };
    p.apps = home.getChildFile ("Applications");
   #else
    p.vst3 = home.getChildFile (".vst3");
    p.lv2 = home.getChildFile (".lv2");
    p.clap = home.getChildFile (".clap");
    p.alsoLook = { juce::File ("/usr/lib/vst3"), juce::File ("/usr/local/lib/vst3"), juce::File ("/usr/lib/lv2"),
                   juce::File ("/usr/local/lib/lv2"), juce::File ("/usr/lib/clap") };
    p.apps = home.getChildFile (".local/opt/swtd-audio");
    p.menuEntries = home.getChildFile (".local/share/applications");
   #endif
    return p;
}

juce::File Places::folderFor (Kind k) const
{
    switch (k)
    {
        case Kind::vst3: return vst3;
        case Kind::au:   return au;
        case Kind::lv2:  return lv2;
        case Kind::clap: return clap;
        case Kind::app:  return apps;
    }
    return {};
}

juce::Array<Kind> Places::kinds() const
{
    auto k = pluginKinds();
    if (apps != juce::File())
        k.add (Kind::app);
    return k;
}

juce::Array<Kind> Places::pluginKinds() const
{
    juce::Array<Kind> k;
    for (auto kind : { Kind::vst3, Kind::au, Kind::lv2, Kind::clap })
        if (folderFor (kind) != juce::File())
            k.add (kind);
    return k;
}

//======================================================================================================================
juce::String normalise (const juce::String& name)
{
    // letters and digits only, upper case, the umlauts as plain letters (FRANZB\u00c4R -> FRANZBAR)
    juce::String out;
    for (auto p = name.getCharPointer(); ! p.isEmpty();)
    {
        auto c = (juce::uint32) p.getAndAdvance();
        if (c == 0xc4 || c == 0xe4) c = 'A';
        else if (c == 0xd6 || c == 0xf6) c = 'O';
        else if (c == 0xdc || c == 0xfc) c = 'U';
        if (c >= 'a' && c <= 'z')
            c = c - 'a' + 'A';
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            out << (char) c;
    }
    return out;
}

// the names a plugin's bundles may have (PROBLEM 12, PROBLEM-12, PROBLEM 6 for PROBLEM-6-VST, FRANZBAER for FRANZBÄR)
static juce::StringArray namesOf (const PluginInfo& p)
{
    juce::StringArray n;
    auto addName = [&n] (const juce::String& s)
    {
        auto k = normalise (s);
        if (k.isNotEmpty())
            n.addIfNotAlreadyThere (k);
    };
    addName (p.name);
    addName (p.name.replace (juce::String::fromUTF8 ("\xc3\x84"), "AE").replace (juce::String::fromUTF8 ("\xc3\x96"), "OE")
                   .replace (juce::String::fromUTF8 ("\xc3\x9c"), "UE"));
    addName (p.id);
    auto id = normalise (p.id);
    if (id.endsWith ("VST") && id.length() > 3)
        addName (id.dropLastCharacters (3));
    return n;
}

// the text files in a bundle that say who made it and which version it is
static juce::String metaText (const juce::File& bundle)
{
    juce::String t;
    for (auto rel : { "Contents/Resources/moduleinfo.json", "Contents/moduleinfo.json", "Contents/Info.plist", "manifest.ttl" })
    {
        auto f = bundle.getChildFile (rel);
        if (f.existsAsFile() && f.getSize() < 2000000)
            t << f.loadFileAsString() << "\n";
    }
    if (bundle.isDirectory())   // the LV2's other .ttl files
        for (auto& f : bundle.findChildFiles (juce::File::findFiles, false, "*.ttl"))
            if (f.getSize() < 2000000)
                t << f.loadFileAsString() << "\n";
    return t;
}

bool isOurBundle (const juce::File& bundle)
{
    auto t = metaText (bundle);
    return t.containsIgnoreCase ("swtdr34mz") || t.containsIgnoreCase ("swtdaudio") || t.containsIgnoreCase ("SWTD AUDIO");
}

juce::String bundleVersion (const juce::File& bundle)
{
    auto t = metaText (bundle);
    // moduleinfo.json:  "Version": "1.0.1"        Info.plist:  <key>CFBundleShortVersionString</key> <string>1.0.1</string>
    auto i = t.indexOf ("\"Version\"");
    if (i >= 0)
    {
        auto rest = t.substring (i + 9).fromFirstOccurrenceOf ("\"", false, false);
        auto v = rest.upToFirstOccurrenceOf ("\"", false, false).trim();
        if (v.isNotEmpty() && v.length() < 24)
            return v;
    }
    i = t.indexOf ("CFBundleShortVersionString");
    if (i >= 0)
    {
        auto v = t.substring (i).fromFirstOccurrenceOf ("<string>", false, false).upToFirstOccurrenceOf ("</string>", false, false).trim();
        if (v.isNotEmpty() && v.length() < 24)
            return v;
    }
    return {};
}

//======================================================================================================================
Installer::Installer (const juce::File& dataFolder, const Places& p) : data (dataFolder), places (p)
{
    data.createDirectory();
    data.getChildFile ("downloads").deleteRecursively();
}

void Installer::setPlaces (const Places& p)
{
    const juce::ScopedLock sl (lock);
    places = p;
}

juce::var Installer::loadManifest() const
{
    auto v = juce::JSON::parse (getManifestFile());
    return v.isObject() ? v : juce::var (new juce::DynamicObject());
}

void Installer::saveManifest (const juce::var& v) const
{
    getManifestFile().replaceWithText (juce::JSON::toString (v));
}

juce::Array<juce::File> Installer::lookIn (Kind k) const
{
    juce::Array<juce::File> dirs;
    auto mine = places.folderFor (k);
    if (mine != juce::File())
        dirs.add (mine);
    auto ext = extensionOf (k);
    for (auto& d : places.alsoLook)
        if (d.getFileName().equalsIgnoreCase (ext.substring (1)) || (k == Kind::au && d.getFileName() == "Components")
            || (k == Kind::app && d.getFileName() == "Applications"))
            dirs.addIfNotAlreadyThere (d);
    return dirs;
}

Installed Installer::find (const PluginInfo& p) const
{
    const juce::ScopedLock sl (lock);
    Installed result;

    // what P0RT4L installed itself, if it is still there
    auto entry = loadManifest().getProperty (p.id, {});
    if (auto* paths = entry.getProperty ("paths", {}).getArray())
        for (auto& path : *paths)
            if (juce::File (path.toString()).exists())
                result.paths.addIfNotAlreadyThere (path.toString());
    if (result.any())
    {
        result.byHub = true;
        result.version = entry.getProperty ("version", {}).toString();
        auto launch = entry.getProperty ("launch", {}).toString();
        if (launch.isNotEmpty() && juce::File (launch).exists())
            result.launch = launch;
    }

    // and what is in the folders under one of its names - put there by hand, or by an older P0RT4L
    auto names = namesOf (p);
    for (auto k : places.kinds())
    {
        if (extensionOf (k).isEmpty() || (k == Kind::app && ! p.isTool()))
            continue;     // (programs are only found by name on the Mac, and only for the tools)
        for (auto& dir : lookIn (k))
            for (auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false, "*" + extensionOf (k)))
                if (names.contains (normalise (f.getFileNameWithoutExtension())) && ! result.paths.contains (f.getFullPathName())
                     && isOurBundle (f))
                {
                    result.paths.add (f.getFullPathName());
                    if (result.version.isEmpty())
                        result.version = bundleVersion (f);
                    if (k == Kind::app && result.launch.isEmpty())
                        result.launch = f.getFullPathName();
                }
    }
    return result;
}

//======================================================================================================================
static juce::Result runTool (const juce::StringArray& args, int timeoutMs = 180000)
{
    juce::ChildProcess cp;
    if (! cp.start (args, juce::ChildProcess::wantStdErr | juce::ChildProcess::wantStdOut))
        return juce::Result::fail ("Could not start " + args[0]);
    auto out = cp.readAllProcessOutput();
    if (! cp.waitForProcessToFinish (timeoutMs))
    {
        cp.kill();
        return juce::Result::fail (args[0] + " took too long");
    }
    if (cp.getExitCode() != 0)
        return juce::Result::fail (args[0] + ": " + out.trim().getLastCharacters (300));
    return juce::Result::ok();
}

static juce::Result download (const juce::String& url, const juce::File& to, const Progress& progress)
{
    if (juce::File::isAbsolutePath (url) || url.startsWith ("file:"))
    {
        auto src = juce::File::isAbsolutePath (url) ? juce::File (url) : juce::URL (url).getLocalFile();
        return src.copyFileTo (to) ? juce::Result::ok() : juce::Result::fail ("File not found: " + src.getFullPathName());
    }

    int status = 0;
    auto in = juce::URL (url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                     .withConnectionTimeoutMs (20000)
                                                     .withNumRedirectsToFollow (10)
                                                     .withStatusCode (&status));
    if (in == nullptr)
        return juce::Result::fail ("No connection (is the computer online?)");
    if (status >= 400)
        return juce::Result::fail ("The download is not there (the server answered " + juce::String (status) + ")");

    to.deleteFile();
    juce::FileOutputStream out (to);
    if (! out.openedOk())
        return juce::Result::fail ("Could not write " + to.getFullPathName());

    auto total = in->getTotalLength();
    juce::int64 got = 0;
    juce::HeapBlock<char> buffer (65536);
    for (;;)
    {
        auto n = in->read (buffer, 65536);
        if (n <= 0)
            break;
        if (! out.write (buffer, (size_t) n))
            return juce::Result::fail ("The disk is full?");
        got += n;
        auto mb = juce::String ((double) got / 1048576.0, 1) + " MB";
        if (! progress (total > 0 ? 0.8 * (double) got / (double) total : -1.0,
                        "Downloading " + (total > 0 ? mb + " / " + juce::String ((double) total / 1048576.0, 1) + " MB" : mb)))
            return juce::Result::fail ("Stopped");
    }
    out.flush();
    if (got == 0 || (total > 0 && got < total))
        return juce::Result::fail ("The download broke off. Please try again.");
    return juce::Result::ok();
}

static juce::Result extract (const juce::File& archive, const juce::File& into)
{
    into.createDirectory();
    auto name = archive.getFileName().toLowerCase();
    if (name.endsWith (".tar.gz") || name.endsWith (".tgz"))
        return runTool ({ "tar", "-xzf", archive.getFullPathName(), "-C", into.getFullPathName() });
    if (name.endsWith (".zip"))
    {
       #if JUCE_MAC
        // ditto keeps what the Mac needs (the bundles' signatures, links and rights)
        return runTool ({ "/usr/bin/ditto", "-x", "-k", archive.getFullPathName(), into.getFullPathName() });
       #else
        juce::ZipFile zip (archive);
        if (zip.getNumEntries() == 0)
            return juce::Result::fail ("The download is not a zip that can be opened.");
        return zip.uncompressTo (into, true);
       #endif
    }
    return juce::Result::fail ("Unknown kind of download: " + archive.getFileName());
}

// the plugin bundles in what came out of the archive (not looking inside a bundle; the Mac's __MACOSX left out)
static void findBundles (const juce::File& dir, const juce::Array<Kind>& kinds, juce::Array<std::pair<Kind, juce::File>>& found, int depth = 0)
{
    if (depth > 6)
        return;
    for (auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false))
    {
        if (f.getFileName().startsWith ("__MACOSX") || f.getFileName().startsWith ("."))
            continue;
        bool isBundle = false;
        for (auto k : kinds)
            if (extensionOf (k).isNotEmpty() && f.getFileName().endsWithIgnoreCase (extensionOf (k)))
            {
                found.add ({ k, f });
                isBundle = true;
                break;
            }
        if (! isBundle && f.isDirectory())
            findBundles (f, kinds, found, depth + 1);
    }
}

static bool moveOrCopy (const juce::File& from, const juce::File& to)
{
    if (from.moveFileTo (to))
        return true;
    if (from.isDirectory() ? from.copyDirectoryTo (to) : from.copyFileTo (to))
    {
        from.deleteRecursively();
        return true;
    }
    return false;
}

static bool canWriteIn (const juce::File& dir)
{
    if (! dir.isDirectory())
        return false;
    auto probe = dir.getNonexistentChildFile (".p0rt4l-probe", "");
    if (! probe.create())
        return false;
    probe.deleteFile();
    return true;
}

// a tool's program in what came out of the archive: Windows its .exe, Linux an executable file (the one named like the
// tool first); not inside the plugins' bundles (they are gone by then)
static juce::File findProgram (const juce::File& dir, const juce::String& name)
{
    juce::Array<juce::File> found;
    for (auto& f : dir.findChildFiles (juce::File::findFiles, true))
    {
        if (f.getFullPathName().contains ("__MACOSX"))
            continue;
       #if JUCE_WINDOWS
        if (f.hasFileExtension (".exe"))
            found.add (f);
       #else
        auto ext = f.getFileExtension().toLowerCase();
        if (ext.isNotEmpty() && ext != ".x86_64" && ext != ".bin")
            continue;     // (README.md, .so, .png ...: not the program)
        if (::access (f.getFullPathName().toRawUTF8(), X_OK) == 0 || normalise (f.getFileNameWithoutExtension()) == normalise (name))
            found.add (f);
       #endif
    }
    for (auto& f : found)
        if (normalise (f.getFileNameWithoutExtension()) == normalise (name))
            return f;
    return found.isEmpty() ? juce::File() : found[0];
}

static juce::String inUseHint()
{
    return " Is a DAW open that uses it? Close it and try again.";
}

juce::Result Installer::install (const PluginInfo& p, const Progress& progress)
{
    auto file = p.fileFor (thisSystem());
    if (file.isEmpty())
        return juce::Result::fail (p.name + " has no download for this system yet.");

    Places pl;
    {
        const juce::ScopedLock sl (lock);
        pl = places;
    }
    auto before = find (p);

    // a copy in a system folder that P0RT4L may not change: say so first, or the DAW would see two
    for (auto& path : before.paths)
    {
        juce::File f (path);
        bool inMine = false;
        for (auto k : pl.kinds())
            if (f.getParentDirectory() == pl.folderFor (k))
                inMine = true;
        if (! inMine && ! canWriteIn (f.getParentDirectory()))
            return juce::Result::fail (p.name + " is also installed in " + f.getParentDirectory().getFullPathName()
                                       + ", where P0RT4L may not change anything. Delete it there once, then try again.");
    }

    auto work = data.getChildFile ("downloads").getChildFile (juce::File::createLegalFileName (p.id));
    work.deleteRecursively();
    work.createDirectory();
    struct Cleanup { juce::File f; ~Cleanup() { f.deleteRecursively(); } } cleanup { work };

    auto archive = work.getChildFile (juce::File::createLegalFileName (file.name.isNotEmpty() ? file.name
                                                                                              : juce::URL (file.url).getFileName()));
    if (! progress (0.0, "Downloading"))
        return juce::Result::fail ("Stopped");
    auto r = download (file.url, archive, progress);
    if (r.failed())
        return r;

    if (! progress (0.85, "Unpacking"))
        return juce::Result::fail ("Stopped");
    auto unpacked = work.getChildFile ("x");
    r = extract (archive, unpacked);
    if (r.failed())
        return juce::Result::fail ("Could not unpack the download: " + r.getErrorMessage());

    // the plugins' bundles (and on the Mac a tool's .app); a plugin's own standalone app is left out
    juce::Array<std::pair<Kind, juce::File>> bundles;
    findBundles (unpacked, p.isTool() ? pl.kinds() : pl.pluginKinds(), bundles);
    if (bundles.isEmpty() && ! p.isTool())
        return juce::Result::fail ("There is no plugin for this system in the download.");

    if (! progress (0.92, "Installing"))
        return juce::Result::fail ("Stopped");

    juce::StringArray installed;
    bool newAu = false;
    for (auto& [kind, bundle] : bundles)
    {
        auto dest = pl.folderFor (kind);
        if (! dest.createDirectory() || ! canWriteIn (dest))
            return juce::Result::fail ("P0RT4L may not write into " + dest.getFullPathName() + ". Choose another folder under FOLDERS.");
        auto target = dest.getChildFile (bundle.getFileName());
        if (target.exists() && ! target.deleteRecursively())
            return juce::Result::fail ("The old " + target.getFileName() + " could not be replaced." + inUseHint());
        if (! moveOrCopy (bundle, target))
            return juce::Result::fail ("Could not put " + target.getFileName() + " into " + dest.getFullPathName() + ".");
       #if JUCE_MAC
        runTool ({ "/usr/bin/xattr", "-dr", "com.apple.quarantine", target.getFullPathName() });
        newAu = newAu || kind == Kind::au;
       #endif
        installed.add (target.getFullPathName());
    }
    // a tool's program on Windows and Linux: its folder (what is left of the download's folder once the plugins are
    // out) goes into the programs folder; on Linux with an entry in the applications menu
    juce::String launch;
   #if JUCE_MAC
    for (auto& [kind, bundle] : bundles)
        if (kind == Kind::app && launch.isEmpty())
            launch = pl.apps.getChildFile (bundle.getFileName()).getFullPathName();
   #else
    if (p.isTool())
    {
        auto program = findProgram (unpacked, p.name);
        if (program.existsAsFile())
        {
            auto dest = pl.apps;
            if (! dest.createDirectory() || ! canWriteIn (dest))
                return juce::Result::fail ("P0RT4L may not write into " + dest.getFullPathName() + ". Choose another folder under FOLDERS.");
            auto target = dest.getChildFile (juce::File::createLegalFileName (p.name));
            if (target.exists() && ! target.deleteRecursively())
                return juce::Result::fail ("The old " + p.name + " could not be replaced. Is it still open? Close it and try again.");
            auto from = program.getParentDirectory();
            bool ok = from == unpacked ? (target.createDirectory() && [&]
                                         {
                                             for (auto& c : from.findChildFiles (juce::File::findFilesAndDirectories, false))
                                                 if (! moveOrCopy (c, target.getChildFile (c.getFileName())))
                                                     return false;
                                             return true;
                                         }())
                                       : moveOrCopy (from, target);
            if (! ok)
                return juce::Result::fail ("Could not put " + p.name + " into " + dest.getFullPathName() + ".");
            auto exe = target.getChildFile (program.getFileName());
            installed.add (target.getFullPathName());
            launch = exe.getFullPathName();
           #if JUCE_LINUX || JUCE_BSD
            exe.setExecutePermission (true);
            if (pl.menuEntries != juce::File() && pl.menuEntries.createDirectory())
            {
                auto icons = target.findChildFiles (juce::File::findFiles, true, "*.png");
                auto entry = pl.menuEntries.getChildFile ("swtd-" + juce::File::createLegalFileName (p.id).toLowerCase() + ".desktop");
                entry.replaceWithText ("[Desktop Entry]\nType=Application\nName=" + p.name + "\nComment=" + p.subtitle
                                       + "\nExec=\"" + exe.getFullPathName() + "\"\n"
                                       + (icons.isEmpty() ? juce::String() : "Icon=" + icons[0].getFullPathName() + "\n")
                                       + "Categories=AudioVideo;Audio;\nTerminal=false\n");
                installed.add (entry.getFullPathName());
            }
           #endif
        }
    }
   #endif
    if (installed.isEmpty())
        return juce::Result::fail ("There is nothing for this system in the download.");

   #if JUCE_MAC
    if (newAu)   // so Logic and GarageBand see the new AU right away
        runTool ({ "/usr/bin/killall", "-9", "AudioComponentRegistrar" });
   #endif
    juce::ignoreUnused (newAu);

    // what was there before and is not part of the new one (a bundle that got a new name): out
    for (auto& old : before.paths)
        if (! installed.contains (old))
            juce::File (old).deleteRecursively();

    {
        const juce::ScopedLock sl (lock);
        auto m = loadManifest();
        auto* e = new juce::DynamicObject();
        e->setProperty ("version", p.version);
        e->setProperty ("file", file.name);
        e->setProperty ("installed", juce::Time::getCurrentTime().toISO8601 (true));
        juce::Array<juce::var> paths;
        for (auto& s : installed)
            paths.add (s);
        e->setProperty ("paths", paths);
        if (launch.isNotEmpty())
            e->setProperty ("launch", launch);
        m.getDynamicObject()->setProperty (p.id, juce::var (e));
        saveManifest (m);
    }
    progress (1.0, "Installed");
    return juce::Result::ok();
}

juce::Result Installer::remove (const PluginInfo& p)
{
    auto found = find (p);
    juce::StringArray stuck;
    for (auto& path : found.paths)
    {
        juce::File f (path);
        if (f.exists() && ! f.deleteRecursively())
            stuck.add (f.getFullPathName());
    }
    {
        const juce::ScopedLock sl (lock);
        auto m = loadManifest();
        m.getDynamicObject()->removeProperty (p.id);
        saveManifest (m);
    }
    if (! stuck.isEmpty())
    {
        auto folder = juce::File (stuck[0]).getParentDirectory();
        if (! canWriteIn (folder))
            return juce::Result::fail ("P0RT4L may not change " + folder.getFullPathName() + ". Delete "
                                       + juce::File (stuck[0]).getFileName() + " there by hand.");
        return juce::Result::fail ("Could not delete " + stuck.joinIntoString (", ") + "." + inUseHint());
    }
    return juce::Result::ok();
}
} // namespace p0rt4l
