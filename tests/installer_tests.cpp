// The installer's tests: a made-up plugin "TESTSYNTH 1" in archives like the real releases (a folder with the bundles
// and a README, zipped or as .tar.gz), installed into a made-up home, found, updated, found again without
// installed.json, renamed, stopped halfway and removed. No internet needed; runs on Windows, the Mac and Linux.
#include "Catalog.h"
#include "Installer.h"
#include <juce_cryptography/juce_cryptography.h>
#include "Watch.h"
#include <iostream>
#if ! JUCE_WINDOWS
 #include <unistd.h>
 #include <sys/stat.h>
#endif

using namespace p0rt4l;

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::cout << "FAILED line " << __LINE__ << ": " #cond << std::endl; } } while (0)
#define CHECK_OK(result) do { auto _r = (result); ++checks; if (_r.failed()) { ++failures; std::cout << "FAILED line " << __LINE__ << ": " << _r.getErrorMessage() << std::endl; } } while (0)

static void write (const juce::File& f, const juce::String& text)
{
    f.getParentDirectory().createDirectory();
    f.replaceWithText (text);
}

// one bundle in the shape JUCE builds them, with the version and maker where JUCE puts them
static void makeBundle (const juce::File& dir, const juce::String& file, Kind kind, const juce::String& version, bool ours = true)
{
    auto vendor = ours ? juce::String ("swtdr34mz") : juce::String ("Someone Else");
    auto b = dir.getChildFile (file);
    if (kind == Kind::vst3)
    {
        write (b.getChildFile ("Contents/Resources/moduleinfo.json"),
               "{\n  \"Name\": \"" + b.getFileNameWithoutExtension() + "\",\n  \"Version\": \"" + version + "\",\n"
               "  \"Factory Info\": {\n    \"Vendor\": \"" + vendor + "\",\n  },\n}\n");
        write (b.getChildFile ("Contents/x86_64-win/" + b.getFileNameWithoutExtension() + ".vst3"), "binary " + version);
    }
    else if (kind == Kind::au)
        write (b.getChildFile ("Contents/Info.plist"),
               "<plist><dict><key>CFBundleShortVersionString</key>\n<string>" + version + "</string><key>name</key><string>"
               + vendor + ": TESTSYNTH 1</string></dict></plist>");
    else if (kind == Kind::lv2)
    {
        write (b.getChildFile ("manifest.ttl"), "<https://github.com/" + (ours ? juce::String ("swtdr34mz-afk") : "other") + "/TESTSYNTH-1> a lv2:Plugin .");
        write (b.getChildFile ("plugin.so"), "binary " + version);
    }
}

static juce::Array<Kind> formatsHere()
{
   #if JUCE_MAC
    return { Kind::vst3, Kind::au };
   #elif JUCE_WINDOWS
    return { Kind::vst3 };
   #else
    return { Kind::vst3, Kind::lv2 };
   #endif
}

static juce::String extOf (Kind k)
{
    return k == Kind::vst3 ? ".vst3" : k == Kind::au ? ".component" : ".lv2";
}

static bool zipFolder (const juce::File& folder, const juce::File& zip)
{
    juce::ZipFile::Builder builder;
    for (auto& f : folder.findChildFiles (juce::File::findFiles, true))
        builder.addFile (f, 9, f.getRelativePathFrom (folder.getParentDirectory()).replaceCharacter ('\\', '/'));
    zip.deleteFile();
    juce::FileOutputStream out (zip);
    return out.openedOk() && builder.writeToStream (out, nullptr);
}

static bool tarFolder (const juce::File& folder, const juce::File& tgz)
{
    juce::ChildProcess cp;
    if (! cp.start (juce::StringArray { "tar", "-czf", tgz.getFullPathName(), "-C", folder.getParentDirectory().getFullPathName(),
                                         folder.getFileName() }))
        return false;
    cp.waitForProcessToFinish (60000);
    return cp.getExitCode() == 0;
}

// the release archive of a version: TESTSYNTH1-<version>-<System>.zip / .tar.gz with the folder TESTSYNTH1-<System>
static juce::File makeRelease (const juce::File& root, const juce::String& version, const juce::String& bundleName, bool tgz)
{
    auto folder = root.getChildFile ("build-" + version).getChildFile ("TESTSYNTH1-System");
    folder.deleteRecursively();
    for (auto k : formatsHere())
        makeBundle (folder, bundleName + extOf (k), k, version);
    write (folder.getChildFile ("README.md"), "readme");
    write (folder.getChildFile ("TESTSYNTH 1"), "standalone app (not installed)");
    auto archive = root.getChildFile ("TESTSYNTH1-" + version + (tgz ? "-System.tar.gz" : "-System.zip"));
    archive.deleteFile();
    bool ok = tgz ? tarFolder (folder, archive) : zipFolder (folder, archive);
    jassert (ok);
    juce::ignoreUnused (ok);
    return archive;
}

static juce::String catalogJson (const juce::String& version, const juce::File& archive)
{
    return "{ \"format\": 1, \"hub\": { \"version\": \"9.9.9\", \"page\": \"https://example.org\", \"files\": {} },"
           "  \"plugins\": [ { \"id\": \"TESTSYNTH-1\", \"name\": \"TESTSYNTH 1\", \"description\": \"A test.\","
           "    \"image\": \"\", \"tags\": [\"VST3\"], \"version\": \"v" + version + "\", \"page\": \"https://example.org\","
           "    \"files\": { \"" + thisSystem() + "\": { \"name\": \"" + archive.getFileName() + "\", \"url\": "
           + juce::JSON::toString (archive.getFullPathName()) + " } } },"
           "  { \"id\": \"OTHER\", \"name\": \"OTHER\", \"version\": \"1.0.0\", \"files\": {} } ] }";
}

