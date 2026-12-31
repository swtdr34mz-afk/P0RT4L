#include "Installer.h"
#include <juce_cryptography/juce_cryptography.h>
#if ! JUCE_WINDOWS
 #include <unistd.h>
 #include <sys/stat.h>
#endif
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shellapi.h>
#else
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

// one bundle can come in under two spellings: the manifest has it as P0RT4L wrote it, the folder scan as the disk
// spells it (Windows and the Mac ignore upper/lower case: ...\VST3\SWTDR34MZ vs ...\vst3\swtdr34mz), or via a linked
// folder. Compared as strings they looked like two copies, and the tidy-up deleted the one that was kept (1.7.0-1.8.3).
static bool sameFile (const juce::File& a, const juce::File& b)
{
    if (a == b)
        return true;
   #if JUCE_WINDOWS
    return a.getFullPathName().equalsIgnoreCase (b.getFullPathName());
   #else
    struct stat sa, sb;
    if (stat (a.getFullPathName().toRawUTF8(), &sa) == 0 && stat (b.getFullPathName().toRawUTF8(), &sb) == 0)
        return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
    return false;
   #endif
}

static bool hasFile (const juce::StringArray& paths, const juce::File& f)
{
    for (auto& p : paths)
        if (sameFile (juce::File (p), f))
            return true;
    return false;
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

Kind kindOfPath (const juce::String& path)
{
    for (auto k : { Kind::vst3, Kind::au, Kind::lv2, Kind::clap })
        if (path.endsWithIgnoreCase (extensionOf (k)))
            return k;
    return Kind::app;
}

juce::Array<Kind> formatsFrom (const juce::String& s)
{
    juce::Array<Kind> out;
    for (auto& t : juce::StringArray::fromTokens (s, ",", ""))
        for (auto k : { Kind::vst3, Kind::au, Kind::lv2, Kind::clap })
            if (t.trim().equalsIgnoreCase (kindName (k)))
                out.addIfNotAlreadyThere (k);
    return out;
}

juce::String formatsText (const juce::Array<Kind>& ks)
{
    juce::StringArray s;
    for (auto k : ks)
        s.add (kindName (k));
    return s.joinIntoString (",");
}

//======================================================================================================================
Places Places::defaults (const juce::File& home)
{
    Places p;
   #if JUCE_WINDOWS
    // the plugins: where every DAW looks, C:\Program Files\Common Files\VST3 (P0RT4L asks Windows for the rights to
    // write there, once per install); the user's own VST3 folder only looked at (P0RT4L 1.0 and 1.1 installed there,
    // an update moves the plugin over). A made-up home (the tests): everything in it.
    auto realHome = home == juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    auto local = realHome ? juce::File::getSpecialLocation (juce::File::windowsLocalAppData) : home.getChildFile ("AppData/Local");
    auto common = realHome ? juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files")
                           : home.getChildFile ("Program Files/Common Files");
    p.vst3 = common.getChildFile ("VST3");
    p.clap = common.getChildFile ("CLAP");
    p.alsoLook = { local.getChildFile ("Programs/Common/VST3"), local.getChildFile ("Programs/Common/CLAP") };
    p.moveFrom = p.alsoLook;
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
    p.useOwnFolders();
    return p;
}

void Places::useOwnFolders()
{
    for (auto* f : { &vst3, &clap })
    {
        if (*f == juce::File())
            continue;
        if (oldOwnFolder != nullptr && f->getFileName().equalsIgnoreCase (oldOwnFolder))
            *f = f->getParentDirectory();      // (a folder chosen under an older P0RT4L: the old own folder)
        auto base = f->getFileName() == ownFolder ? f->getParentDirectory() : *f;
        if (f->getFileName() != ownFolder)
        {
            *f = base.getChildFile (ownFolder);
            moveFrom.addIfNotAlreadyThere (base);
            alsoLook.addIfNotAlreadyThere (base);
        }
        if (oldOwnFolder != nullptr)
        {
            moveFrom.addIfNotAlreadyThere (base.getChildFile (oldOwnFolder));
            alsoLook.addIfNotAlreadyThere (base.getChildFile (oldOwnFolder));
        }
    }
}

juce::File Places::systemFolderFor (Kind k)
{
   #if JUCE_MAC
    switch (k)
    {
        case Kind::vst3: return juce::File ("/Library/Audio/Plug-Ins/VST3");
        case Kind::au:   return juce::File ("/Library/Audio/Plug-Ins/Components");
        case Kind::clap: return juce::File ("/Library/Audio/Plug-Ins/CLAP");
        default:         return {};
    }
   #elif JUCE_LINUX
    switch (k)
    {
        case Kind::vst3: return juce::File ("/usr/local/lib/vst3");
        case Kind::lv2:  return juce::File ("/usr/local/lib/lv2");
        case Kind::clap: return juce::File ("/usr/local/lib/clap");
        default:         return {};
    }
   #else
    juce::ignoreUnused (k);
    return {};
   #endif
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

juce::String Places::categoryFolder (const PluginInfo& p)
{
    if (p.isTool())
        return "TOOLS";
    if (p.category == "drum" || p.category == "drums")
        return "DRUMS";
    if (p.category == "fx")
        return "FX";
    if (p.category == "instrument" || p.category == "instruments")
        return "INSTRUMENTS";
    return "SYNTHS";
}

juce::File Places::targetFor (Kind k, const PluginInfo& p) const
{
    auto dir = folderFor (k);
    if (k == Kind::vst3 && dir != juce::File())
        return dir.getChildFile (categoryFolder (p));
    return dir;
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
    // the names a plugin had before it was renamed: their bundles are found as its own, so an update takes them out
    // (else the DAW keeps the old AU/VST3 next to the new one, and an old AU name opens the new plugin)
    static const std::pair<const char*, const char*> former[] = {
        { "F1VE", "FAKE5" },          { "F1VE", "FAKE 5" },        { "SCH1T", "GALA SH-1T" },
        { "JEIN", "JD-NEIN" },        { "YR-1998", "JP8888" },     { "YR-1998", "ACHTACHT" },
        { "SUEDPOL-1A", "NIQUE D0" }, { "PIPAPO", "PEEK" },        { "DURST", "HYDRATE" },
        { "HERRIN", "ULIS-DMNA" },    { "PROBLEM 6", "PROPHET 67" }, { "PROBLEM 6", "PROPHETIC 6" },
        { "KONSEQUENT 73", "KONSEQUENT 37" }, { "OASE", "DROMEDAR" }, { "SOLARIUM-23A", "SOLARIS-23" },
        { "CRUISE", "ARIA" } };
    for (auto& old : p.was)       // (and the old names the list gives)
        addName (old);
    auto name = normalise (p.name);
    for (auto& [now, before] : former)
    {
        auto k = normalise (now);
        if (k == name || k == id || (k == "SUEDPOL1A" && name == "SUDPOL1A"))
            addName (before);
    }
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

void Installer::adoptRenamed (const std::vector<PluginInfo>& plugins)
{
    const juce::ScopedLock sl (lock);
    auto m = loadManifest();
    auto* o = m.getDynamicObject();
    bool changed = false;
    for (auto& p : plugins)
        for (auto& old : p.was)
            if (o != nullptr && ! o->hasProperty (p.id) && o->hasProperty (old))
            {
                auto entry = o->getProperty (old);     /* (a copy: adding p.id can move the list, and with it a reference -
                                                           P0RT4L 2.8 crashed at the start on a Mac with a renamed plugin) */
                o->setProperty (p.id, entry);
                o->removeProperty (old);
                changed = true;
            }
    if (changed)
        saveManifest (m);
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
        if (d.getFileName().trimCharactersAtStart (".").equalsIgnoreCase (ext.substring (1)) || (k == Kind::au && d.getFileName() == "Components")
            || (k == Kind::app && d.getFileName() == "Applications"))
            dirs.addIfNotAlreadyThere (d);
    return dirs;
}

// the bundles in a plugin folder - also one or two folders deeper: the Windows zips hold a folder
// (PROBLEM12-Windows\PROBLEM 12.vst3), and whoever drags that whole folder into VST3 has the plugin one level down.
// The DAW finds it there, so P0RT4L does too. (Not into the bundles themselves.)
static juce::Array<juce::File> bundlesIn (const juce::File& dir, const juce::String& ext, int depth = 0)
{
    juce::Array<juce::File> found;
    for (auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false))
    {
        if (f.getFileName().endsWithIgnoreCase (ext))
            found.add (f);
        else if (depth < 2 && f.isDirectory() && ! f.isSymbolicLink())
            found.addArray (bundlesIn (f, ext, depth + 1));
    }
    return found;
}

juce::Array<juce::File> Installer::bundlesOf (const juce::File& dir, const juce::String& ext) const
{
    if (batching == 0)
        return bundlesIn (dir, ext);
    auto key = dir.getFullPathName() + "|" + ext.toLowerCase();
    auto it = scanned.find (key);
    if (it == scanned.end())
        it = scanned.emplace (key, bundlesIn (dir, ext)).first;
    return it->second;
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
                if (! hasFile (result.paths, juce::File (path.toString())))
                    result.paths.add (path.toString());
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
            for (auto& f : bundlesOf (dir, extensionOf (k)))
                if (names.contains (normalise (f.getFileNameWithoutExtension())) && ! hasFile (result.paths, f)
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
juce::Result runTool (const juce::StringArray& args, int timeoutMs)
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

juce::Result download (const juce::String& url, const juce::File& to, const Progress& progress)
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

juce::Result extract (const juce::File& archive, const juce::File& into)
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

bool moveOrCopy (const juce::File& from, const juce::File& to)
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

bool canWriteIn (const juce::File& dir)
{
    if (! dir.isDirectory())
        return false;
    auto probe = dir.getNonexistentChildFile (".p0rt4l-probe", "");
    if (! probe.create())
        return false;
    probe.deleteFile();
    return true;
}

bool mayReplace (const juce::File& app)
{
   #if JUCE_MAC
    return ! app.isDirectory() || ::access (app.getFullPathName().toRawUTF8(), W_OK) == 0;   // (renaming a folder needs the right to write in it)
   #else
    juce::ignoreUnused (app);
    return true;
   #endif
}

#if ! JUCE_MAC
juce::Result takeOver (const juce::File&) { return juce::Result::ok(); }
#endif

#if JUCE_WINDOWS
// Windows: what P0RT4L may not do itself (write into C:\Program Files) it asks Windows to do with admin rights -
// P0RT4L starts itself once more "as administrator" (the Windows question) with --elevated-copy / --elevated-delete
bool runElevated (const juce::StringArray& args)
{
    auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    juce::String params;
    for (auto& a : args)
        params << a.quoted() << " ";
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = exe.toWideCharPointer();
    sei.lpParameters = params.toWideCharPointer();
    sei.nShow = SW_HIDE;
    if (! ShellExecuteExW (&sei) || sei.hProcess == nullptr)
        return false;     // (the question was answered with No)
    WaitForSingleObject (sei.hProcess, 300000);
    DWORD code = 1;
    GetExitCodeProcess (sei.hProcess, &code);
    CloseHandle (sei.hProcess);
    return code == 0;
}
#endif

#if JUCE_WINDOWS
// asks Windows once to make the folder writable for this user (P0RT4L started "as administrator" with --elevated-grant)
static bool grantFolder (const juce::File& dir)
{
    static juce::StringArray asked;      // (once a run per folder: a No is not asked again and again)
    if (asked.contains (dir.getFullPathName()))
        return false;
    asked.add (dir.getFullPathName());
    auto user = juce::SystemStats::getEnvironmentVariable ("USERDOMAIN", {});
    user = (user.isNotEmpty() ? user + "\\" : juce::String()) + juce::SystemStats::getLogonName();
    return runElevated ({ "--elevated-grant", dir.getFullPathName(), user }) && canWriteIn (dir);
}
#endif

#if JUCE_MAC
static juce::String shQuote (const juce::String& t) { return "'" + t.replace ("'", "'\\''") + "'"; }
static juce::String asLit (const juce::String& t) { return "\"" + t.replace ("\\", "\\\\").replace ("\"", "\\\"") + "\""; }

// Mac: a folder for all users (inside /Library/Audio/Plug-Ins) made writable for this user ONCE, with the password
// window - an access rule (ACL) for this user only, so installs and updates after that need no password:
//   our own folder (VST3/SWTDR34MZ, CLAP/SWTDR34MZ) and all in it: every right, passed on to what comes in later
//   a shared folder (Components): only adding there, every right on what is added later and on our own bundles already
//   in it - the other makers' plugins stay untouched
static bool grantFolder (const juce::File& dir)
{
    static juce::StringArray asked;      // (once a run per folder: a Cancel is not asked again and again)
    if (asked.contains (dir.getFullPathName()) || ! dir.isAChildOf (juce::File ("/Library/Audio/Plug-Ins")))
        return false;
    asked.add (dir.getFullPathName());
    auto user = juce::SystemStats::getLogonName();
    if (user.isEmpty() || user.containsAnyOf (" :,\"'\\"))
        return false;
    auto ace = [&] (const juce::String& rights) { return shQuote ("user:" + user + " allow " + rights); };
    const juce::String dirAll  = "list,search,add_file,add_subdirectory,delete_child,delete,readattr,writeattr,readextattr,writeextattr,readsecurity";
    const juce::String fileAll = "read,write,append,execute,delete,readattr,writeattr,readextattr,writeextattr,readsecurity";
    const juce::String inherit = ",file_inherit,directory_inherit";
    auto tree = [&] (const juce::File& t)
    {
        auto q = shQuote (t.getFullPathName());
        return "/usr/bin/find " + q + " -type d -exec /bin/chmod +a " + ace (dirAll + inherit) + " {} + && /usr/bin/find "
               + q + " -type f -exec /bin/chmod +a " + ace (fileAll) + " {} +";
    };
    auto d = shQuote (dir.getFullPathName());
    juce::String cmd = "/bin/mkdir -p " + d;
    if (dir.getFileName() == Places::ownFolder)
        cmd << " && " << tree (dir);
    else
    {
        cmd << " && /bin/chmod +a " << ace ("list,search,add_file,add_subdirectory") << " " << d
            << " && /bin/chmod +a " << ace (dirAll + inherit + ",only_inherit") << " " << d;
        for (auto& b : dir.findChildFiles (juce::File::findDirectories, false))
            if (! b.isSymbolicLink() && isOurBundle (b))
                cmd << " && " << tree (b);
    }
    auto script = "do shell script " + asLit (cmd) + " with prompt "
                + asLit ("P0RT4L asks once for the plugin folders for all users. After this, installs and updates need no password.")
                + " with administrator privileges";
    return runTool ({ "/usr/bin/osascript", "-e", script }, 300000).wasOk() && canWriteIn (dir);
}

juce::Result takeOver (const juce::File& app)
{
    auto q = shQuote (app.getFullPathName());
    auto script = "do shell script " + asLit ("/usr/sbin/chown -R " + juce::String ((int) ::getuid()) + " " + q + " && /bin/chmod -R u+rwX " + q)
                + " with prompt " + asLit ("P0RT4L asks once so that it can update itself. After this, updates need no password.")
                + " with administrator privileges";
    auto r = runTool ({ "/usr/bin/osascript", "-e", script }, 300000);
    if (r.wasOk() && ! mayReplace (app))
        return juce::Result::fail ("the Mac did not allow it");
    return r.wasOk() ? r : juce::Result::fail (r.getErrorMessage().contains ("-128") ? "the password window was cancelled" : r.getErrorMessage());
}

// Mac: a bundle that was MOVED into a shared folder (Components) kept the rights it had in the download folder, so it
// lacks the "may be deleted" right the folder hands on to what is copied in - and the next update could not replace
// it. It belongs to this user, so this user may add that right to it (no password).
static bool allowDelete (const juce::File& f)
{
    auto user = juce::SystemStats::getLogonName();
    if (user.isEmpty() || ! f.exists())
        return false;
    return runTool ({ "/bin/chmod", "+a", "user:" + user + " allow delete", f.getFullPathName() }, 20000).wasOk();
}
#endif

bool askForWriteRights (const juce::File& dir)
{
   #if JUCE_WINDOWS
    return grantFolder (dir);
   #else
    juce::ignoreUnused (dir);
    return false;
   #endif
}

#if JUCE_WINDOWS
static const char* deniedHint()
{
    return " Windows did not give P0RT4L the rights to write there (the question answered with No?). Try again, or choose"
           " another folder under FOLDERS.";
}
#endif

// (Mac, Linux) P0RT4L may delete the whole bundle itself: every folder in it is writable for us. A bundle a .pkg put
// there "for all users" belongs to the system, even in a folder an administrator may write into
// (/Library/Audio/Plug-Ins/Components): deleting it plainly would only half empty it
static bool canDeleteTree (const juce::File& f)
{
   #if JUCE_WINDOWS
    juce::ignoreUnused (f);
    return true;
   #else
    if (! f.isDirectory() || f.isSymbolicLink())
        return true;
    if (::access (f.getFullPathName().toRawUTF8(), W_OK) != 0)
        return false;
    for (auto& d : f.findChildFiles (juce::File::findDirectories, true))
        if (! d.isSymbolicLink() && ::access (d.getFullPathName().toRawUTF8(), W_OK) != 0)
            return false;
    return true;
   #endif
}

static bool mayDelete (const juce::File& f)
{
    return canWriteIn (f.getParentDirectory()) && canDeleteTree (f);
}

// puts a bundle in place of target - in a folder P0RT4L may not write into: with admin rights (Windows: UAC, Mac: the
// password window, Linux: pkexec)
static juce::Result placeBundle (const juce::File& bundle, const juce::File& target)
{
    auto dest = target.getParentDirectory();
    dest.createDirectory();
    bool asAdmin = false;     // (Mac: the old one could not be deleted as this user - the password window replaces it)
    if (canWriteIn (dest) && (! target.exists() || canDeleteTree (target)))
    {
        bool cleared = ! target.exists() || target.deleteRecursively();
       #if JUCE_MAC
        if (! cleared)
            cleared = allowDelete (target) && target.deleteRecursively();
        asAdmin = ! cleared;
       #endif
        if (! cleared && ! asAdmin)
            return juce::Result::fail ("The old " + target.getFileName() + " could not be replaced. Is a DAW open that uses it? Close it and try again.");
    }
    if (canWriteIn (dest) && ! asAdmin && ! target.exists())
    {
       #if JUCE_WINDOWS
        // Windows: copied, not moved. A move keeps the access rights of the download folder (the user's AppData), and
        // some DAWs (Ableton Live) then do not find the plugin in VST3\SWTDR34MZ; a copy takes the rights of the
        // plugin folder, like a plugin put there by hand
        bool placed = bundle.isDirectory() ? bundle.copyDirectoryTo (target) : bundle.copyFileTo (target);
        if (placed)
            bundle.deleteRecursively();
        else
            placed = moveOrCopy (bundle, target);
       #else
        bool placed = moveOrCopy (bundle, target);
       #endif
        if (! placed)
            return juce::Result::fail ("Could not put " + target.getFileName() + " into " + dest.getFullPathName() + ".");
       #if JUCE_MAC
        allowDelete (target);     // (so the next update can replace it without a password)
       #endif
        return juce::Result::ok();
    }
   #if JUCE_WINDOWS
    if (grantFolder (dest))
        return placeBundle (bundle, target);
    if (runElevated ({ "--elevated-copy", bundle.getFullPathName(), target.getFullPathName() }) && target.exists())
        return juce::Result::ok();
    return juce::Result::fail ("Could not put " + target.getFileName() + " into " + dest.getFullPathName() + "." + deniedHint());
   #else
   #if JUCE_MAC
    if (! asAdmin && grantFolder (dest) && (! target.exists() || canDeleteTree (target)))
        return placeBundle (bundle, target);     // (once allowed: copied as this user, no password ever again)
   #endif
    // a folder for all users (chosen under FOLDERS): copied there with the administrator's permission - the Mac's
    // password window (the paths as AppleScript's quoted form) or pkexec (the paths as arguments): no quoting can break it
    auto failed = juce::Result::fail ("Could not put " + target.getFileName() + " into " + dest.getFullPathName()
                                      + " (the password not given?). Try again, or choose another folder under FOLDERS.");
   #if JUCE_MAC
    auto lit = [] (const juce::String& t) { return "\"" + t.replace ("\\", "\\\\").replace ("\"", "\\\"") + "\""; };
    auto q = [&] (const juce::File& f) { return "quoted form of " + lit (f.getFullPathName()); };
    auto cmd = lit ("/bin/mkdir -p ") + " & " + q (dest) + " & " + lit (" && /bin/rm -rf ") + " & " + q (target)
             + " & " + lit (" && /bin/cp -R ") + " & " + q (bundle) + " & " + lit (" ") + " & " + q (target)
             + " & " + lit (" && (/usr/bin/xattr -dr com.apple.quarantine ") + " & " + q (target) + " & " + lit (" || true)");
    auto script = "do shell script " + cmd + " with prompt " + lit ("P0RT4L wants to install " + target.getFileNameWithoutExtension()
                                                                     + " into a folder for all users.")
                  + " with administrator privileges";
    auto r = runTool ({ "/usr/bin/osascript", "-e", script }, 300000);
   #else
    auto r = runTool ({ "pkexec", "/bin/sh", "-c", "mkdir -p \"$1\" && rm -rf \"$2\" && cp -R \"$3\" \"$2\"", "sh",
                        dest.getFullPathName(), target.getFullPathName(), bundle.getFullPathName() }, 300000);
   #endif
    return r.wasOk() && target.exists() ? juce::Result::ok() : failed;
   #endif
}

// every file and folder of a placed bundle dated now, as a copy made in Explorer is: the zip's own (old) dates made
// Ableton Live 11 skip plugins P0RT4L had placed, while the same plugins copied by hand were found
static void freshTimes (const juce::File& f)
{
    auto now = juce::Time::getCurrentTime();
    f.setLastModificationTime (now);
    if (f.isDirectory())
        for (auto& c : f.findChildFiles (juce::File::findFilesAndDirectories, true))
            c.setLastModificationTime (now);
}

static bool deleteBundle (const juce::File& f)
{
    if (! f.exists())
        return true;
    if (mayDelete (f))
    {
        if (f.deleteRecursively())
            return true;
       #if JUCE_MAC
        if (allowDelete (f) && f.deleteRecursively())
            return true;
       #endif
       #if ! JUCE_MAC
        return false;
       #endif
    }
   #if JUCE_WINDOWS
    if (grantFolder (f.getParentDirectory()))
        return f.deleteRecursively();
    return runElevated ({ "--elevated-delete", f.getFullPathName() }) && ! f.exists();
   #else
   #if JUCE_MAC
    if (grantFolder (f.getParentDirectory()) && mayDelete (f))
        return f.deleteRecursively();
   #endif
    return false;     // (not even tried: that would empty the bundle; the remove asks for the password)
   #endif
}

// the folder a zip came in (PROBLEM12-Windows inside VST3): once its plugin is gone and only our README is left, it
// goes too - never one of the plugin folders themselves, never a folder with anything else in it
static void removeEmptyWrapper (const juce::File& dir, const Places& pl)
{
    juce::Array<juce::File> roots (pl.alsoLook);
    for (auto k : pl.kinds())
        roots.add (pl.folderFor (k));
    bool inside = false;
    for (auto& r : roots)
    {
        if (r == juce::File() || dir == r)
            continue;
        if (r.isAChildOf (dir))
            return;     // (a folder above a plugin folder: never)
        if (dir.isAChildOf (r))
            inside = true;
    }
    for (auto& r : roots)
        if (dir == r)
            return;
    if (! inside || ! dir.isDirectory())
        return;
    for (auto& c : dir.findChildFiles (juce::File::findFilesAndDirectories, false))
        if (! c.getFileName().startsWithIgnoreCase ("README") && c.getFileName() != ".DS_Store")
            return;
    if (! dir.deleteRecursively())
    {
       #if JUCE_WINDOWS
        runElevated ({ "--elevated-delete", dir.getFullPathName() });
       #endif
    }
}

juce::Result elevatedCommand (const juce::StringArray& args)
{
    auto i = args.indexOf ("--elevated-copy");
    if (i >= 0)
    {
        juce::File from (args[i + 1]), to (args[i + 2]);
        if (to.exists() && ! to.deleteRecursively())
            return juce::Result::fail ("in use");
        to.getParentDirectory().createDirectory();
        return (from.isDirectory() ? from.copyDirectoryTo (to) : from.copyFileTo (to)) ? juce::Result::ok() : juce::Result::fail ("copy");
    }
    i = args.indexOf ("--elevated-grant");
    if (i >= 0)
    {
        // the folder made writable for this user, for good (its contents too): one question, then never again
        juce::File dir (args[i + 1]);
        dir.createDirectory();
        juce::ChildProcess cp;
        if (! cp.start (juce::StringArray { "icacls", dir.getFullPathName(), "/grant", args[i + 2] + ":(OI)(CI)M", "/T", "/Q" }))
            return juce::Result::fail ("icacls");
        cp.waitForProcessToFinish (120000);
        return cp.getExitCode() == 0 ? juce::Result::ok() : juce::Result::fail ("icacls " + juce::String (cp.getExitCode()));
    }
    i = args.indexOf ("--elevated-delete");
    if (i >= 0)
        return juce::File (args[i + 1]).deleteRecursively() ? juce::Result::ok() : juce::Result::fail ("delete");
    return juce::Result::fail ("unknown");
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

// the big data file (<something>-<needs>.pack) of an installed program, whole and unchanged; root: the installed path it
// lies in. None: a file that is not there or not what its name says
static juce::File findPack (const juce::StringArray& paths, const juce::String& needs, juce::File& root)
{
    for (auto& path : paths)
    {
        juce::File dir (path);
        if (! dir.isDirectory())
            continue;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "*-" + needs + ".pack"))
            if (juce::SHA256 (f).toHexString().startsWithIgnoreCase (needs))
            {
                root = dir;
                return f;
            }
    }
    return {};
}

static juce::String inUseHint()
{
    return " Is a DAW open that uses it? Close it and try again.";
}

bool Installer::makeWritable (const juce::File& dir) const
{
    if (dir.createDirectory() && canWriteIn (dir))
        return true;
   #if JUCE_WINDOWS || JUCE_MAC
    return grantFolder (dir);
   #else
    return false;
   #endif
}

// the folder a bundle P0RT4L installed belongs into now, if it is not there: from a folder of moveFrom (an older
// P0RT4L's place), and a VST3 right in the own folder (before the folders by kind) or in the wrong one of them
static juce::File newHomeOf (const Places& pl, const juce::File& f, const PluginInfo& p)
{
    auto parent = f.getParentDirectory();
    for (auto k : pl.pluginKinds())
    {
        if (! f.getFileName().endsWithIgnoreCase (extensionOf (k)))
            continue;
        auto home = pl.targetFor (k, p);
        if (home == parent)
            return {};
        auto own = pl.folderFor (k);
        bool ours = pl.moveFrom.contains (parent) || parent == own
                    || (k == Kind::vst3 && (parent.getParentDirectory() == own
                                            || (pl.moveFrom.contains (parent.getParentDirectory())
                                                && parent.getFileName() == Places::categoryFolder (p))));
        return ours ? home : juce::File();
    }
    return {};
}

bool Installer::needsMove (const PluginInfo& p) const
{
    const juce::ScopedLock sl (lock);
    auto entry = loadManifest().getProperty (p.id, {});
    if (auto* paths = entry.getProperty ("paths", {}).getArray())
        for (auto& path : *paths)
            if (juce::File (path.toString()).exists() && newHomeOf (places, juce::File (path.toString()), p) != juce::File())
                return true;
    return false;
}

juce::Result Installer::move (const PluginInfo& p)
{
    Places pl;
    juce::var m;
    {
        const juce::ScopedLock sl (lock);
        pl = places;
        m = loadManifest();
    }
    auto entry = m.getProperty (p.id, {});
    auto* paths = entry.getProperty ("paths", {}).getArray();
    if (paths == nullptr)
        return juce::Result::ok();
    juce::Array<juce::var> now;
    juce::Result result = juce::Result::ok();
    for (auto& path : *paths)
    {
        juce::File f (path.toString());
        auto dest = f.exists() ? newHomeOf (pl, f, p) : juce::File();
        if (dest == juce::File() || result.failed())
        {
            now.add (path);
            continue;
        }
        auto target = dest.getChildFile (f.getFileName());
        result = placeBundle (f, target);
        if (result.wasOk())
        {
            f.deleteRecursively();     // (a copy across drives leaves the old one)
            now.add (target.getFullPathName());
            auto from = f.getParentDirectory();     // the old own folder (Windows), once nothing is left in it
            if (Places::oldOwnFolder != nullptr && from.getFileName().equalsIgnoreCase (Places::oldOwnFolder)
                && from.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
                from.deleteFile();
            // (a folder by kind left empty - the plugin's kind changed: goes too)
            if (from.getParentDirectory() == pl.folderFor (Kind::vst3) && from != pl.targetFor (Kind::vst3, p)
                && from.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
                from.deleteFile();
        }
        else
            now.add (path);
    }
    {
        const juce::ScopedLock sl (lock);
        auto fresh = loadManifest();
        if (auto* o = fresh.getProperty (p.id, {}).getDynamicObject())
            o->setProperty ("paths", now);
        saveManifest (fresh);
    }
    return result;
}

static juce::Result deleteWithPermission (const juce::StringArray& paths, const juce::String& name);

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

    auto work = data.getChildFile ("downloads").getChildFile (juce::File::createLegalFileName (p.id));
    work.deleteRecursively();
    work.createDirectory();
    struct Cleanup { juce::File f; ~Cleanup() { f.deleteRecursively(); } } cleanup { work };

    if (! progress (0.0, "Downloading"))
        return juce::Result::fail ("Stopped");
    auto unpacked = work.getChildFile ("x");

    // the slim update, when the big data file it leaves out is installed already: that file is copied over from the
    // installed copy. Anything wrong with it: the whole download, as always
    bool slim = false;
    auto update = p.updates.find (thisSystem());
    if (p.isTool() && update != p.updates.end())
    {
        juce::File root;
        auto pack = findPack (before.paths, update->second.needs, root);
        if (pack.existsAsFile())
        {
            bool stopped = false;
            auto watched = [&] (double v, const juce::String& what) { bool go = progress (v, what); stopped = stopped || ! go; return go; };
            auto& ref = update->second.file;
            auto archive = work.getChildFile (juce::File::createLegalFileName (ref.name));
            if (download (ref.url, archive, watched).wasOk() && extract (archive, unpacked).wasOk())
            {
               #if JUCE_MAC
                juce::Array<std::pair<Kind, juce::File>> apps;
                findBundles (unpacked, { Kind::app }, apps);
                auto into = apps.isEmpty() ? juce::File() : apps[0].second;
               #else
                auto program = findProgram (unpacked, p.name);
                auto into = program.existsAsFile() ? program.getParentDirectory() : juce::File();
               #endif
                if (into != juce::File())
                {
                    auto target = into.getChildFile (pack.getRelativePathFrom (root));
                    slim = target.getParentDirectory().createDirectory().wasOk() && pack.copyFileTo (target)
                             && target.getSize() == pack.getSize();
                }
            }
            if (stopped)
                return juce::Result::fail ("Stopped");
            if (! slim)
                unpacked.deleteRecursively();
        }
    }

    if (! slim)
    {
        auto archive = work.getChildFile (juce::File::createLegalFileName (file.name.isNotEmpty() ? file.name
                                                                                                  : juce::URL (file.url).getFileName()));
        auto r = download (file.url, archive, progress);
        if (r.failed())
            return r;

        if (! progress (0.85, "Unpacking"))
            return juce::Result::fail ("Stopped");
        r = extract (archive, unpacked);
        if (r.failed())
            return juce::Result::fail ("Could not unpack the download: " + r.getErrorMessage());
    }

    // the plugins' bundles (and on the Mac a tool's .app); a plugin's own standalone app is left out
    juce::Array<std::pair<Kind, juce::File>> bundles;
    findBundles (unpacked, p.isTool() ? pl.kinds() : pl.pluginKinds(), bundles);
    if (bundles.isEmpty() && ! p.isTool())
        return juce::Result::fail ("There is no plugin for this system in the download.");
    // only the formats chosen under INSTALL (a tool's program always)
    juce::StringArray offered;
    for (auto& b : bundles)
        if (b.first != Kind::app)
            offered.addIfNotAlreadyThere (kindName (b.first));
    bundles.removeIf ([this] (const std::pair<Kind, juce::File>& b) { return ! wants (b.first); });
    if (bundles.isEmpty() && ! p.isTool())
        return juce::Result::fail ("The download has " + offered.joinIntoString (" and ") + " only - none of the formats ticked under INSTALL.");

    if (! progress (0.92, "Installing"))
        return juce::Result::fail ("Stopped");

    juce::StringArray installed;
    bool newAu = false;
    for (auto& [kind, bundle] : bundles)
    {
        // an update stays where the plugin is: Ableton Live remembers every plugin by its path, and a plugin that moved
        // is "missing" in its projects. Only a new install goes to the folder by kind.
        auto home = pl.targetFor (kind, p);
        for (auto& path : before.paths)
        {
            juce::File was (path);
            auto dir = was.getParentDirectory();
            auto mine = pl.folderFor (kind);
            if (kindOfPath (path) == kind && was.exists() && mayDelete (was)     // (a locked one, e.g. a .pkg's: not)
                && (dir == mine || pl.alsoLook.contains (dir)
                    || (dir.getParentDirectory() == mine
                        && juce::StringArray { "SYNTHS", "DRUMS", "FX", "TOOLS", "INSTRUMENTS" }.contains (dir.getFileName()))))
            {
                home = dir;
                break;
            }
        }
        auto target = home.getChildFile (bundle.getFileName());
        auto placed = placeBundle (bundle, target);
        if (placed.failed())
            return placed;
        freshTimes (target);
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

    // what was there before and is not part of the new one (a bundle that got a new name, a copy right in VST3 or one a
    // .pkg put into a folder for all users): out - what P0RT4L may not delete itself with the administrator's permission
    juce::StringArray locked, kept;
    for (auto& old : before.paths)
        if (! installed.contains (old))
        {
            if (! wants (kindOfPath (old)))
            {
                kept.add (old);     // a format no longer chosen: stays as it is (removing it was asked when unticked)
                continue;
            }
            juce::File f (old);
            auto parent = f.getParentDirectory();
            if (deleteBundle (f))
                removeEmptyWrapper (parent, pl);
            else if (f.exists() && ! f.getFileName().endsWith (".app") && ! f.getFileName().endsWith (".desktop"))
                locked.add (old);
        }
    juce::String leftOver;
    if (! locked.isEmpty())
    {
        auto r = deleteAsAdmin ? deleteAsAdmin (locked, p.name) : deleteWithPermission (locked, p.name);
        juce::ignoreUnused (r);
        for (auto& old : locked)
            if (juce::File (old).exists())
                leftOver = old;
    }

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
        for (auto& s : kept)
            paths.add (s);
        e->setProperty ("paths", paths);
        if (launch.isNotEmpty())
            e->setProperty ("launch", launch);
        m.getDynamicObject()->setProperty (p.id, juce::var (e));
        saveManifest (m);
    }
    progress (1.0, "Installed");
    if (leftOver.isNotEmpty())
        return juce::Result::fail ("Installed, but an older copy (from a website installer?) is still in "
                                   + juce::File (leftOver).getParentDirectory().getFullPathName()
                                   + " - the password was not given, so your DAW sees it twice. Press REINSTALL and allow it, or delete "
                                   + juce::File (leftOver).getFileName() + " there by hand.");
    return juce::Result::ok();
}

bool Installer::needsAdmin (const juce::StringArray& paths)
{
    for (auto& path : paths)
    {
        juce::File f (path);
        if (f.exists() && ! mayDelete (f))
            return true;
    }
    return false;
}

// the system's own way to delete with the administrator's permission; the paths are bundles in the plugin folders
static juce::Result deleteWithPermission (const juce::StringArray& paths, const juce::String& name)
{
    juce::ignoreUnused (name);   // (only the Mac's window names it)
   #if JUCE_WINDOWS
    // an elevated PowerShell (the UAC question) deletes them; the command goes in encoded, so no quoting can break it
    juce::StringArray quoted;
    for (auto& p : paths)
        quoted.add ("'" + p.replace ("'", "''") + "'");
    auto inner = "$ErrorActionPreference='Stop'; Remove-Item -LiteralPath " + quoted.joinIntoString (",") + " -Recurse -Force";
    auto utf16 = inner.toUTF16();
    auto bytes = juce::CharPointer_UTF16::getBytesRequiredFor (inner.getCharPointer());
    auto encoded = juce::Base64::toBase64 (utf16.getAddress(), bytes);
    return runTool ({ "powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                      "$p = Start-Process -FilePath powershell.exe -Verb RunAs -Wait -PassThru -WindowStyle Hidden "
                      "-ArgumentList '-NoProfile','-NonInteractive','-EncodedCommand','" + encoded + "'; exit $p.ExitCode" },
                    300000);
   #elif JUCE_MAC
    // the Mac's password window (AppleScript's "with administrator privileges")
    auto lit = [] (const juce::String& t) { return "\"" + t.replace ("\\", "\\\\").replace ("\"", "\\\"") + "\""; };
    juce::String cmd = lit ("/bin/rm -rf");
    for (auto& p : paths)
        cmd << " & \" \" & quoted form of " << lit (p);
    auto script = "do shell script " + cmd + " with prompt " + lit ("P0RT4L wants to remove " + name + " from a folder for all users.")
                  + " with administrator privileges";
    return runTool ({ "/usr/bin/osascript", "-e", script }, 300000);
   #else
    juce::StringArray args { "pkexec", "/bin/rm", "-rf", "--" };
    args.addArray (paths);
    return runTool (args, 300000);
   #endif
}

juce::StringArray Installer::extraCopies (const PluginInfo& p) const
{
    juce::StringArray extra;
    auto found = find (p);
    auto current = normalise (p.name);
    for (auto k : places.kinds())
    {
        auto ext = extensionOf (k);
        if (ext.isEmpty() || k == Kind::app)
            continue;
        juce::Array<juce::File> copies;
        for (auto& path : found.paths)
        {
            juce::File f (path);
            bool twin = false;
            for (auto& c : copies)
                twin = twin || sameFile (c, f);
            if (path.endsWithIgnoreCase (ext) && f.exists() && ! twin)
                copies.add (f);
        }
        if (copies.size() < 2)
            continue;
        auto mine = places.folderFor (k);
        auto inMine = [&mine] (const juce::File& f) { return mine != juce::File() && (f.getParentDirectory() == mine || f.isAChildOf (mine)); };
        bool anyMine = false;
        for (auto& f : copies)
            anyMine = anyMine || inMine (f);
        // the keeper: in P0RT4L's folder if one is; then the newest; then the one under today's name
        int best = -1;
        for (int i = 0; i < copies.size(); i++)
        {
            auto& f = copies.getReference (i);
            if (anyMine && ! inMine (f))
                continue;
            if (best < 0)
            {
                best = i;
                continue;
            }
            auto& b = copies.getReference (best);
            int c = compareVersions (bundleVersion (f), bundleVersion (b));
            if (c > 0 || (c == 0 && normalise (f.getFileNameWithoutExtension()) == current && normalise (b.getFileNameWithoutExtension()) != current))
                best = i;
        }
        for (int i = 0; i < copies.size(); i++)
            if (i != best && ! sameFile (copies.getReference (i), copies.getReference (best)))   // never the keeper itself
                extra.add (copies.getReference (i).getFullPathName());
    }
    return extra;
}

juce::Result Installer::removeLocked (const juce::StringArray& paths)
{
    juce::StringArray locked;
    for (auto& path : paths)
        if (juce::File (path).exists() && ! mayDelete (juce::File (path)))
            locked.add (path);
    if (locked.isEmpty())
        return juce::Result::ok();
    auto what = juce::String ("older copies of your plugins (from the website installers)");
    deleteAsAdmin ? deleteAsAdmin (locked, what) : deleteWithPermission (locked, what);
    for (auto& path : locked)
        if (juce::File (path).exists())
            return juce::Result::fail ("still there");
    return juce::Result::ok();
}

juce::Result Installer::removeCopies (const PluginInfo& p, const juce::StringArray& paths)
{
    juce::StringArray stuck, locked;
    for (auto& path : paths)
    {
        juce::File f (path);
        if (f.exists() && ! deleteBundle (f))
            stuck.add (path);
    }
    for (auto& path : stuck)
        if (! mayDelete (juce::File (path)))
            locked.add (path);
    if (! locked.isEmpty())
        deleteAsAdmin ? deleteAsAdmin (locked, p.name) : deleteWithPermission (locked, p.name);
    {
        const juce::ScopedLock sl (lock);
        auto m = loadManifest();
        if (auto* o = m.getDynamicObject(); o != nullptr && o->hasProperty (p.id))
            if (auto* list = o->getProperty (p.id).getProperty ("paths", {}).getArray())
            {
                for (int i = list->size(); --i >= 0;)
                    if (paths.contains (list->getReference (i).toString()) && ! juce::File (list->getReference (i).toString()).exists())
                        list->remove (i);
                saveManifest (m);
            }
    }
    for (auto& path : paths)
        if (juce::File (path).exists())
            return juce::Result::fail ("Could not delete " + juce::File (path).getFullPathName() + "." + inUseHint());
    return juce::Result::ok();
}

void Installer::setFormats (const juce::Array<Kind>& f)
{
    const juce::ScopedLock sl (lock);
    formats = f;
}

juce::Array<Kind> Installer::getFormats() const
{
    const juce::ScopedLock sl (lock);
    return formats;
}

bool Installer::wants (Kind k) const
{
    const juce::ScopedLock sl (lock);
    return k == Kind::app || formats.isEmpty() || formats.contains (k);
}

juce::Array<Kind> Installer::installedKinds() const
{
    const juce::ScopedLock sl (lock);
    juce::Array<Kind> out;
    auto m = loadManifest();
    if (auto* o = m.getDynamicObject())
        for (auto& e : o->getProperties())
            if (auto* paths = e.value.getProperty ("paths", {}).getArray())
                for (auto& path : *paths)
                    if (kindOfPath (path.toString()) != Kind::app && juce::File (path.toString()).exists())
                        out.addIfNotAlreadyThere (kindOfPath (path.toString()));
    return out;
}

juce::Result Installer::remove (const PluginInfo& p)
{
    return remove (p, {});
}

juce::Result Installer::remove (const PluginInfo& p, const juce::Array<Kind>& only)
{
    auto found = find (p);
    if (! only.isEmpty())
        found.paths.strings.removeIf ([&] (const juce::String& s) { return ! only.contains (kindOfPath (s)); });
    juce::StringArray stuck;
    for (auto& path : found.paths)
    {
        juce::File f (path);
        if (! f.exists())
            continue;
        // (in a folder it may not change, plainly not even tried: that would empty the bundle and leave its shell
        // behind - on Windows the folder is made writable once (the UAC question), elsewhere the step below asks)
        auto parent = f.getParentDirectory();
        if (! deleteBundle (f))
            stuck.add (f.getFullPathName());
        else
            removeEmptyWrapper (parent, places);     // (an empty folder by kind - SYNTHS, DRUMS ... - or a zip's folder)
    }

    // what is left in a folder it may not change: with the administrator's permission - but only bundles of ours that
    // lie right in one of the plugin or program folders it looks in (never anything else)
    juce::StringArray locked;
    for (auto& path : stuck)
    {
        juce::File f (path);
        if (mayDelete (f))
            continue;
        bool inPlace = false;
        for (auto k : places.kinds())
            for (auto& dir : lookIn (k))
                if ((f.getParentDirectory() == dir || f.isAChildOf (dir)) && extensionOf (k).isNotEmpty() && f.getFileName().endsWithIgnoreCase (extensionOf (k)))
                    inPlace = true;
        if (inPlace)
            locked.add (path);
    }
    juce::String adminError;
    if (! locked.isEmpty())
    {
        auto r = deleteAsAdmin ? deleteAsAdmin (locked, p.name) : deleteWithPermission (locked, p.name);
        if (r.failed())
            adminError = r.getErrorMessage();
        for (auto& path : locked)
            if (! juce::File (path).exists())
                stuck.removeString (path);
    }

    {
        const juce::ScopedLock sl (lock);
        auto m = loadManifest();
        auto entry = m.getProperty (p.id, {});
        auto* paths = entry.getProperty ("paths", {}).getArray();
        if (only.isEmpty() || paths == nullptr)
            m.getDynamicObject()->removeProperty (p.id);
        else
        {
            paths->removeIf ([&] (const juce::var& v) { return only.contains (kindOfPath (v.toString()))
                                                               && ! juce::File (v.toString()).exists(); });
            if (paths->isEmpty())
                m.getDynamicObject()->removeProperty (p.id);
        }
        saveManifest (m);
    }
    if (! stuck.isEmpty())
    {
        auto f = juce::File (stuck[0]);
        if (! mayDelete (f))
            return juce::Result::fail ("Not removed: " + f.getFileName() + " is in " + f.getParentDirectory().getFullPathName()
                                       + ", a folder for all users, and the permission to change it was not given"
                                       + (adminError.isNotEmpty() ? " (" + adminError.getLastCharacters (120) + ")" : juce::String())
                                       + ". Try again and allow it, or delete it there by hand.");
        return juce::Result::fail ("Could not delete " + stuck.joinIntoString (", ") + "." + inUseHint());
    }
    return juce::Result::ok();
}
} // namespace p0rt4l
