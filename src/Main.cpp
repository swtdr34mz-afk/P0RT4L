// P0RT4L - the swtdr34mz plugin hub.
//
// Options (for testing; normally none are needed):
//   --catalog <url or file>   another hub.json (default https://swtdr34mz-afk.github.io/hub.json)
//   --home <folder>           a made-up home folder: the plugins go into its plugin folders
//   --data <folder>           another settings folder
//   --shot <file.png>         a picture of the window once the list and pictures are there, then quit
//   --tab all|installed|updates|folders   (with --shot; folders: the FOLDERS window)
//   --install ID,ID           install these plugins at the start (the tests)
//   --tray                    start without a window, in the background (how it starts with the computer)
#include "MainComponent.h"
#include "SelfUpdate.h"
#include "Tray.h"
#include "Watch.h"

namespace p0rt4l
{
// where P0RT4L keeps its settings and lists. Linux: $XDG_DATA_HOME/P0RT4L (~/.local/share/P0RT4L), not a folder
// right in the home folder (JUCE's default); an old ~/P0RT4L moves over once
static juce::File defaultDataFolder (const juce::PropertiesFile::Options& po)
{
   #if JUCE_LINUX || JUCE_BSD
    auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    auto xdg = juce::SystemStats::getEnvironmentVariable ("XDG_DATA_HOME", {});
    auto base = xdg.startsWithChar ('/') ? juce::File (xdg) : home.getChildFile (".local/share");
    auto dir = base.getChildFile ("P0RT4L");
    auto old = home.getChildFile ("P0RT4L");
    if (old.isDirectory() && ! dir.exists())
    {
        base.createDirectory();
        if (! old.moveFileTo (dir) && old.copyDirectoryTo (dir))
            old.deleteRecursively();
    }
    return dir;
   #else
    return po.getDefaultFile().getParentDirectory();
   #endif
}

class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (const Options& options, juce::PropertiesFile& s, bool hidden)
        : DocumentWindow ("P0RT4L", colours::bg, DocumentWindow::allButtons), settings (s)
    {
        setUsingNativeTitleBar (true);
        content = new MainComponent (options, settings);
        setContentOwned (content, false);
        setResizable (true, true);
        setResizeLimits (1140, 560, 10000, 10000);

        // the size and place from last time
        auto state = settings.getValue ("window");
        if (options.shot != juce::File() || state.isEmpty() || ! restoreWindowStateFromString (state))
            centreWithSize (1180, 860);
        if (hidden)
            toBackground();
        else
            setVisible (true);
    }

    // the window closed, P0RT4L stays (Windows: the tray; Mac: the menu bar, no Dock icon; Linux: minimised, as not
    // every desktop has a tray)
    void toBackground()
    {
       #if JUCE_LINUX || JUCE_BSD
        setVisible (true);
        setMinimised (true);
       #else
        setVisible (false);
       #endif
       #if JUCE_MAC
        juce::Process::setDockIconVisible (false);
       #endif
        content->setInBackground (true);
    }

    void fromBackground (const juce::String& pluginId)
    {
       #if JUCE_MAC
        juce::Process::setDockIconVisible (true);
       #endif
        content->setInBackground (false);
        setVisible (true);
        setMinimised (false);
        toFront (true);
        juce::Process::makeForegroundProcess();
        if (pluginId.isNotEmpty())
            content->showPlugin (pluginId);
    }

    bool isInBackground() const { return ! isVisible() || isMinimised(); }
    MainComponent& getContent() { return *content; }
    void activeWindowStatusChanged() override
    {
        DocumentWindow::activeWindowStatusChanged();
        if (isActiveWindow() && content != nullptr)
            content->checkIfStale();
    }
    std::function<void()> onClose;

    void saveState()
    {
        settings.setValue ("window", getWindowStateAsString());
        settings.saveIfNeeded();
    }

    void closeButtonPressed() override
    {
        if (onClose)
            onClose();
        else
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    void minimisationStateChanged (bool minimised) override
    {
        if (content != nullptr && ! minimised)
            content->setInBackground (false);
    }

    void moved() override { DocumentWindow::moved(); remember(); }
    void resized() override { DocumentWindow::resized(); remember(); }

    bool isBusy() const { return content != nullptr && content->isBusy(); }

private:
    void remember()
    {
        if (isShowing() && ! isMinimised())
            settings.setValue ("window", getWindowStateAsString());
    }

    juce::PropertiesFile& settings;
    MainComponent* content = nullptr;
};

class App : public juce::JUCEApplication, private juce::Timer
{
public:
    const juce::String getApplicationName() override { return "P0RT4L"; }
    const juce::String getApplicationVersion() override { return P0RT4L_VERSION_STRING; }
    // (the updated P0RT4L may start while the old one is still quitting)
    bool moreThanOneInstanceAllowed() override
    {
        auto c = getCommandLineParameters();
        return c.contains ("--updated") || c.contains ("--elevated-");
    }

