// P0RT4L - the swtdr34mz plugin hub.
//
// Options (for testing; normally none are needed):
//   --catalog <url or file>   another hub.json (default https://swtdr34mz-afk.github.io/hub.json)
//   --home <folder>           a made-up home folder: the plugins go into its plugin folders
//   --data <folder>           another settings folder
//   --shot <file.png>         a picture of the window once the list and pictures are there, then quit
//   --tab all|installed|updates   (with --shot)
//   --install ID,ID           install these plugins at the start (the tests)
#include "MainComponent.h"
#include "SelfUpdate.h"

namespace p0rt4l
{
class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (const Options& options, juce::PropertiesFile& s)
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
        setVisible (true);
    }

    void saveState()
    {
        settings.setValue ("window", getWindowStateAsString());
        settings.saveIfNeeded();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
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

class App : public juce::JUCEApplication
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
            o.data = po.getDefaultFile().getParentDirectory();
        o.data.createDirectory();
        settings = std::make_unique<juce::PropertiesFile> (o.data.getChildFile ("P0RT4L.settings"), po);

        look = std::make_unique<Look>();
        juce::LookAndFeel::setDefaultLookAndFeel (look.get());
        tooltips = std::make_unique<juce::TooltipWindow> (nullptr, 600);
        window = std::make_unique<MainWindow> (o, *settings);
    }

    void shutdown() override
    {
        if (settings == nullptr)
            return;
        if (window != nullptr)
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

    void anotherInstanceStarted (const juce::String&) override
    {
        if (window != nullptr)
            window->toFront (true);
    }

private:
    std::unique_ptr<Look> look;
    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    std::unique_ptr<MainWindow> window;
};
} // namespace p0rt4l

START_JUCE_APPLICATION (p0rt4l::App)
