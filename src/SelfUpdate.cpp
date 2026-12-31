#include "SelfUpdate.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <unistd.h>
 #include <cerrno>
 #include <cstring>
 #include <cstdio>
#endif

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

// all leftovers: <name>.old, <name>.old1, <name>.old2 ... (an .old that was still locked got a new number)
void cleanUpAfterUpdate()
{
    auto app = runningApp();
    for (auto& f : app.getParentDirectory().findChildFiles (juce::File::findFilesAndDirectories, false,
                                                             app.getFileName() + ".old*"))
        f.deleteRecursively();
   #if JUCE_MAC
    app.getSiblingFile (app.getFileName() + ".new").deleteRecursively();   // (up to 3.2 an update that failed left it there)
   #endif
}

// rename with the system's own reason when it does not work (for the banner)
static bool renameTo (const juce::File& from, const juce::File& to, juce::String& why)
{
   #if JUCE_WINDOWS
    if (MoveFileExW (from.getFullPathName().toWideCharPointer(), to.getFullPathName().toWideCharPointer(),
                     MOVEFILE_REPLACE_EXISTING))
        return true;
    auto e = GetLastError();
    why = e == ERROR_ACCESS_DENIED ? "access denied" : e == ERROR_SHARING_VIOLATION ? "the file is in use"
                                                                                    : "Windows error " + juce::String ((int) e);
   #else
    if (std::rename (from.getFullPathName().toRawUTF8(), to.getFullPathName().toRawUTF8()) == 0)
        return true;
    why = std::strerror (errno);
   #endif
    return false;
}

// the running one steps aside: to <name>.old, or to .old1, .old2 ... when an old leftover is still locked
// (a virus scanner or the last P0RT4L still quitting); a few tries, because scanners let go after a moment
static bool stepAside (const juce::File& app, juce::File& usedOld, juce::String& why)
{
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        for (int n = 0; n < 10; ++n)
        {
            auto old = n == 0 ? oldOf (app) : app.getSiblingFile (app.getFileName() + ".old" + juce::String (n));
            if (old.exists())
                old.deleteRecursively();
            if (old.exists() && n < 9)
                continue;     // (still locked: next name)
            if (renameTo (app, old, why))
            {
                usedOld = old;
                return true;
            }
            break;
        }
        juce::Thread::sleep (400);
    }
    return false;
}

static juce::String quoted (const juce::String& s) { return "\"" + s + "\""; }

// Plan B when the running one cannot step aside: the new one waits next to it as <name>.new, and a small script
// swaps the two as soon as this P0RT4L has quit, then starts the new one. Returns the script (what to start).
static juce::File writeSwapScript (const juce::File& fresh, const juce::File& app, juce::String& why)
{
    auto waiting = app.getSiblingFile (app.getFileName() + ".new");
    waiting.deleteRecursively();
    if (! moveOrCopy (fresh, waiting))
    {
        why = "could not put the new P0RT4L next to the old one";
        return {};
    }
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory);
   #if JUCE_WINDOWS
    auto pid = juce::String ((int) GetCurrentProcessId());
    auto script = dir.getNonexistentChildFile ("p0rt4l-update", ".cmd");
    juce::String s;
    s << "@echo off\r\n"
      << ":wait\r\n"
      << "tasklist /FI \"PID eq " << pid << "\" 2>nul | find \"" << pid << "\" >nul && (ping -n 2 127.0.0.1 >nul & goto wait)\r\n"
      << "set n=0\r\n"
      << ":swap\r\n"
      << "move /Y " << quoted (waiting.getFullPathName()) << " " << quoted (app.getFullPathName()) << " >nul 2>&1\r\n"
      << "if errorlevel 1 (set /a n+=1 & ping -n 2 127.0.0.1 >nul & if %n% lss 20 goto swap)\r\n"
      << "start \"\" " << quoted (app.getFullPathName()) << " %*\r\n"
      << "(goto) 2>nul & del \"%~f0\"\r\n";
   #else
    auto pid = juce::String ((int) getpid());
    auto script = dir.getNonexistentChildFile ("p0rt4l-update", ".sh");
    juce::String s;
    s << "#!/bin/sh\n"
      << "while kill -0 " << pid << " 2>/dev/null; do sleep 0.5; done\n"
      << "rm -rf " << quoted (app.getFullPathName()) << "\n"
      << "mv " << quoted (waiting.getFullPathName()) << " " << quoted (app.getFullPathName()) << "\n"
      << "chmod +x " << quoted (app.getFullPathName()) << "\n"
      << quoted (app.getFullPathName()) << " \"$@\" &\n"
      << "rm -f \"$0\"\n";
   #endif
    if (! script.replaceWithText (s))
    {
        waiting.deleteRecursively();
        why = "could not write the update helper";
        return {};
    }
   #if ! JUCE_WINDOWS
    script.setExecutePermission (true);
   #endif
    return script;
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

    if (! mayReplace (app))
        if (auto r = takeOver (app); r.failed())
            return juce::Result::fail ("P0RT4L may not replace itself (" + r.getErrorMessage() + "). Try again, or download the new one.");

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
    juce::String why;
    juce::File old;
    if (! stepAside (app, old, why))
    {
       #if JUCE_MAC
        // (no plan B here: the Mac ends a helper script together with the app that started it, so nothing would come back)
        return juce::Result::fail ("Could not replace the running P0RT4L (" + why + ").");
       #endif
        // Plan B: swapped right after this P0RT4L has quit
        auto script = writeSwapScript (fresh, app, why);
        if (script == juce::File())
            return juce::Result::fail ("Could not replace the running P0RT4L (" + why + ").");
        installed = script;
        return juce::Result::ok();
    }
    if (! moveOrCopy (fresh, app))
    {
        renameTo (old, app, why);   // (back as it was)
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
    // Plan B: the swap script, which starts the new one itself once this one has quit
    if (installed.hasFileExtension ("cmd"))
        cmd = { "cmd.exe", "/c", installed.getFullPathName(), "--updated" };
    else if (installed.hasFileExtension ("sh"))
        cmd = { "/bin/sh", installed.getFullPathName(), "--updated" };
    if (! cmd.isEmpty())
    {
        cmd.addArray (a);
        juce::ChildProcess cp;
        return cp.start (cmd, 0);
    }
   #if JUCE_MAC
    // this P0RT4L only quits when the Mac says that the new one has started
    cmd = { "/usr/bin/open", "-n", installed.getFullPathName(), "--args", "--updated" };
    cmd.addArray (a);
    for (int i = 0; i < 3; ++i, juce::Thread::sleep (1000))
        if (runTool (cmd, 30000).wasOk())
            return true;
    return false;
   #else
    cmd = { installed.getFullPathName(), "--updated" };
    cmd.addArray (a);
    juce::ChildProcess cp;
    return cp.start (cmd, 0);
   #endif
}
} // namespace p0rt4l