    void initialise (const juce::String& commandLine) override
    {
        auto args = juce::StringArray::fromTokens (commandLine, true);
        for (auto& a : args)
            a = a.unquoted();
        args.removeEmptyStrings();
        if (commandLine.contains ("--elevated-"))
        {
            // (Windows: started "as administrator" by the running P0RT4L to copy or delete one plugin; no window)
            setApplicationReturnValue (elevatedCommand (args).wasOk() ? 0 : 1);
            quit();
            return;
        }
        if (args.contains ("--updated") && ! claimAfterUpdate())
            return;
        cleanUpAfterUpdate();
        auto value = [&args] (const char* name) { auto i = args.indexOf (name); return i >= 0 ? args[i + 1] : juce::String(); };

        juce::PropertiesFile::Options po;
        po.applicationName = "P0RT4L";
        po.folderName = "P0RT4L";
        po.filenameSuffix = "settings";
        po.osxLibrarySubFolder = "Application Support";
        po.storageFormat = juce::PropertiesFile::storeAsXML;

        Options o;
        if (auto c = value ("--catalog"); c.isNotEmpty()) o.catalogUrl = c;
        if (auto h = value ("--home"); h.isNotEmpty()) o.home = juce::File (h);
        if (auto s = value ("--shot"); s.isNotEmpty()) o.shot = juce::File::getCurrentWorkingDirectory().getChildFile (s);
        o.shotTab = value ("--tab");
        o.autoInstall = value ("--install");
        o.args = args;
        o.updated = args.contains ("--updated");
        if (auto d = value ("--data"); d.isNotEmpty())
            o.data = juce::File::getCurrentWorkingDirectory().getChildFile (d);
        else
            o.data = defaultDataFolder (po);
        o.data.createDirectory();
        settings = std::make_unique<juce::PropertiesFile> (o.data.getChildFile ("P0RT4L.settings"), po);

        look = std::make_unique<Look>();
        juce::LookAndFeel::setDefaultLookAndFeel (look.get());
        tooltips = std::make_unique<juce::TooltipWindow> (nullptr, 600);
        // --tray (starting with the computer): no window, if running in the background is on
        bool hidden = args.contains ("--tray") && o.shot == juce::File() && settings->getBoolValue (background::keep, false);
        window = std::make_unique<MainWindow> (o, *settings, hidden);
        window->onClose = [this] { closeWindow(); };
        auto& content = window->getContent();
        content.onFreshList = [this] (bool ok) { listArrived (ok); };
        content.onBackgroundChanged = [this] { applyBackground(); };
        home = o.home;
        applyBackground();
    }

    // After a self-update this P0RT4L was started while the old one was still quitting, so JUCE did not make it "the
    // running P0RT4L" - a later start did not find it and opened a second one (two tray icons). So: wait until the
    // old one is gone (up to 20 s), then claim it. (If it never goes: run on as before rather than not at all.)
    bool claimAfterUpdate()
    {
        auto until = juce::Time::getMillisecondCounter() + 20000;
        for (;;)
        {
            {
                juce::InterProcessLock probe ("juceAppLock_" + getApplicationName());
                if (probe.enter (0))
                {
                    probe.exit();
                    break;
                }
            }
            if (juce::Time::getMillisecondCounter() > until)
                return true;
            juce::Thread::sleep (200);
        }
        if (sendCommandLineToPreexistingInstance())
        {
            quit();     // (another P0RT4L was started meanwhile: that one stays)
            return false;
        }
        return true;
    }

    // the settings of the background: the tray icon, starting with the computer
    void applyBackground()
    {
        auto keep = settings->getBoolValue (background::keep, false);
        if (keep && tray == nullptr)
            tray = std::make_unique<TrayIcon> ([this] (const juce::String& id) { if (window != nullptr) window->fromBackground (id); },
                                               [this] { checkNow(); },
                                               [this] { quitFromTray(); });
        else if (! keep)
            tray.reset();
        // (written again at every start: the program may have moved)
        auto autostart = keep && settings->getBoolValue (background::autostart, false);
        if (autostart || startsWithComputer (home))
            setStartWithComputer (autostart, runningApp(), home);
        if (keep)
            startTimer (checkEvery);
        else
            stopTimer();
    }