static PluginInfo pluginOf (const juce::String& json)
{
    Catalog c;
    juce::String error;
    auto ok = c.parse (json, error);
    CHECK (ok);
    CHECK (c.plugins.size() == 2);
    return c.plugins.front();
}

static const auto anyProgress = [] (double, const juce::String&) { return true; };

int main()
{

    // versions
    CHECK (compareVersions ("1.10.0", "1.9.2") > 0);
    CHECK (compareVersions ("v1.0.1", "1.0.1") == 0);
    CHECK (compareVersions ("1.0", "1.0.0") == 0);
    CHECK (compareVersions ("0.9", "1.0.0") < 0);
    {
        auto n = normalise (juce::String::fromUTF8 ("MF FRANZB\xc3\x84R"));
        CHECK (n == "MFFRANZBAR");
        if (n != "MFFRANZBAR")
            std::cout << "  normalise gave " << n << std::endl;
        CHECK (normalise (juce::String::fromUTF8 ("Franzb\xc3\xa4r")) == "FRANZBAR");
    }
    CHECK (normalise ("PROBLEM-12") == normalise ("PROBLEM 12"));

    // release notes: the ones newer than the version installed, over several versions; an older list without them
    {
        Catalog c;
        juce::String error;
        CHECK (c.parse ("{\"plugins\": [ {\"id\": \"A\", \"version\": \"1.0.3\", \"notes\": \"three\", \"releases\": ["
                        " {\"version\": \"1.0.3\", \"notes\": \"three\"}, {\"version\": \"v1.0.2\", \"notes\": \"two\"},"
                        " {\"version\": \"1.0.1\", \"notes\": \"one\"} ] },"
                        " {\"id\": \"B\", \"version\": \"2.0\", \"notes\": \"only the newest\"} ] }", error));
        auto since = c.plugins[0].notesSince ("1.0.1");
        CHECK (since.size() == 2 && since[0].version == "1.0.3" && since[1].version == "1.0.2");
        CHECK (c.plugins[0].notesSince ({}).size() == 3);
        CHECK (c.plugins[0].notesSince ("1.0.3").empty());
        CHECK (c.plugins[1].releases.size() == 1 && c.plugins[1].releases[0].notes == "only the newest");
    }

    // the collection's name comes with its plugins; the others have none
    {
        Catalog c;
        juce::String error;
        CHECK (c.parse ("{\"plugins\": [ {\"id\": \"A\", \"collection\": \"D4WN COLLECTION\"}, {\"id\": \"B\"} ] }", error));
        CHECK (c.plugins[0].collection == "D4WN COLLECTION" && c.plugins[1].collection.isEmpty());
    }

    // a list that is no list
    {
        Catalog c;
        juce::String error;
        CHECK (! c.parse ("<html>", error) && error.isNotEmpty());
        CHECK (! c.parse ("{\"format\": 2, \"plugins\": [{\"id\": \"x\"}]}", error));
    }

    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("p0rt4l-tests");
    root.deleteRecursively();
    auto home = root.getChildFile ("home");
    auto data = root.getChildFile ("data");
    auto system = root.getChildFile ("system/VST3");     // a "system" folder: only looked at
    home.createDirectory();
    system.createDirectory();

    auto places = Places::defaults (home);
    places.alsoLook = { system };
    Installer installer (data, places);
    CHECK (places.vst3.isAChildOf (home));
    CHECK (places.vst3.getFileName() == Places::ownFolder && places.moveFrom.contains (places.vst3.getParentDirectory()));
    {
        auto again = places;            // (once is enough: never VST3/SWTDR34MZ/SWTDR34MZ)
        again.useOwnFolders();
        CHECK (again.vst3 == places.vst3);
    }

    for (bool tgz : { false, true })
    {
       #if JUCE_WINDOWS
        if (tgz)
            continue;      // Windows gets zips only
       #endif
        std::cout << "--- " << (tgz ? "tar.gz" : "zip") << std::endl;

        // install 1.0.0
        auto a1 = makeRelease (root, "1.0.0", "TESTSYNTH 1", tgz);
        auto p1 = pluginOf (catalogJson ("1.0.0", a1));
        CHECK (p1.version == "1.0.0");
        CHECK (! installer.find (p1).any());
        CHECK_OK (installer.install (p1, anyProgress));
        auto i1 = installer.find (p1);
        CHECK (i1.byHub && i1.version == "1.0.0");
        CHECK (i1.paths.size() == formatsHere().size());
        for (auto k : formatsHere())
            CHECK (places.targetFor (k, p1).getChildFile ("TESTSYNTH 1" + extOf (k)).isDirectory());
        CHECK (! places.vst3.getChildFile ("README.md").exists());
        CHECK (! places.vst3.getChildFile ("TESTSYNTH 1").exists());
        CHECK (data.getChildFile ("downloads").findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty());

        // update to 1.1.0
        auto a2 = makeRelease (root, "1.1.0", "TESTSYNTH 1", tgz);
        auto p2 = pluginOf (catalogJson ("1.1.0", a2));
        CHECK (compareVersions (p2.version, installer.find (p2).version) > 0);
        CHECK_OK (installer.install (p2, anyProgress));
        CHECK (installer.find (p2).version == "1.1.0");
        CHECK (bundleVersion (places.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3")) == "1.1.0");

        // without installed.json (put there by hand): still found, its version read from the bundle
        installer.getManifestFile().deleteFile();
        auto byHand = installer.find (p2);
        CHECK (byHand.any() && ! byHand.byHub && byHand.version == "1.1.0");

        // a plugin of someone else with the same name: not ours, not touched
        makeBundle (system, "TESTSYNTH 1.vst3", Kind::vst3, "5.0", false);
        CHECK (! installer.find (p2).paths.contains (system.getChildFile ("TESTSYNTH 1.vst3").getFullPathName()));
        system.getChildFile ("TESTSYNTH 1.vst3").deleteRecursively();

        // the bundle gets a new name in 1.2.0: the old one goes
        auto a3 = makeRelease (root, "1.2.0", "TESTSYNTH-1", tgz);
        auto p3 = pluginOf (catalogJson ("1.2.0", a3));
        CHECK_OK (installer.install (p3, anyProgress));
        CHECK (! places.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").exists());
        CHECK (places.vst3.getChildFile ("SYNTHS/TESTSYNTH-1.vst3").isDirectory());
        CHECK (installer.find (p3).paths.size() == formatsHere().size());

        // stopped halfway: nothing changes
        auto r = installer.install (p2, [] (double p, const juce::String&) { return p < 0.5; });
        CHECK (r.failed() && r.getErrorMessage() == "Stopped");
        CHECK (installer.find (p3).version == "1.2.0");

        // a download that is not there
        auto broken = p3;
        broken.files[thisSystem()].url = root.getChildFile ("missing.zip").getFullPathName();
        CHECK (installer.install (broken, anyProgress).failed());
        CHECK (installer.find (p3).version == "1.2.0");

        // the zip's whole folder dragged into the plugin folder (VST3\TESTSYNTH1-Windows\TESTSYNTH-1.vst3): found there
        // too; an update puts it right in the plugin folder and the old copy and its folder (only the README left) go
        CHECK_OK (installer.remove (p3));
        installer.getManifestFile().deleteFile();
        auto wrapper = places.vst3.getChildFile ("TESTSYNTH1-1.1.0-Windows");
        makeBundle (wrapper, "TESTSYNTH-1.vst3", Kind::vst3, "1.1.0");
        write (wrapper.getChildFile ("README.md"), "readme");
        makeBundle (places.vst3.getChildFile ("Someone/Deeper"), "OTHER.vst3", Kind::vst3, "1.0");
        auto nested = installer.find (p3);
        CHECK (nested.any() && ! nested.byHub && nested.version == "1.1.0");
        CHECK (nested.paths.contains (wrapper.getChildFile ("TESTSYNTH-1.vst3").getFullPathName()));
        CHECK_OK (installer.install (p3, anyProgress));
        CHECK (installer.find (p3).version == "1.2.0");
        CHECK (places.vst3.getChildFile ("SYNTHS/TESTSYNTH-1.vst3").isDirectory());
        CHECK (! wrapper.exists());
        CHECK (places.vst3.getChildFile ("Someone/Deeper/OTHER.vst3").isDirectory());   // (someone else's: untouched)
        places.vst3.getChildFile ("Someone").deleteRecursively();
        {
            // a renamed plugin: the bundle with its old name is found as its own (and an update takes it out)
            PluginInfo yr;
            yr.id = "YR-1998";
            yr.name = "YR-1998";
            makeBundle (places.vst3, "ACHTACHT.vst3", Kind::vst3, "1.0");
            makeBundle (places.vst3, "OTHER.vst3", Kind::vst3, "1.0");
            auto old = installer.find (yr);
            CHECK (old.paths.contains (places.vst3.getChildFile ("ACHTACHT.vst3").getFullPathName()));
            CHECK (! old.paths.contains (places.vst3.getChildFile ("OTHER.vst3").getFullPathName()));
            places.vst3.getChildFile ("ACHTACHT.vst3").deleteRecursively();
            places.vst3.getChildFile ("OTHER.vst3").deleteRecursively();
        }

        // remove
        CHECK_OK (installer.remove (p3));
        CHECK (! installer.find (p3).any());
        for (auto k : formatsHere())
            CHECK (places.folderFor (k).findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty());
    }

    // an SWTD AUDIO tool: a program in a folder (like BR41NROD), and one with a plugin and a program (like V0LN4)
    for (bool withPlugin : { false, true })
    {
        std::cout << "--- tool" << (withPlugin ? " with plugin" : "") << std::endl;
        auto folder = root.getChildFile (withPlugin ? "build-tool2" : "build-tool").getChildFile ("SL1DE");
        folder.deleteRecursively();
       #if JUCE_MAC
        write (folder.getChildFile ("SL1DE.app/Contents/Info.plist"),
               "<plist><dict><key>CFBundleIdentifier</key><string>com.swtdaudio.sl1de</string><key>CFBundleShortVersionString</key>"
               "<string>2.0.0</string></dict></plist>");
        write (folder.getChildFile ("SL1DE.app/Contents/MacOS/SL1DE"), "program");
       #elif JUCE_WINDOWS
        write (folder.getChildFile ("SL1DE.exe"), "program");
       #else
        write (folder.getChildFile ("SL1DE"), "#!/bin/sh\necho hi\n");
        write (folder.getChildFile ("sl1de.png"), "png");
       #endif
        write (folder.getChildFile ("README.txt"), "readme");
        if (withPlugin)
            for (auto k : formatsHere())
                makeBundle (folder, "SL1DE" + extOf (k), k, "2.0.0");
        auto archive = root.getChildFile (withPlugin ? "SL1DE2-Tool.zip" : "SL1DE-Tool.zip");
        CHECK (zipFolder (folder, archive));
        auto json = "{ \"format\": 1, \"plugins\": [], \"tools\": [ { \"id\": \"SL1DE\", \"name\": \"SL1DE\", \"subtitle\": \"One fader\","
                    " \"kind\": \"app\", \"version\": \"2.0.0\", \"files\": { \"" + thisSystem() + "\": { \"name\": \"" + archive.getFileName()
                    + "\", \"url\": " + juce::JSON::toString (archive.getFullPathName()) + " } } },"
                    " { \"id\": \"W1R3D\", \"name\": \"W1R3D\", \"kind\": \"web\", \"open\": \"https://example.org/w1r3d/\" } ] }";
        Catalog c;
        juce::String error;
        CHECK (c.parse (json, error));
        CHECK (c.plugins.size() == 2);
        auto tool = c.plugins[0];
        CHECK (tool.isTool() && ! tool.isWeb() && tool.subtitle == "One fader");
        CHECK (c.plugins[1].isWeb() && c.plugins[1].openUrl == "https://example.org/w1r3d/");

        CHECK_OK (installer.install (tool, anyProgress));
        auto i = installer.find (tool);
        CHECK (i.byHub && i.version == "2.0.0");
        CHECK (i.launch.isNotEmpty() && juce::File (i.launch).exists());
        CHECK (juce::File (i.launch).isAChildOf (places.apps));
        std::cout << "  program: " << i.launch << std::endl;
       #if ! JUCE_MAC
        CHECK (juce::File (i.launch).getParentDirectory().getChildFile ("README.txt").existsAsFile());
        CHECK (! juce::File (i.launch).getParentDirectory().getChildFile ("SL1DE.vst3").exists());
       #endif
       #if JUCE_LINUX
        CHECK (::access (i.launch.toRawUTF8(), X_OK) == 0);
        CHECK (places.menuEntries.getChildFile ("swtd-sl1de.desktop").loadFileAsString().contains (i.launch));
       #endif
        CHECK (places.vst3.getChildFile ("TOOLS/SL1DE.vst3").isDirectory() == withPlugin);

        // again (an update): replaced, not doubled
        CHECK_OK (installer.install (tool, anyProgress));
        CHECK (installer.find (tool).launch == i.launch);

        CHECK_OK (installer.remove (tool));
        auto gone = installer.find (tool);
        CHECK (! gone.any() && gone.launch.isEmpty());
        CHECK (! juce::File (i.launch).exists());
       #if JUCE_LINUX
        CHECK (! places.menuEntries.getChildFile ("swtd-sl1de.desktop").exists());
       #endif
        CHECK (! places.vst3.getChildFile ("TOOLS/SL1DE.vst3").exists());
    }

    // a program with a big data file: the small update leaves it out and P0RT4L keeps the installed one; missing or
    // damaged, the whole download is taken
    {
        std::cout << "--- small update" << std::endl;
        juce::MemoryBlock dance;
        for (int i = 0; i < 300000; ++i)
            dance.append (&i, sizeof (i));
        auto needs = juce::SHA256 (dance).toHexString().substring (0, 8);
        auto packName = "dance-" + needs + ".pack";
       #if JUCE_MAC
        const juce::String prog = "BIGONE.app/Contents/MacOS/BIGONE", packAt = "BIGONE.app/Contents/Resources/" + packName;
       #elif JUCE_WINDOWS
        const juce::String prog = "BIGONE.exe", packAt = packName;
       #else
        const juce::String prog = "BIGONE", packAt = packName;
       #endif
        auto release = [&] (const juce::String& what, bool withPack)
        {
            auto folder = root.getChildFile ("build-" + what).getChildFile ("BIGONE");
            folder.deleteRecursively();
           #if JUCE_MAC
            write (folder.getChildFile ("BIGONE.app/Contents/Info.plist"),
                   "<plist><dict><key>CFBundleIdentifier</key><string>com.swtdr34mz.bigone</string></dict></plist>");
           #endif
            write (folder.getChildFile (prog), "program " + what);
            if (withPack)
            {
                folder.getChildFile (packAt).getParentDirectory().createDirectory();
                CHECK (folder.getChildFile (packAt).replaceWithData (dance.getData(), dance.getSize()));
            }
            auto zip = root.getChildFile ("BIGONE-" + what + ".zip");
            CHECK (zipFolder (folder, zip));
            return zip;
        };
        auto entry = [&] (const juce::String& version, const juce::File& full, const juce::File& slim)
        {
            auto ref = [] (const juce::File& f) { return "\"name\": \"" + f.getFileName() + "\", \"url\": " + juce::JSON::toString (f.getFullPathName()); };
            Catalog c;
            juce::String error;
            CHECK (c.parse ("{ \"plugins\": [], \"tools\": [ { \"id\": \"BIGONE\", \"name\": \"BIGONE\", \"version\": \"" + version
                            + "\", \"files\": { \"" + thisSystem() + "\": { " + ref (full) + " } }, \"updates\": { \"" + thisSystem()
                            + "\": { " + ref (slim) + ", \"needs\": \"" + needs + "\" } } } ] }", error));
            return c.plugins[0];
        };
        auto program = [&] (const PluginInfo& p) { return juce::File (installer.find (p).launch); };
        auto text = [&] (const PluginInfo& p)
        {
           #if JUCE_MAC
            return program (p).getChildFile ("Contents/MacOS/BIGONE").loadFileAsString();
           #else
            return program (p).loadFileAsString();
           #endif
        };
        auto pack = [&] (const PluginInfo& p)
        {
           #if JUCE_MAC
            return program (p).getChildFile ("Contents/Resources").getChildFile (packName);
           #else
            return program (p).getSiblingFile (packName);
           #endif
        };
        auto whole = [&] (const PluginInfo& p) { juce::MemoryBlock b; return pack (p).loadFileAsData (b) && b == dance; };

        // new: the whole download, although there is a small one
        auto p1 = entry ("1.0", release ("full1", true), release ("small1", false));
        CHECK_OK (installer.install (p1, anyProgress));
        CHECK (text (p1) == "program full1" && whole (p1));
        // an update: the small one, the data file stays
        auto p2 = entry ("1.1", release ("full2", true), release ("small2", false));
        CHECK_OK (installer.install (p2, anyProgress));
        CHECK (text (p2) == "program small2" && whole (p2) && installer.find (p2).version == "1.1");
        // the small one is not there: the whole one
        auto gone = p2;
        gone.updates[thisSystem()].file.url = root.getChildFile ("missing.zip").getFullPathName();
        CHECK_OK (installer.install (gone, anyProgress));
        CHECK (text (p2) == "program full2" && whole (p2));
        // stopped: nothing changes
        CHECK (installer.install (p2, [] (double, const juce::String&) { return false; }).failed());
        CHECK (text (p2) == "program full2" && whole (p2));
        // the installed data file is damaged: the whole one repairs it
        pack (p2).replaceWithText ("broken");
        CHECK_OK (installer.install (p2, anyProgress));
        CHECK (text (p2) == "program full2" && whole (p2));
        CHECK_OK (installer.remove (p2));
    }

    // VST3 in folders by kind: one installed before them (right in the own folder) moves into SYNTHS; a drum machine
    // goes into DRUMS; the empty folder goes after REMOVE
    {
        std::cout << "--- VST3 folders by kind" << std::endl;
        Installer inst (data, places);
        auto a = makeRelease (root, "4.0.0", "TESTSYNTH 1", false);
        auto p = pluginOf (catalogJson ("4.0.0", a));
        CHECK_OK (inst.install (p, anyProgress));
        auto inKind = places.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3");
        CHECK (inKind.isDirectory());
        auto flat = places.vst3.getChildFile ("TESTSYNTH 1.vst3");      // (as P0RT4L 2.3 and older put it)
        CHECK (inKind.moveFileTo (flat));
        places.vst3.getChildFile ("SYNTHS").deleteFile();
        auto mf = inst.getManifestFile();
        mf.replaceWithText (mf.loadFileAsString().replace (inKind.getFullPathName().replace ("\\", "\\\\"),
                                                           flat.getFullPathName().replace ("\\", "\\\\")));
        CHECK (inst.needsMove (p));
        CHECK_OK (inst.move (p));
        CHECK (! inst.needsMove (p) && inKind.isDirectory() && ! flat.exists());
        CHECK (inst.find (p).paths.contains (inKind.getFullPathName()));

        // an update stays where the plugin is (Ableton Live finds plugins by their path), with fresh file dates
        CHECK (inKind.moveFileTo (flat));
        places.vst3.getChildFile ("SYNTHS").deleteFile();
        mf.replaceWithText (mf.loadFileAsString().replace (inKind.getFullPathName().replace ("\\", "\\\\"),
                                                           flat.getFullPathName().replace ("\\", "\\\\")));
        auto a2 = makeRelease (root, "4.1.0", "TESTSYNTH 1", false);
        auto p2 = pluginOf (catalogJson ("4.1.0", a2));
        CHECK_OK (inst.install (p2, anyProgress));
        CHECK (flat.isDirectory() && ! inKind.exists() && inst.find (p2).version == "4.1.0");
        {
            bool fresh = true;
            auto hourAgo = juce::Time::getCurrentTime() - juce::RelativeTime::hours (1);
            for (auto& c : flat.findChildFiles (juce::File::findFiles, true))
                fresh = fresh && c.getLastModificationTime() > hourAgo;
            CHECK (fresh);
        }
        CHECK (inst.find (p2).paths.contains (flat.getFullPathName()));
        CHECK_OK (inst.remove (p2));
        CHECK (! places.vst3.getChildFile ("SYNTHS").exists());

        auto d = pluginOf (catalogJson ("4.0.0", a));
        d.category = "drum";
        CHECK (places.targetFor (Kind::vst3, d) == places.vst3.getChildFile ("DRUMS"));
        d.category = "fx";
        CHECK (places.targetFor (Kind::vst3, d) == places.vst3.getChildFile ("FX"));
        if (formatsHere().size() > 1)
            CHECK (places.targetFor (formatsHere()[1], d) == places.folderFor (formatsHere()[1]));     // (AU, LV2: right in their folder)
    }

    // installed by an older P0RT4L into a folder it no longer uses (Windows 1.0/1.1: the user's own VST3 folder): moved
    {
        std::cout << "--- move from the old folder" << std::endl;
        auto oldFolder = root.getChildFile ("old/VST3");
        auto pl2 = places;
        pl2.vst3 = oldFolder;
        Installer before (data, pl2);
        auto a = makeRelease (root, "3.0.0", "TESTSYNTH 1", false);
        auto p = pluginOf (catalogJson ("3.0.0", a));
        CHECK_OK (before.install (p, anyProgress));
        CHECK (oldFolder.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").isDirectory());

        auto pl3 = places;
        pl3.alsoLook.add (oldFolder);
        pl3.moveFrom = { oldFolder };
        Installer now (data, pl3);
        CHECK (now.needsMove (p));
        CHECK (now.find (p).any());
        CHECK_OK (now.move (p));
        CHECK (! now.needsMove (p));
        CHECK (! oldFolder.getChildFile ("TESTSYNTH 1.vst3").exists());
        CHECK (places.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").isDirectory());
        auto i = now.find (p);
        CHECK (i.byHub && i.version == "3.0.0" && i.paths.contains (places.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").getFullPathName()));
        CHECK_OK (now.remove (p));
        CHECK (! now.find (p).any());
    }

    // no download for this system
    {
        auto p = pluginOf (catalogJson ("1.0.0", root.getChildFile ("x.zip")));
        p.files.clear();
        CHECK (installer.install (p, anyProgress).failed());
    }

   #if ! JUCE_WINDOWS
    // a copy in a system folder P0RT4L may not change (put there by hand, or by a .pkg "for all users"): removed with
    // the administrator's permission (a stand-in for the system's question here), or a clear message when it is refused
    {
        std::cout << "--- system folder" << std::endl;
        auto a = makeRelease (root, "2.0.0", "TESTSYNTH 1", false);
        auto p = pluginOf (catalogJson ("2.0.0", a));
        auto inSystem = system.getChildFile ("TESTSYNTH 1.vst3");
        makeBundle (system, inSystem.getFileName(), Kind::vst3, "2.0.0");
        ::chmod (system.getFullPathName().toRawUTF8(), 0555);
        auto probe = system.getChildFile (".probe");
        bool locked = ! probe.create();
        probe.deleteFile();
        if (! locked)
            std::cout << "(running as an administrator: the folder cannot be locked, skipped)" << std::endl;
        else
        {
            CHECK (installer.find (p).paths.contains (inSystem.getFullPathName()));
            CHECK (Installer::needsAdmin (installer.find (p).paths));

            // refused: still there, and the message says why
            juce::StringArray asked;
            installer.deleteAsAdmin = [&] (const juce::StringArray& paths, const juce::String&)
            {
                asked = paths;
                return juce::Result::fail ("User canceled.");
            };
            auto r = installer.remove (p);
            CHECK (r.failed() && r.getErrorMessage().contains ("permission"));
            CHECK (asked == juce::StringArray (inSystem.getFullPathName()));
            CHECK (inSystem.exists());

            // allowed: gone
            installer.deleteAsAdmin = [&] (const juce::StringArray& paths, const juce::String&)
            {
                ::chmod (system.getFullPathName().toRawUTF8(), 0755);
                for (auto& path : paths)
                    juce::File (path).deleteRecursively();
                ::chmod (system.getFullPathName().toRawUTF8(), 0555);
                return juce::Result::ok();
            };
            CHECK_OK (installer.remove (p));
            CHECK (! inSystem.exists());
            CHECK (! installer.find (p).any());
        }
        ::chmod (system.getFullPathName().toRawUTF8(), 0755);
        installer.deleteAsAdmin = nullptr;
    }
   #endif

   #if ! JUCE_WINDOWS
    // right in VST3 (an older P0RT4L, a .pkg) and owned by the system: the folder is writable (an admin on the Mac), the
    // bundle's insides are not. Not half emptied by hand, but replaced with the administrator's permission
    {
        std::cout << "--- old copy owned by the system" << std::endl;
        auto base = places.vst3.getParentDirectory();
        auto pl = places;
        pl.alsoLook.add (base);
        Installer inst (data, pl);
        auto a = makeRelease (root, "2.1.0", "TESTSYNTH 1", false);
        auto p = pluginOf (catalogJson ("2.1.0", a));
        auto old = base.getChildFile ("TESTSYNTH 1.vst3");
        makeBundle (base, old.getFileName(), Kind::vst3, "2.0.0");
        auto contents = old.getChildFile ("Contents");
        ::chmod (contents.getFullPathName().toRawUTF8(), 0555);
        if (canWriteIn (contents))
            std::cout << "(running as an administrator: skipped)" << std::endl;
        else
        {
            CHECK (inst.find (p).paths.contains (old.getFullPathName()));
            CHECK (Installer::needsAdmin (inst.find (p).paths));
            juce::StringArray asked;
            inst.deleteAsAdmin = [&] (const juce::StringArray& paths, const juce::String&)
            {
                asked = paths;
                ::chmod (contents.getFullPathName().toRawUTF8(), 0755);
                for (auto& path : paths)
                    juce::File (path).deleteRecursively();
                return juce::Result::ok();
            };
            CHECK_OK (inst.install (p, anyProgress));
            CHECK (asked == juce::StringArray (old.getFullPathName()));
            CHECK (! old.exists());
            CHECK (pl.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").isDirectory());
            CHECK_OK (inst.remove (p));
            CHECK (! inst.find (p).any());
        }
        ::chmod (contents.getFullPathName().toRawUTF8(), 0755);
        old.deleteRecursively();
    }
   #endif

   #if ! JUCE_WINDOWS
    {   // INSTALL formats: only the ones ticked; an update leaves a format no longer ticked alone; removed by itself
        std::cout << "--- formats" << std::endl;
        auto fhome = root.getChildFile ("fhome");
        fhome.createDirectory();
        auto pl = Places::defaults (fhome);
        Installer inst (root.getChildFile ("fdata"), pl);
        auto other = formatsHere()[1];
        CHECK (formatsFrom ("VST3, " + kindName (other)) == juce::Array<Kind> ({ Kind::vst3, other }));
        CHECK (formatsText ({ Kind::vst3, other }) == "VST3," + kindName (other));
        CHECK (kindOfPath ("/x/A.vst3") == Kind::vst3 && kindOfPath ("/x/A" + extOf (other)) == other && kindOfPath ("/x/A") == Kind::app);

        inst.setFormats ({ Kind::vst3 });
        auto a = makeRelease (root, "3.0.0", "TESTSYNTH 1", false);
        auto p = pluginOf (catalogJson ("3.0.0", a));
        CHECK_OK (inst.install (p, anyProgress));
        CHECK (pl.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").isDirectory());
        CHECK (! pl.folderFor (other).getChildFile ("TESTSYNTH 1" + extOf (other)).exists());
        CHECK (inst.find (p).paths.size() == 1);

        // both ticked: both installed
        inst.setFormats ({ Kind::vst3, other });
        CHECK_OK (inst.install (p, anyProgress));
        CHECK (inst.find (p).paths.size() == 2);
        CHECK (inst.installedKinds().size() == 2);

        // the other one unticked and kept: the update does not touch it, it stays known
        inst.setFormats ({ Kind::vst3 });
        auto a2 = makeRelease (root, "3.1.0", "TESTSYNTH 1", false);
        auto p2 = pluginOf (catalogJson ("3.1.0", a2));
        CHECK_OK (inst.install (p2, anyProgress));
        auto kept = pl.folderFor (other).getChildFile ("TESTSYNTH 1" + extOf (other));
        CHECK (kept.isDirectory() && bundleVersion (pl.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3")) == "3.1.0");
        CHECK (inst.find (p2).paths.size() == 2 && inst.find (p2).version == "3.1.0");

        // removed in that format only
        CHECK_OK (inst.remove (p2, { other }));
        CHECK (! kept.exists() && pl.vst3.getChildFile ("SYNTHS/TESTSYNTH 1.vst3").isDirectory());
        CHECK (inst.find (p2).paths.size() == 1 && inst.find (p2).byHub);
        CHECK (inst.installedKinds() == juce::Array<Kind> ({ Kind::vst3 }));

        // a download without a ticked format: says so, installs nothing
        inst.setFormats ({ Kind::clap });
        auto r = inst.install (p2, anyProgress);
        CHECK (r.failed() && r.getErrorMessage().contains ("INSTALL"));
    }
   #endif

    root.deleteRecursively();
    {   // a renamed plugin ("was"): what is installed under the old name becomes the new one's, once
        Catalog c;
        juce::String error;
        CHECK (c.parse ("{ \"format\": 1, \"hub\": {}, \"plugins\": [ { \"id\": \"NEW-1\", \"name\": \"NEW 1\","
                        " \"was\": [\"OLD-1\"], \"version\": \"1.0.0\", \"files\": {} } ] }", error));
        CHECK (c.plugins.size() == 1 && c.plugins.front().was.contains ("OLD-1"));
        installer.getManifestFile().getParentDirectory().createDirectory();
        installer.getManifestFile().replaceWithText ("{ \"OLD-1\": { \"version\": \"0.9\", \"paths\": [] } }");
        installer.adoptRenamed (c.plugins);
        auto after = juce::JSON::parse (installer.getManifestFile());
        CHECK (after.hasProperty ("NEW-1") && ! after.hasProperty ("OLD-1"));
        CHECK (after["NEW-1"]["version"].toString() == "0.9");
        for (int n = 1; n <= 40; ++n)     /* many installed: adding the new name moves the list (a crash at the start in 2.8) */
        {
            juce::String m = "{ \"OLD-1\": { \"version\": \"0.9\", \"paths\": [] }";
            for (int k = 0; k < n; ++k)
                m << ", \"P" << k << "\": { \"version\": \"1.0\", \"paths\": [] }";
            installer.getManifestFile().replaceWithText (m + " }");
            installer.adoptRenamed (c.plugins);
            auto a = juce::JSON::parse (installer.getManifestFile());
            CHECK (a["NEW-1"]["version"].toString() == "0.9" && ! a.hasProperty ("OLD-1"));
        }
    }

    {   // the background: what is news in the list, told once only; starting with the computer
        std::cout << "--- news" << std::endl;
        auto list = [] (const juce::String& plugins)
        {
            Catalog c;
            juce::String error;
            c.parse ("{ \"format\": 1, \"hub\": {}, \"plugins\": [" + plugins + "] }", error);
            return c;
        };
        auto one = [] (const char* id, const char* version, const char* was = "")
        {
            return juce::String ("{ \"id\": \"") + id + "\", \"name\": \"" + juce::String (id).replace ("-", " ") + "\", \"version\": \""
                   + version + "\", \"was\": [" + (juce::String (was).isEmpty() ? juce::String() : "\"" + juce::String (was) + "\"") + "], \"files\": {} }";
        };
        juce::StringArray known, told;
        std::map<juce::String, juce::String> installed { { "TREEGONE", "1.10.0" } };
        // the first time: every plugin only remembered; an update of an installed one is news
        auto news = findNews (list (one ("TREEGONE", "1.11.0") + "," + one ("OASE", "1.0.0")), installed, known, told, true, true);
        CHECK (news.size() == 1 && news[0].update && news[0].id == "TREEGONE" && known.size() == 2);
        CHECK (newsText (news) == "TREEGONE 1.11.0 is out");
        // the same list again: nothing (told once)
        news = findNews (list (one ("TREEGONE", "1.11.0") + "," + one ("OASE", "1.0.0")), installed, known, told, true, true);
        CHECK (news.empty());
        // a new plugin, one without a release yet (not news), a renamed one (not new) and a newer TREEGONE
        news = findNews (list (one ("TREEGONE", "1.12.0") + "," + one ("OASE", "1.0.0") + "," + one ("HOLYMOLY", "1.0.0") + ","
                               + one ("SOON", "") + "," + one ("OASE-2", "2.0.0", "OASE")), installed, known, told, true, true);
        CHECK (news.size() == 2 && news[0].update && news[0].id == "TREEGONE" && news[1].id == "HOLYMOLY" && ! news[1].update);
        CHECK (newsText (news) == "TREEGONE 1.12.0 is out\nNew: HOLYMOLY");
        CHECK (told.size() == 1 && told[0] == "TREEGONE@1.12.0");
        CHECK (! known.contains ("SOON") && known.contains ("OASE-2"));
        // switched off: remembered, not told (and not told later either)
        installed["OASE"] = "0.9.0";
        news = findNews (list (one ("OASE", "1.0.0") + "," + one ("NEWER", "1.0.0")), installed, known, told, false, false);
        CHECK (news.empty() && told.contains ("OASE@1.0.0") && known.contains ("NEWER"));
        news = findNews (list (one ("OASE", "1.0.0") + "," + one ("NEWER", "1.0.0")), installed, known, told, true, true);
        CHECK (news.empty());
        // a version not known, or installed newer: no update
        installed["X"] = "";
        installed["Y"] = "2.0.0";
        news = findNews (list (one ("X", "1.0.0") + "," + one ("Y", "1.0.0")), installed, known, told, true, false);
        CHECK (news.empty());
        // many at once: shortened
        std::vector<NewsItem> many { { "A", "A", "1", true }, { "B", "B", "1", false }, { "C", "C", "1", false }, { "D", "D", "1", false } };
        CHECK (newsText (many) == "A 1 is out\nNew: B\nand 2 more");

       #if ! JUCE_WINDOWS
        auto fakeHome = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("p0rt4l-autostart-test");
        fakeHome.deleteRecursively();
        CHECK (! startsWithComputer (fakeHome));
        CHECK (setStartWithComputer (true, juce::File ("/opt/P0RT4L/P0RT4L"), fakeHome));
        CHECK (startsWithComputer (fakeHome));
       #if JUCE_MAC
        auto entry = fakeHome.getChildFile ("Library/LaunchAgents/com.swtdr34mz.p0rt4l.plist").loadFileAsString();
        CHECK (entry.contains ("<string>/opt/P0RT4L/P0RT4L</string>") && entry.contains ("<string>--tray</string>"));
       #else
        auto entry = fakeHome.getChildFile (".config/autostart/p0rt4l.desktop").loadFileAsString();
        CHECK (entry.contains ("Exec=\"/opt/P0RT4L/P0RT4L\" --tray") || juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {}).isNotEmpty());
       #endif
        CHECK (setStartWithComputer (false, {}, fakeHome) && ! startsWithComputer (fakeHome));
        fakeHome.deleteRecursively();
       #endif
    }

    {   // one plugin, one copy: an old version beside it, an old name, a copy in another folder - all but the one in
        // P0RT4L's folder are extra; removeCopies takes them, the keeper stays. (FL Studio listed such twins twice.)
        root.deleteRecursively();
        auto home2 = root.getChildFile ("home2"), other = root.getChildFile ("other/VST3");
        home2.createDirectory();
        other.createDirectory();
        auto pl = Places::defaults (home2);
        pl.alsoLook = { other, pl.vst3.getParentDirectory() };
        Installer in2 (root.getChildFile ("data2"), pl);
        Catalog c;
        juce::String error;
        CHECK (c.parse ("{ \"format\": 1, \"hub\": {}, \"plugins\": [ { \"id\": \"NEW-1\", \"name\": \"NEW 1\","
                        " \"was\": [\"OLD-1\"], \"version\": \"1.2.0\", \"files\": {} } ] }", error));
        auto& p = c.plugins.front();
        makeBundle (pl.vst3, "NEW 1.vst3", Kind::vst3, "1.2.0");                       // the keeper
        makeBundle (pl.vst3.getParentDirectory(), "NEW 1.vst3", Kind::vst3, "1.3.0");  // newer, but outside SWTDR34MZ
        makeBundle (other, "OLD 1.vst3", Kind::vst3, "1.0.0");                          // the old name, elsewhere
        auto extra = in2.extraCopies (p);
        CHECK (extra.size() == 2 && ! extra.contains (pl.vst3.getChildFile ("NEW 1.vst3").getFullPathName()));
        CHECK (in2.removeCopies (p, extra).wasOk());
        CHECK (pl.vst3.getChildFile ("NEW 1.vst3").exists() && ! other.getChildFile ("OLD 1.vst3").exists()
               && ! pl.vst3.getParentDirectory().getChildFile ("NEW 1.vst3").exists());
        CHECK (in2.extraCopies (p).isEmpty());
        // no copy in P0RT4L's folder: the newest of the others stays
        makeBundle (other, "OLD 1.vst3", Kind::vst3, "1.0.0");
        pl.vst3.getChildFile ("NEW 1.vst3").deleteRecursively();
        makeBundle (pl.vst3.getParentDirectory(), "NEW 1.vst3", Kind::vst3, "1.3.0");
        auto extra2 = in2.extraCopies (p);
        CHECK (extra2.size() == 1 && extra2[0] == other.getChildFile ("OLD 1.vst3").getFullPathName());
        // the same bundle under a second spelling (Windows/Mac: other case; here: a linked folder) is no copy -
        // 1.7.0-1.8.3 took it for one and deleted the plugin it kept
       #if ! JUCE_WINDOWS
        other.getChildFile ("OLD 1.vst3").deleteRecursively();
        pl.vst3.getParentDirectory().getChildFile ("NEW 1.vst3").deleteRecursively();
        makeBundle (pl.vst3, "NEW 1.vst3", Kind::vst3, "1.2.0");
        auto linked = root.getChildFile ("linked/VST3");
        linked.getParentDirectory().createDirectory();
        CHECK (pl.vst3.createSymbolicLink (linked, true));
        auto pl3 = pl;
        pl3.alsoLook = { linked };
        Installer in3 (root.getChildFile ("data2"), pl3);
        CHECK (in3.find (p).paths.size() == 1);
        CHECK (in3.extraCopies (p).isEmpty());
        CHECK (pl.vst3.getChildFile ("NEW 1.vst3").exists());
       #endif
        root.deleteRecursively();
    }

    std::cout << checks - failures << " / " << checks << " checks passed" << std::endl;
    return failures == 0 ? 0 : 1;
}
