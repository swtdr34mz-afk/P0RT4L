#include "SelfUpdate.h"

namespace p0rt4l
{
juce::File runningApp()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::currentApplicationFile);   // the .app
   #else
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile);
   #endif
}

static juce::File oldOf (const juce::File& app)
{
    return app.getSiblingFile (app.getFileName() + ".old");
}

void cleanUpAfterUpdate()
{
    auto old = oldOf (runningApp());
    if (old.exists())
        old.deleteRecursively();
}

// the new program in what came out of the archive
static juce::File findNew (const juce::File& dir, const juce::File& app)
{
   #if JUCE_MAC
    auto want = juce::String ("P0RT4L.app");
    for (auto& f : dir.findChildFiles (juce::File::findDirectories, true, "*.app"))
        if (f.getFileName().equalsIgnoreCase (want) && ! f.getFullPathName().contains ("__MACOSX"))
            return f;
   #else
    auto want = app.getFileName();     // P0RT4L.exe / P0RT4L
    for (auto& f : dir.findChildFiles (juce::File::findFiles, true))
        if (f.getFileName().equalsIgnoreCase (want) || f.getFileName().equalsIgnoreCase ("P0RT4L.exe") || f.getFileName() == "P0RT4L")
            return f;
   #endif
    return {};
}

juce::Result updateSelf (const FileRef& file, const juce::File& work, const juce::File& app, const Progress& progress,
                         juce::File& installed)
{
    if (file.isEmpty())
        return juce::Result::fail ("There is no download of the new P0RT4L for this system.");
    // in a protected folder (C:\Program Files ...): Windows is asked once to let P0RT4L write there, then never again
    if (! canWriteIn (app.getParentDirectory()) && ! askForWriteRights (app.getParentDirectory()))
        return juce::Result::fail ("P0RT4L may not change the folder it is in (" + app.getParentDirectory().getFullPathName()
                                   + "). Allow it when Windows asks, or move P0RT4L to another folder.");

    work.deleteRecursively();
    work.createDirectory();
    struct Cleanup { juce::File f; ~Cleanup() { f.deleteRecursively(); } } cleanup { work };

    auto archive = work.getChildFile (juce::File::createLegalFileName (file.name.isNotEmpty() ? file.name : juce::URL (file.url).getFileName()));
    auto r = download (file.url, archive, progress);
    if (r.failed())
        return r;
    progress (0.85, "Unpacking");
    auto unpacked = work.getChildFile ("x");
    r = extract (archive, unpacked);
    if (r.failed())
        return juce::Result::fail ("Could not unpack the new P0RT4L: " + r.getErrorMessage());
    auto fresh = findNew (unpacked, app);
    if (! fresh.exists())
        return juce::Result::fail ("The download has no P0RT4L for this system in it.");

    progress (0.95, "Replacing");
    // the running one steps aside (a rename is allowed while it runs), the new one takes its place
    auto old = oldOf (app);
    old.deleteRecursively();
    if (! app.moveFileTo (old))
        return juce::Result::fail ("Could not move the running P0RT4L aside.");
    if (! moveOrCopy (fresh, app))
    {
        old.moveFileTo (app);   // (back as it was)
        return juce::Result::fail ("Could not put the new P0RT4L in place.");
    }
   #if JUCE_MAC
    runTool ({ "/usr/bin/xattr", "-dr", "com.apple.quarantine", app.getFullPathName() });
   #elif ! JUCE_WINDOWS
    app.setExecutePermission (true);
   #endif
    installed = app;
    return juce::Result::ok();
}

bool startUpdated (const juce::File& installed, const juce::StringArray& args)
{
    juce::StringArray a;
    for (int i = 0; i < args.size(); ++i)
    {
        if (args[i] == "--updated")
            continue;
        if (args[i] == "--install")   // (the tests' installs ran already)
        {
            ++i;
            continue;
        }
        a.add (args[i]);
    }
    juce::StringArray cmd;
   #if JUCE_MAC
    cmd = { "/usr/bin/open", "-n", installed.getFullPathName(), "--args", "--updated" };
   #else
    cmd = { installed.getFullPathName(), "--updated" };
   #endif
    cmd.addArray (a);
    juce::ChildProcess cp;
    return cp.start (cmd, 0);
}
} // namespace p0rt4l