    // the window's close button: into the background, or quit (asked once)
    void closeWindow()
    {
        if (! settings->getBoolValue (background::asked, false))
        {
           #if JUCE_MAC
            juce::String where = "in the menu bar";
           #elif JUCE_WINDOWS
            juce::String where = "in the tray";
           #else
            juce::String where = "in the background";
           #endif
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withTitle ("KEEP RUNNING?")
                                              .withMessage ("Keep P0RT4L running " + where + " to get notified about updates?\n"
                                                            "(You can change it later under FOLDERS.)")
                                              .withButton ("KEEP RUNNING")
                                              .withButton ("QUIT")
                                              .withAssociatedComponent (window.get()),
                                          [this] (int r)
                                          {
                                              if (settings == nullptr)
                                                  return;
                                              settings->setValue (background::asked, true);
                                              settings->setValue (background::keep, r == 1);
                                              settings->saveIfNeeded();
                                              applyBackground();
                                              closeWindow();
                                          });
            return;
        }
        if (settings->getBoolValue (background::keep, false) && window != nullptr)
        {
            window->saveState();
            window->toBackground();
            return;
        }
        systemRequestedQuit();
    }

    void quitFromTray()
    {
        if (window != nullptr && window->isBusy())
            window->fromBackground ({});   // (the question about the running install needs the window)
        systemRequestedQuit();
    }

    void checkNow()
    {
        reportAll = true;
        window->getContent().checkNow();
    }

    // every few hours: the list again (sooner when it could not be loaded)
    void timerCallback() override
    {
        if (window != nullptr)
            window->getContent().checkNow();
    }

    // a new list: what is news (told only while the window is closed; else the list shows it)
    void listArrived (bool ok)
    {
        if (settings->getBoolValue (background::keep, false))
            startTimer (ok ? checkEvery : retryEvery);
        if (! ok)
        {
            if (std::exchange (reportAll, false) && tray != nullptr)
                tray->notify ("The plugin list could not be loaded.", {});
            return;
        }
        auto& content = window->getContent();
        auto known = juce::StringArray::fromTokens (settings->getValue (background::known), ",", {});
        auto told = juce::StringArray::fromTokens (settings->getValue (background::told), ",", {});
        known.removeEmptyStrings();
        told.removeEmptyStrings();
        auto news = findNews (content.getCatalog(), content.installedVersions(), known, told,
                              settings->getBoolValue (background::updates, true), settings->getBoolValue (background::releases, true));
        settings->setValue (background::known, known.joinIntoString (","));
        settings->setValue (background::told, told.joinIntoString (","));
        settings->saveIfNeeded();
        auto report = std::exchange (reportAll, false);
        if (tray == nullptr || (! report && ! window->isInBackground()))
            return;
        if (! news.empty())
            tray->notify (newsText (news), news.front().id);
        else if (report)
            tray->notify ("Everything is up to date.", {});
    }

    void shutdown() override
    {
        if (settings == nullptr)
            return;
        stopTimer();
        tray.reset();
        if (window != nullptr && ! window->isInBackground())
            window->saveState();
        window.reset();
        tooltips.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        settings.reset();
        look.reset();
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr && window->isBusy())
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withTitle ("STILL INSTALLING")
                                              .withMessage ("A plugin is being installed. Quit anyway? (It stops halfway and can be installed again.)")
                                              .withButton ("QUIT")
                                              .withButton ("WAIT"),
                                          [] (int r) { if (r == 1) quit(); });
            return;
        }
        quit();
    }

    // a second P0RT4L started: this one comes to the front instead (started with the computer: nothing)
    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (window != nullptr && ! commandLine.contains ("--tray"))
            window->fromBackground ({});
    }

private:
    static constexpr int checkEvery = 60 * 60 * 1000, retryEvery = 15 * 60 * 1000;
    std::unique_ptr<TrayIcon> tray;
    juce::File home;
    bool reportAll = false;     // (Check now: a note also when nothing is new)
    std::unique_ptr<Look> look;
    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    std::unique_ptr<MainWindow> window;
};
} // namespace p0rt4l

START_JUCE_APPLICATION (p0rt4l::App)
