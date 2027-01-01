#include "MainComponent.h"
#include "SelfUpdate.h"
#include "Notes.h"
#include <BinaryData.h>

namespace p0rt4l
{
static juce::String systemName()
{
    auto s = thisSystem();
    return s == "windows" ? "Windows" : s == "mac" ? "Mac" : "Linux";
}

static juce::String tilde (const juce::File& f, const juce::File& home)
{
    auto p = f.getFullPathName();
    if (f.isAChildOf (home))
        return "~" + juce::File::getSeparatorString() + f.getRelativePathFrom (home);
    return p;
}

//======================================================================================================================
// one plugin in the list
class PluginRow : public juce::Component
{
public:
    PluginRow (MainComponent& o, const PluginInfo& p) : owner (o), info (p)
    {
        for (auto* b : { &mainButton, &startButton, &removeButton, &detailsButton })
            addAndMakeVisible (b);
        styleButton (mainButton, "solid");
        styleButton (startButton, "ghost");
        startButton.onClick = [this] { owner.startPlugin (info.id); };
        styleButton (removeButton, "danger");
        styleButton (detailsButton, "ghost");
        mainButton.onClick = [this]
        {
            if (busy)
                owner.stopPlugin (info.id);
            else if (info.isWeb() || (status() == Status::upToDate && installed.launch.isNotEmpty()))
                owner.startPlugin (info.id);
            else
                owner.installPlugin (info.id);
        };
        removeButton.onClick = [this] { owner.removePlugin (info.id); };
        detailsButton.onClick = [this] { owner.showNotes (info.id); };
        detailsButton.setTooltip ("What is new in " + info.name);
    }

    enum class Status { none, notAvailable, notInstalled, upToDate, update, unknownVersion, web };

    Status status() const
    {
        if (info.isWeb())
            return Status::web;
        if (! installed.any())
            return info.fileFor (thisSystem()).isEmpty() ? Status::notAvailable : Status::notInstalled;
        if (installed.version.isEmpty() || info.version.isEmpty())
            return Status::unknownVersion;
        return compareVersions (info.version, installed.version) > 0 ? Status::update : Status::upToDate;
    }
    bool hasUpdate() const { return status() == Status::update || (status() == Status::unknownVersion && canInstall()); }
    bool canInstall() const { return ! info.fileFor (thisSystem()).isEmpty(); }
    bool canUse() const { return canInstall() || info.isWeb(); }

    void setInstalled (const Installed& i)
    {
        installed = i;
        updateButtons();
        repaint();
    }

    void setBusy (bool b, const juce::String& w = {})
    {
        busy = b;
        what = w;
        progress = b ? 0.0 : 1.0;
        if (b)
            error.clear();
        updateButtons();
        repaint();
    }

    void setProgress (double p, const juce::String& w)
    {
        progress = p;
        what = w;
        repaint();
    }

    void setError (const juce::String& e)
    {
        error = e;
        repaint();
    }

    bool matches (const juce::String& q) const
    {
        if (q.isEmpty())
            return true;
        for (auto& word : juce::StringArray::fromTokens (q, " ", {}))
            if (word.isNotEmpty() && ! (info.name.containsIgnoreCase (word) || info.description.containsIgnoreCase (word)
                                         || info.id.containsIgnoreCase (word) || info.tags.contains (word, true)))
                return false;
        return true;
    }

    void updateButtons()
    {
        auto s = status();
        auto canStart = installed.launch.isNotEmpty() && ! busy;
        // nothing jumps while an update runs or when it is done: a button that can't be used right now turns grey in its place
        removeButton.setVisible (installed.any());
        removeButton.setEnabled (! busy);
        mainButton.setEnabled (busy || canUse());
        styleButton (mainButton, busy || s == Status::notAvailable ? "ghost" : "solid");
        // a tool that is installed and up to date: START is the main button; with an update waiting, START under UPDATE
        startButton.setVisible (installed.launch.isNotEmpty() && s != Status::upToDate);
        startButton.setEnabled (canStart);
        if (busy)
            mainButton.setButtonText ("STOP");
        else if (s == Status::web)
            mainButton.setButtonText ("OPEN");
        else if (s == Status::notAvailable)
            mainButton.setButtonText ("NOT FOR " + systemName().toUpperCase() + " YET");
        else if (s == Status::notInstalled)
            mainButton.setButtonText ("INSTALL");
        else if (s == Status::update || s == Status::unknownVersion)
            mainButton.setButtonText ("UPDATE");
        else if (canStart)
            mainButton.setButtonText ("START");
        else
            mainButton.setButtonText ("REINSTALL");
        if (s == Status::upToDate && ! busy && ! canStart)
            styleButton (mainButton, "ghost");
        startButton.setButtonText ("START");
        resized();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace colours;
        auto& look = Look::get();
        auto r = getLocalBounds();

        g.setColour (panel);
        g.fillRect (r);
        g.setColour (status() == Status::update ? warn.withAlpha (0.45f) : line);
        g.drawRect (r, 1);

        // the panel picture
        auto shot = shotArea;
        g.setColour (juce::Colour (0xff020405));
        g.fillRect (shot);
        auto img = owner.imageFor (info.image);
        if (img.isValid())
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (shot);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (img, shot.toFloat(), juce::RectanglePlacement::centred);
        }
        else
        {
            g.setColour (cyan.withAlpha (0.35f));
            g.setFont (look.mono (18.0f, 2));
            g.drawFittedText (info.name, shot.reduced (10), juce::Justification::centred, 2);
        }
        g.setColour (line);
        g.drawRect (shot, 1);

        // name, newest version
        auto t = textArea;
        auto top = t.removeFromTop (28);
        g.setFont (look.mono (21.0f, 2).withExtraKerningFactor (0.04f));
        g.setColour (text);
        juce::GlyphArrangement ga;
        ga.addFittedText (g.getCurrentFont(), info.name, (float) top.getX(), (float) top.getY(), (float) top.getWidth() - 90.0f,
                          (float) top.getHeight(), juce::Justification::centredLeft, 1, 0.7f);
        ga.draw (g);
        top.setLeft ((int) std::ceil (ga.getBoundingBox (0, -1, false).getRight()));
        if (info.version.isNotEmpty())
        {
            top.removeFromLeft (12);
            auto f = look.mono (12.5f);
            auto label = "v" + info.version;
            auto chipW = (int) juce::GlyphArrangement::getStringWidth (f, label) + 16;
            auto chip = top.removeFromLeft (chipW).withSizeKeepingCentre (chipW, 21);
            g.setColour (cyanDim);
            g.drawRect (chip, 1);
            g.setColour (cyan);
            g.setFont (f);
            g.drawText (label, chip, juce::Justification::centred);
        }
        if (info.downloads > 0)
        {
            top.removeFromLeft (12);
            g.setColour (muted);
            g.setFont (look.mono (12.5f));
            auto n = juce::String (info.downloads);
            for (int i = n.length() - 3; i > 0; i -= 3)
                n = n.substring (0, i) + "," + n.substring (i);
            g.drawText (juce::String::fromUTF8 ("\xe2\x86\x93 ") + n, top, juce::Justification::centredLeft);
        }

        // status
        t.removeFromTop (3);
        auto st = t.removeFromTop (20);
        juce::String s;
        juce::Colour c = muted;
        switch (status())
        {
            case Status::notAvailable:   s = "NO " + systemName().toUpperCase() + " VERSION YET"; break;
            case Status::notInstalled:   s = "NOT INSTALLED"; break;
            case Status::upToDate:       s = "INSTALLED  v" + installed.version; c = good; break;
            case Status::update:         s = "UPDATE  v" + installed.version + "  >  v" + info.version; c = warn; break;
            case Status::unknownVersion: s = "INSTALLED  (version unknown)"; c = good; break;
            case Status::web:            s = "RUNS IN YOUR BROWSER"; c = cyan; break;
            case Status::none: break;
        }
        g.setColour (c);
        auto dot = st.removeFromLeft (14).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
        if (installed.any() || status() == Status::web)
            g.fillEllipse (dot);
        else
            g.drawEllipse (dot, 1.2f);
        g.setFont (look.mono (13.0f, 1).withExtraKerningFactor (0.06f));
        g.drawText (s, st, juce::Justification::centredLeft);

        // the text from the website
        t.removeFromTop (6);
        auto bottom = t.removeFromBottom (22);
        g.setColour (text.withAlpha (0.86f));
        g.setFont (look.sans (15.0f));
        auto lines = juce::jmax (1, t.getHeight() / 19);
        auto text_ = info.subtitle.isNotEmpty() ? info.subtitle + ". " + info.description : info.description;
        g.drawFittedText (text_, t, juce::Justification::topLeft, lines, 1.0f);

        // working: the bar; an error: the message; otherwise the tags
        if (busy)
        {
            auto bar = bottom.removeFromBottom (4);
            g.setColour (line);
            g.fillRect (bar);
            g.setColour (cyan);
            if (progress >= 0.0)
                g.fillRect (bar.withWidth ((int) (bar.getWidth() * juce::jlimit (0.0, 1.0, progress))));
            else   // not known how big: a block that runs along
            {
                auto phase = (juce::Time::getMillisecondCounter() % 1400) / 1400.0;
                g.fillRect (bar.withWidth (bar.getWidth() / 4).withX (bar.getX() + (int) (phase * bar.getWidth() * 0.75)));
            }
            g.setFont (look.mono (12.0f));
            g.drawText (what, bottom, juce::Justification::centredLeft);
        }
        else if (error.isNotEmpty())
        {
            g.setColour (bad);
            g.setFont (look.sans (14.0f, 1));
            g.drawFittedText (error, bottom.withTop (bottom.getY() - 20), juce::Justification::bottomLeft, 2, 1.0f);
        }
        else
        {
            auto f = look.mono (11.0f);
            g.setFont (f);
            auto x = bottom.getX();
            for (auto& tagText : info.tags)
            {
                auto w = (int) juce::GlyphArrangement::getStringWidth (f, tagText) + 14;
                if (x + w > bottom.getRight())
                    break;
                juce::Rectangle<int> chip (x, bottom.getY() + 2, w, 19);
                g.setColour (juce::Colour (0xff1d4246));
                g.drawRect (chip, 1);
                g.setColour (tag);
                g.drawText (tagText, chip, juce::Justification::centred);
                x += w + 6;
            }
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        auto buttons = r.removeFromRight (juce::jlimit (150, 200, getWidth() / 6));
        r.removeFromRight (16);
        auto shotW = juce::jlimit (160, 300, getWidth() / 4);
        shotArea = r.removeFromLeft (shotW).withSizeKeepingCentre (shotW, juce::jmin (r.getHeight(), shotW * 9 / 16));
        shotArea.setY (r.getY());
        r.removeFromLeft (18);
        textArea = r;

        // every button has one place of its own, whatever else is showing: a click that comes a moment late still
        // hits what it was meant for, never REMOVE. (the size: a tool that can be started may show all four)
        auto many = installed.launch.isNotEmpty();
        auto h = many ? 28 : 32, gap = many ? 6 : 8;
        mainButton.setBounds (buttons.removeFromTop (36));
        for (auto* b : { &removeButton, &detailsButton, &startButton })   // REMOVE in the middle, as before
        {
            buttons.removeFromTop (gap);
            b->setBounds (buttons.removeFromTop (h));
        }
    }

    MainComponent& owner;
    PluginInfo info;
    Installed installed;
    bool busy = false;
    double progress = 0.0;
    juce::String what, error;
    std::shared_ptr<std::atomic<bool>> stopFlag = std::make_shared<std::atomic<bool>> (false);

private:
    juce::TextButton mainButton, startButton { "START" }, removeButton { "REMOVE" }, detailsButton { "RELEASE NOTES" };
    juce::Rectangle<int> shotArea, textArea;
};

//======================================================================================================================
// the strip above the FX list: the collection's name, how much of it is there, and one button for the rest
class CollectionStrip : public juce::Component
{
public:
    static constexpr int height = 76;

    CollectionStrip (std::function<void()> install, std::function<void()> stop)
    {
        addAndMakeVisible (button);
        button.onClick = [this, install, stop] { if (running) stop(); else install(); };
    }

    // total: the plugins there are for this system; there: installed ones; failed: tried and not installed;
    // done / of: how far the button's run is (of 0: not running)
    void set (const juce::String& n, int total_, int there_, int failed_, int done_, int of_)
    {
        name = n; total = total_; there = there_; failed = failed_; done = done_; of = of_;
        running = of > 0;
        styleButton (button, running ? "ghost" : "solid");
        auto missing = total - there;
        button.setButtonText (running ? "STOP" : there == 0 ? "INSTALL ALL " + juce::String (total) : "INSTALL " + juce::String (missing) + " MORE");
        repaint();
    }
    bool wanted() const { return running || (total > 1 && there < total); }

    void paint (juce::Graphics& g) override
    {
        using namespace colours;
        auto& look = Look::get();
        auto r = getLocalBounds();
        g.setColour (panel2);
        g.fillRect (r);
        g.setColour (cyan.withAlpha (0.45f));
        g.drawRect (r, 1);
        g.setColour (cyan);
        g.fillRect (r.withWidth (3));

        auto t = r.reduced (18, 13);
        t.setRight (button.getX() - 18);
        g.setFont (look.mono (19.0f, 2).withExtraKerningFactor (0.08f));
        g.drawText (name, t.removeFromTop (26), juce::Justification::centredLeft);
        g.setFont (look.sans (15.0f));
        juce::String s;
        if (running)
        {
            s = "Installing " + juce::String (juce::jmin (done + 1, of)) + " of " + juce::String (of);
            g.setColour (text);
        }
        else if (failed > 0)
        {
            s = juce::String (failed) + " could not be installed. Press the button to try again.";
            g.setColour (bad);
        }
        else
        {
            s = juce::String (total) + " effects that belong together, installed in one go"
                + (there > 0 ? ". " + juce::String (there) + " of them are already there." : juce::String ("."));
            if (there == 1)
                s = s.replace ("1 of them are", "1 of them is");
            g.setColour (text.withAlpha (0.86f));
        }
        g.drawText (s, t, juce::Justification::centredLeft);
        if (running)
        {
            auto bar = r.removeFromBottom (4);
            g.setColour (line);
            g.fillRect (bar);
            g.setColour (cyan);
            g.fillRect (bar.withWidth (bar.getWidth() * done / of));
        }
    }

    void resized() override
    {
        auto w = juce::jlimit (150, 200, getWidth() / 6);       // (in line with the buttons of the list)
        button.setBounds (getLocalBounds().reduced (14, 0).removeFromRight (w).withSizeKeepingCentre (w, 36));
    }

private:
    juce::TextButton button;
    juce::String name;
    int total = 0, there = 0, failed = 0, done = 0, of = 0;
    bool running = false;
};

//======================================================================================================================
// FOLDERS: where each format goes (the user's folders unless chosen otherwise)
class FoldersPanel : public juce::Component
{
public:
    FoldersPanel (juce::PropertiesFile& s, const Places& defaults, const juce::File& h, std::function<void()> changed,
                  std::function<void()> bgChanged)
        : settings (s), def (defaults), home (h), onChange (std::move (changed)), onBackground (std::move (bgChanged))
    {
        for (auto k : def.kinds())
        {
            auto* row = rows.add (new Row());
            row->kind = k;
            styleButton (row->change, "ghost");
            styleButton (row->reset, "ghost");
            row->change.onClick = [this, row] { choose (*row); };
            row->reset.onClick = [this, row]
            {
                settings.removeValue ("folder." + kindName (row->kind));
                settings.saveIfNeeded();
                onChange();
                repaint();
            };
            addAndMakeVisible (row->change);
            addAndMakeVisible (row->reset);
            // (Mac, Linux) ALL USERS: the system's folder for this format; P0RT4L asks for the password to install there
            auto system = Places::systemFolderFor (k);
            if (system != juce::File())
            {
                styleButton (row->allUsers, "ghost");
                row->allUsers.onClick = [this, row, system]
                {
                    settings.setValue ("folder." + kindName (row->kind), system.getFullPathName());
                    settings.saveIfNeeded();
                    onChange();
                    repaint();
                };
                addAndMakeVisible (row->allUsers);
            }
        }
        addAndMakeVisible (afterUpdate);
        afterUpdate.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        afterUpdate.setToggleState (settings.getBoolValue (notesAfterUpdateKey, true), juce::dontSendNotification);
        afterUpdate.onClick = [this]
        {
            settings.setValue (notesAfterUpdateKey, afterUpdate.getToggleState());
            settings.saveIfNeeded();
        };
        // IN THE BACKGROUND: what P0RT4L does after its window is closed
        for (auto* t : { &keepRunning, &notifyUpdates, &notifyNew, &startWith })
        {
            addAndMakeVisible (t);
            t->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        keepRunning.setToggleState (settings.getBoolValue (background::keep, false), juce::dontSendNotification);
        notifyUpdates.setToggleState (settings.getBoolValue (background::updates, true), juce::dontSendNotification);
        notifyNew.setToggleState (settings.getBoolValue (background::releases, true), juce::dontSendNotification);
        startWith.setToggleState (settings.getBoolValue (background::autostart, false), juce::dontSendNotification);
        keepRunning.setTooltip ("After the window is closed P0RT4L looks for updates every few hours");
        startWith.setTooltip ("P0RT4L starts without a window when you log in");
        keepRunning.onClick = [this]
        {
            settings.setValue (background::keep, keepRunning.getToggleState());
            if (! keepRunning.getToggleState())
            {
                startWith.setToggleState (false, juce::dontSendNotification);
                settings.setValue (background::autostart, false);
            }
            backgroundChanged();
        };
        startWith.onClick = [this]
        {
            settings.setValue (background::autostart, startWith.getToggleState());
            if (startWith.getToggleState())
            {
                keepRunning.setToggleState (true, juce::dontSendNotification);
                settings.setValue (background::keep, true);
            }
            backgroundChanged();
        };
        notifyUpdates.onClick = [this] { settings.setValue (background::updates, notifyUpdates.getToggleState()); settings.saveIfNeeded(); };
        notifyNew.onClick = [this] { settings.setValue (background::releases, notifyNew.getToggleState()); settings.saveIfNeeded(); };
        enableNotes();

        addAndMakeVisible (done);
        styleButton (done, "solid");
        done.onClick = [this]
        {
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                dw->exitModalState (0);
        };
        setSize (740, 254 + rows.size() * 64);
    }

    void backgroundChanged()
    {
        settings.setValue (background::asked, true);
        settings.saveIfNeeded();
        enableNotes();
        if (onBackground)
            onBackground();
    }

    void enableNotes()
    {
        notifyUpdates.setEnabled (keepRunning.getToggleState());
        notifyNew.setEnabled (keepRunning.getToggleState());
    }

    void paint (juce::Graphics& g) override
    {
        using namespace colours;
        auto& look = Look::get();
        g.fillAll (panel);
        g.setColour (cyan);
        g.setFont (look.mono (16.0f, 2).withExtraKerningFactor (0.1f));
        g.drawText ("WHERE THE PLUGINS GO", 20, 16, getWidth() - 40, 24, juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (look.sans (14.0f));
       #if JUCE_WINDOWS
        g.drawFittedText ("The folders every DAW looks into. For Program Files, Windows asks once for the rights. "
                          "APPS: the SWTD AUDIO programs.",
       #else
        g.drawFittedText ("Your own folders: no admin rights needed. ALL USERS: the system's folders - P0RT4L asks for "
                          "your password when it installs there. APPS: the SWTD AUDIO programs.",
       #endif
                          20, 42, getWidth() - 40, 40, juce::Justification::topLeft, 2, 1.0f);
        g.setColour (cyan);
        g.setFont (look.mono (16.0f, 2).withExtraKerningFactor (0.1f));
        g.drawText ("IN THE BACKGROUND", 20, keepRunning.getY() - 30, getWidth() - 40, 24, juce::Justification::centredLeft);
        for (auto* row : rows)
        {
            auto y = row->change.getY();
            g.setColour (text);
            g.setFont (look.mono (14.0f, 2));
            g.drawText (kindName (row->kind), 20, y, 60, 30, juce::Justification::centredLeft);
            auto folder = current (row->kind);
            g.setColour (folder == def.folderFor (row->kind) ? tag : warn);
            g.setFont (look.mono (12.5f));
            auto left = row->allUsers.isVisible() ? row->allUsers.getX() : row->change.getX();
            g.drawFittedText (tilde (folder, home), 84, y, left - 96, 30, juce::Justification::centredLeft, 2, 0.8f);
        }
    }

    void resized() override
    {
        int y = 96;
        for (auto* row : rows)
        {
            row->reset.setBounds (getWidth() - 20 - 96, y, 96, 30);
            row->change.setBounds (getWidth() - 20 - 96 - 8 - 96, y, 96, 30);
            if (row->allUsers.isVisible())
                row->allUsers.setBounds (row->change.getX() - 8 - 96, y, 96, 30);
            y += 64;
        }
        y += 28;
        auto half = (getWidth() - 40) / 2;
        keepRunning.setBounds (20, y, half - 10, 28);
        startWith.setBounds (20 + half, y, half, 28);
        notifyUpdates.setBounds (20, y + 32, half - 10, 28);
        notifyNew.setBounds (20 + half, y + 32, half, 28);
        done.setBounds (getWidth() - 20 - 110, getHeight() - 52, 110, 34);
        afterUpdate.setBounds (20, getHeight() - 52, done.getX() - 40, 34);
    }

    juce::File current (Kind k) const
    {
        auto v = settings.getValue ("folder." + kindName (k));
        return v.isNotEmpty() ? juce::File (v) : def.folderFor (k);
    }

private:
    struct Row
    {
        Kind kind = Kind::vst3;
        juce::TextButton change { "CHANGE" }, reset { "DEFAULT" }, allUsers { "ALL USERS" };
    };

    void choose (Row& row)
    {
        chooser = std::make_unique<juce::FileChooser> ("Folder for " + kindName (row.kind) + " plugins", current (row.kind));
        auto kind = row.kind;
        juce::Component::SafePointer<FoldersPanel> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [safe, kind] (const juce::FileChooser& fc)
                              {
                                  if (safe == nullptr || fc.getResult() == juce::File())
                                      return;
                                  safe->settings.setValue ("folder." + kindName (kind), fc.getResult().getFullPathName());
                                  safe->settings.saveIfNeeded();
                                  safe->onChange();
                                  safe->repaint();
                              });
    }

    juce::PropertiesFile& settings;
    Places def;
    juce::File home;
    std::function<void()> onChange, onBackground;
    juce::OwnedArray<Row> rows;
   #if JUCE_MAC
    juce::ToggleButton keepRunning { "Keep running in the menu bar when closed" };
   #elif JUCE_WINDOWS
    juce::ToggleButton keepRunning { "Keep running in the tray when closed" };
   #else
    juce::ToggleButton keepRunning { "Keep running in the background when closed" };
   #endif
    juce::ToggleButton startWith { "Start with the computer" };
    juce::ToggleButton notifyUpdates { "Notify me about updates" }, notifyNew { "Notify me about new releases" };
    juce::TextButton done { "DONE" };
    juce::ToggleButton afterUpdate { "Show the release notes after every update" };
    std::unique_ptr<juce::FileChooser> chooser;
};

//======================================================================================================================
MainComponent::MainComponent (const Options& o, juce::PropertiesFile& s) : options (o), settings (s)
{
    strip = std::make_unique<CollectionStrip> ([this] { installCollection(); }, [this] { stopCollection(); });
    listHolder.addChildComponent (*strip);
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    installer = std::make_unique<Installer> (options.data, folders());
    setupFormats();

    for (auto* b : { &refreshButton, &updateAllButton, &tabAll, &tabInstalled, &tabNotInstalled, &tabUpdates, &bannerButton, &foldersButton, &openButton })
        addAndMakeVisible (b);
    styleButton (refreshButton, "ghost");
    styleButton (updateAllButton, "solid");
    styleButton (bannerButton, "solid");
    styleButton (foldersButton, "ghost");
    styleButton (openButton, "ghost");
    for (auto* t : { &tabAll, &tabInstalled, &tabNotInstalled, &tabUpdates })
    {
        styleButton (*t, "tab");
        t->setClickingTogglesState (false);
    }
    bannerButton.setVisible (false);

    setTab = [this] (Tab t)
    {
        tab = t;
        tabAll.setToggleState (t == Tab::all, juce::dontSendNotification);
        tabInstalled.setToggleState (t == Tab::installed, juce::dontSendNotification);
        stays.clear();
        tabNotInstalled.setToggleState (t == Tab::notInstalled, juce::dontSendNotification);
        tabUpdates.setToggleState (t == Tab::updates, juce::dontSendNotification);
        layoutRows();
    };
    tabAll.onClick = [this] { setTab (Tab::all); };
    tabInstalled.onClick = [this] { setTab (Tab::installed); };
    tabNotInstalled.onClick = [this] { setTab (Tab::notInstalled); };
    tabUpdates.onClick = [this] { setTab (Tab::updates); };
    auto startTab = options.shotTab.endsWith ("notinstalled") ? Tab::notInstalled : options.shotTab.endsWith ("installed") ? Tab::installed : options.shotTab.endsWith ("updates") ? Tab::updates : Tab::all;
    setTab (startTab);

    for (auto* b : sectionButtons())
    {
        styleButton (*b, "section");
        addAndMakeVisible (b);
    }
    sectionSynths.onClick = [this] { setSection (Section::synths); };
    sectionDrums.onClick = [this] { setSection (Section::drums); };
    sectionFx.onClick = [this] { setSection (Section::fx); };
    sectionTools.onClick = [this] { setSection (Section::tools); };
    sectionInstruments.onClick = [this] { setSection (Section::instruments); };
    sectionInstruments.setTooltip ("Real instruments: pianos and more");
    sectionAll.onClick = [this] { setSection (Section::everything); };
    sectionAll.setTooltip ("Everything at once: synths, drums, instruments, effects and the tools");
    sectionTools.setTooltip ("The SWTD AUDIO tools: D4WN, BR41NROD, SL1D3, SYNC0P, R3W1ND and more");
    {
        auto saved = settings.getValue ("section");
        section = saved == "all" ? Section::everything : saved == "tools" ? Section::tools : saved == "instruments" ? Section::instruments : saved == "drums" ? Section::drums : saved == "fx" ? Section::fx : Section::synths;
    }
    if (options.shotTab.startsWith ("tools"))
        section = Section::tools;
    else if (options.shotTab.startsWith ("all-"))
        section = Section::everything;
    else if (options.shotTab.startsWith ("fx"))
        section = Section::fx;
    else if (options.shotTab.startsWith ("instruments"))
        section = Section::instruments;
    else if (options.shotTab.startsWith ("drums"))
        section = Section::drums;
    for (auto* b : sectionButtons())
        b->setToggleState (false, juce::dontSendNotification);
    sectionButtons()[(int) section]->setToggleState (true, juce::dontSendNotification);

    refreshButton.onClick = [this] { loadCatalog(); };
    refreshButton.setTooltip ("Load the list of plugins again");
    updateAllButton.onClick = [this] { updateAll(); };
    foldersButton.onClick = [this] { showFolders(); };
    openButton.onClick = [this]
    {
        auto f = installer->getPlaces().vst3;
        f.createDirectory();
        f.startAsProcess();
    };
    openButton.setTooltip ("Open the VST3 folder");

    search.setTextToShowWhenEmpty ("Search", colours::muted);
    search.setFont (Look::get().sans (15.0f));
    search.setIndents (10, 7);
    search.onTextChange = [this] { layoutRows(); };
    search.onEscapeKey = [this] { search.clear(); layoutRows(); };
    addAndMakeVisible (search);

    styleButton (sortButton, "ghost");
    sortButton.setTooltip ("How the list is sorted");
    sortButton.onClick = [this]
    {
        juce::PopupMenu m;
        m.addItem (1, "NEWEST", true, sort == Sort::newest);
        m.addItem (3, "A - Z", true, sort == Sort::name);
        juce::Component::SafePointer<MainComponent> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sortButton).withMinimumWidth (sortButton.getWidth()),
                         [safe] (int r)
                         {
                             if (safe != nullptr && r > 0)
                                 safe->setSort (r == 3 ? Sort::name : Sort::newest);
                         });
    };
    addAndMakeVisible (sortButton);
    auto saved = settings.getValue ("sort");
    setSort (saved == "name" ? Sort::name : Sort::newest);

    viewport.setViewedComponent (&listHolder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setSingleStepSizes (0, 40);
    addAndMakeVisible (viewport);

    // the list from last time first (so it is there at once, also offline), then the new one
    auto cached = options.data.getChildFile ("hub.json");
    if (cached.existsAsFile())
        catalogArrived (cached.loadFileAsString(), {}, true);
    loadCatalog();

    startTimerHz (20);
}

MainComponent::~MainComponent()
{
    stopTimer();
    for (auto* r : rows)
        r->stopFlag->store (true);
    jobs.removeAllJobs (true, 20000);
    fetches.removeAllJobs (true, 5000);
}

bool MainComponent::isBusy() const
{
    for (auto* r : rows)
        if (r->busy)
            return true;
    return false;
}

Places MainComponent::folders() const
{
    auto p = Places::defaults (options.home);
    for (auto k : { Kind::vst3, Kind::au, Kind::lv2, Kind::clap, Kind::app })
    {
        auto v = settings.getValue ("folder." + kindName (k));
        if (v.isEmpty() || p.folderFor (k) == juce::File())
            continue;
        switch (k)
        {
            case Kind::vst3: p.vst3 = juce::File (v); break;
            case Kind::au:   p.au = juce::File (v); break;
            case Kind::lv2:  p.lv2 = juce::File (v); break;
            case Kind::clap: p.clap = juce::File (v); break;
            case Kind::app:  p.apps = juce::File (v); break;
        }
    }
    p.useOwnFolders();
    return p;
}

void MainComponent::applyFolders()
{
    installer->setPlaces (folders());
    Installer::Batch once (*installer);
    for (auto* r : rows)
        if (! r->busy)
            r->setInstalled (installer->find (r->info));
    refreshCounts();
    layoutRows();
    repaint();
}

void MainComponent::showFolders()
{
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new FoldersPanel (settings, Places::defaults (options.home), options.home, [this] { applyFolders(); },
                                          [this] { if (onBackgroundChanged) onBackgroundChanged(); }));
    o.dialogTitle = "FOLDERS";
    o.dialogBackgroundColour = colours::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.componentToCentreAround = this;
    o.launchAsync();
}

//======================================================================================================================
void MainComponent::loadCatalog()
{
    loading = true;
    lastLoad = juce::Time::getMillisecondCounter();
    refreshButton.setEnabled (false);
    repaint();
    juce::Component::SafePointer<MainComponent> safe (this);
    auto url = options.catalogUrl;
    fetches.addJob ([safe, url]
    {
        juce::MemoryBlock mb;
        juce::String error;
        auto ok = fetch (url, mb, error);
        auto json = ok ? mb.toString() : juce::String();
        juce::MessageManager::callAsync ([safe, json, error]
        {
            if (safe != nullptr)
                safe->catalogArrived (json, error, false);
        });
    });
}

void MainComponent::catalogArrived (const juce::String& json, const juce::String& fetchError, bool fromCache)
{
    if (! fromCache)
    {
        loading = false;
        refreshButton.setEnabled (true);
    }

    Catalog fresh;
    juce::String error = fetchError;
    if (error.isEmpty() && fresh.parse (json, error))
    {
        catalog = fresh;
        catalogError.clear();
        offline = false;
        if (! fromCache)
            options.data.getChildFile ("hub.json").replaceWithText (json);
        if (installer != nullptr)
            installer->adoptRenamed (catalog.plugins);   /* (a renamed plugin keeps its installation) */
        rebuildRows();
        if (! fromCache)
        {
            moveOldInstalls();
            tidyCopies();
        }
    }
    else if (! fromCache)
    {
        offline = true;
        catalogError = error;
    }
    if (! fromCache && onFreshList)
        onFreshList (! offline);

    // the banner: no list / no internet, or a new P0RT4L (while P0RT4L updates itself, its banner stays)
    if (selfUpdating)
        return;
    bannerText.clear();
    bannerButton.setVisible (false);
    if (offline)
    {
        bannerColour = colours::bad;
        bannerText = (catalog.plugins.empty() ? "The plugin list could not be loaded: " : "Offline: showing the list from last time. ")
                     + catalogError;
        bannerButton.setButtonText ("TRY AGAIN");
        bannerButton.onClick = [this] { loadCatalog(); };
        bannerButton.setVisible (true);
    }
    else if (catalog.hubVersion.isNotEmpty() && compareVersions (catalog.hubVersion, P0RT4L_VERSION_STRING) > 0
             && ! fromCache && ! catalog.hubFile.isEmpty() && ! isBusy() && ! selfUpdating && ! options.updated
             && settings.getValue ("selfUpdateFailed") != catalog.hubVersion
             && mayReplace (runningApp()))      // (not yet: the Mac wants the password once, so only after a click)
    {
        startSelfUpdate();     // (it shows its own banner)
        return;
    }
    else if (catalog.hubVersion.isNotEmpty() && compareVersions (catalog.hubVersion, P0RT4L_VERSION_STRING) > 0)
    {
        bannerColour = colours::cyan;
        bannerText = "P0RT4L " + catalog.hubVersion + " is out (you have " + P0RT4L_VERSION_STRING + ").";
        if (! mayReplace (runningApp()))
            bannerText += " Your Mac asks for your password once, after that P0RT4L updates by itself.";
        showUpdateButton();
    }
    resized();
    repaint();
}

void MainComponent::rebuildRows()
{
    // keep the rows that are working
    std::map<juce::String, PluginRow*> old;
    for (auto* r : rows)
        old[r->info.id] = r;

    std::vector<const PluginInfo*> order;
    for (auto& p : catalog.plugins)
        order.push_back (&p);

    juce::OwnedArray<PluginRow> fresh;
    Installer::Batch once (*installer);     // (the folders read once for the whole list)
    for (auto* pp : order)
    {
        auto& p = *pp;
        auto it = old.find (p.id);
        if (it != old.end())
        {
            auto* r = rows.removeAndReturn (rows.indexOf (it->second));
            r->info = p;
            fresh.add (r);
        }
        else
        {
            auto* r = fresh.add (new PluginRow (*this, p));
            listHolder.addAndMakeVisible (r);
        }
        if (! fresh.getLast()->busy)
            fresh.getLast()->setInstalled (installer->find (p));
    }
    for (int i = rows.size(); --i >= 0;)     // gone from the list: out, unless it is working
        if (rows[i]->busy)
            fresh.add (rows.removeAndReturn (i));
    rows.clear();
    rows.swapWith (fresh);
    refreshCounts();
    layoutRows();
}

// what an older P0RT4L installed into the folders it used then (Windows: the user's own VST3 folder, which not every
// DAW looks into): moved to today's folders, once, in the background
void MainComponent::moveOldInstalls()
{
    // switched off: Ableton Live remembers every plugin by its path, so moving installed plugins made them "missing" in
    // projects (and Live 11 then lost them). An installed plugin stays where it is, also through updates.
    movedOld = true;
    if (movedOld)
        return;
    movedOld = true;
    std::vector<PluginInfo> todo;
    for (auto* r : rows)
        if (installer->needsMove (r->info))
            todo.push_back (r->info);
    if (todo.empty())
        return;
    auto* inst = installer.get();
    juce::Component::SafePointer<MainComponent> safe (this);
    jobs.addJob ([safe, inst, todo]
    {
        juce::StringArray failed;
        for (auto& p : todo)
            if (inst->move (p).failed())
                failed.add (p.name);
        juce::MessageManager::callAsync ([safe, failed]
        {
            if (safe == nullptr)
                return;
            Installer::Batch once (*safe->installer);
            for (auto* r : safe->rows)
                if (! r->busy)
                    r->setInstalled (safe->installer->find (r->info));
            if (! failed.isEmpty())
                for (auto* r : safe->rows)
                    if (failed.contains (r->info.name))
                        r->setError ("Could not move it into " + safe->installer->getPlaces().vst3.getFullPathName()
                                     + " (where your DAW looks). Press UPDATE or REINSTALL to try again.");
            safe->refreshCounts();
            safe->layoutRows();
        });
    });
}

void MainComponent::tidyCopies()
{
    if (tidied || installer == nullptr)
        return;
    tidied = true;
    std::vector<std::pair<PluginInfo, juce::StringArray>> todo;
    int count = 0;
    juce::StringArray names, files;
    for (auto* r : rows)
    {
        auto extra = installer->extraCopies (r->info);
        if (extra.isEmpty())
            continue;
        todo.push_back ({ r->info, extra });
        count += extra.size();
        names.add (r->info.name);
        for (auto& e : extra)
            files.add (e);
    }
    if (todo.empty())
        return;
    auto* inst = installer.get();
    juce::Component::SafePointer<MainComponent> safe (this);
    auto run = [safe, inst, todo, count, names]
    {
        if (safe == nullptr)
            return;
        safe->jobs.addJob ([safe, inst, todo, count, names]
        {
            juce::StringArray failed, all;
            for (auto& [p, paths] : todo)
                all.addArray (paths);
            // the copies only an administrator may delete (a website installer's .pkg): one password question for all
            inst->removeLocked (all);
            for (auto& [p, paths] : todo)
                if (inst->removeCopies (p, paths).failed())
                    failed.add (p.name);
            juce::MessageManager::callAsync ([safe, count, names, failed]
            {
                if (safe == nullptr)
                    return;
                for (auto* r : safe->rows)
                    if (! r->busy)
                        r->setInstalled (safe->installer->find (r->info));
                if (safe->bannerText.isEmpty())
                {
                    safe->bannerColour = failed.isEmpty() ? colours::cyan : colours::warn;
                    safe->bannerText = failed.isEmpty()
                        ? "Tidied up: " + juce::String (count) + " older cop" + (count == 1 ? "y" : "ies") + " removed ("
                              + names.joinIntoString (", ") + ") - your DAW now lists each plugin once."
                        : "Older copies of " + failed.joinIntoString (", ") + " are still there (password not given, or your DAW has "
                              "them open) - your DAW lists them twice. Close the DAW and start P0RT4L again, or delete them in "
                              "/Library/Audio/Plug-Ins by hand.";
                }
                safe->refreshCounts();
                safe->layoutRows();
                safe->resized();
                safe->repaint();
            });
        });
    };
    // folders of the user's own choosing: ask first (the copies elsewhere may be meant to stay)
    bool ownChoice = false;
    for (auto k : installer->getPlaces().pluginKinds())
        ownChoice = ownChoice || settings.getValue ("folder." + kindName (k)).isNotEmpty();
    // copies in a folder for all users (a website installer's .pkg put them there): explained first, since removing
    // them needs the password
    auto admin = Installer::needsAdmin (files);
    if (! ownChoice && ! admin)
    {
        run();
        return;
    }
    juce::String list;
    for (int i = 0; i < juce::jmin (8, files.size()); i++)
        list << "\n" << files[i];
    if (files.size() > 8)
        list << "\n... and " << (files.size() - 8) << " more";
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                      .withTitle ("Older copies found")
                                      .withMessage ("Your DAW would list these plugins twice: " + names.joinIntoString (", ")
                                                    + ".\nP0RT4L keeps the copy in your " + (ownChoice ? "chosen " : "") + "folder and can remove the older ones:" + list
                                                    + (admin ? "\n\nSome of them came from the website installers and sit in a folder for all users: "
                                                               "your computer asks for your password once to remove them."
                                                             : juce::String()))
                                      .withButton ("Remove them")
                                      .withButton ("Keep them")
                                      .withAssociatedComponent (this),
                                  [run] (int result) { if (result == 1) run(); });
}

MainComponent::Section MainComponent::sectionOf (const PluginInfo& p)
{
    if (p.isTool())
        return Section::tools;
    if (p.category == "drum" || p.category == "drums")
        return Section::drums;
    if (p.category == "fx")
        return Section::fx;
    if (p.category == "instrument" || p.category == "instruments")
        return Section::instruments;
    return Section::synths;
}

void MainComponent::refreshCounts()
{
    int nAll = 0, nInst = 0, nNot = 0, nUpd = 0, nUpdEverywhere = 0;
    int nIn[6] = {}, updIn[6] = {};
    for (auto* r : rows)
    {
        auto upd = r->installed.any() && r->status() == PluginRow::Status::update;
        nUpdEverywhere += upd ? 1 : 0;
        ++nIn[(int) sectionOf (r->info)];
        updIn[(int) sectionOf (r->info)] += upd ? 1 : 0;
        ++nIn[(int) Section::everything];
        updIn[(int) Section::everything] += upd ? 1 : 0;
        if (! inSection (r->info))
            continue;
        ++nAll;
        if (r->installed.any())
            ++nInst;
        else
            ++nNot;
        if (upd)
            ++nUpd;
    }
    tabAll.setButtonText ("ALL  " + juce::String (nAll));
    tabInstalled.setButtonText ("INSTALLED  " + juce::String (nInst));
    tabNotInstalled.setButtonText ("NOT INSTALLED  " + juce::String (nNot));
    tabUpdates.setButtonText ("UPDATES  " + juce::String (nUpd));
    updateAllButton.setEnabled (nUpdEverywhere > 0);
    styleButton (updateAllButton, nUpdEverywhere > 0 ? "solid" : "ghost");
    updateAllButton.setButtonText (nUpdEverywhere > 0 ? "UPDATE ALL (" + juce::String (nUpdEverywhere) + ")" : "ALL UP TO DATE");
    // a section with updates says so on its button (UPDATE ALL counts all sections, the UPDATES tab only this one)
    const char* sectionNames[] = { "SYNTHS", "DRUMS", "FX", "TOOLS", "INSTRUMENTS", "ALL" };
    bool changed = false;
    for (int i = 0; i < 6; ++i)
    {
        auto text = juce::String (sectionNames[i]) + (updIn[i] > 0 ? " (" + juce::String (updIn[i]) + ")" : juce::String());
        changed = changed || sectionButtons()[i]->getButtonText() != text;
        sectionButtons()[i]->setButtonText (text);
    }
    // (a section without anything in it: hidden - FX until the first effect is out)
    for (int i = 1; i < 5; ++i)
    {
        auto show = nIn[i] > 0 || (int) section == i;
        changed = changed || sectionButtons()[i]->isVisible() != show;
        sectionButtons()[i]->setVisible (show);
    }
    if (changed)
        resized();
}

void MainComponent::layoutRows()
{
    auto w = viewport.getMaximumVisibleWidth();
    if (w <= 0)
        w = viewport.getWidth();
    int y = 0;
    const int h = 176, gap = 12;
    auto q = search.getText().trim();

    refreshCollection();
    auto withStrip = section == Section::fx && (tab == Tab::all || tab == Tab::notInstalled) && q.isEmpty() && strip->wanted();
    strip->setVisible (withStrip);
    if (withStrip)
    {
        strip->setBounds (0, 0, w, CollectionStrip::height);
        y = CollectionStrip::height + gap;
    }

    // the order: NEWEST (the newest release first) or A-Z; what has no download for this
    // system always at the end
    std::vector<PluginRow*> sorted (rows.begin(), rows.end());
    auto when = [] (const PluginRow* r)
    {
        return r->info.date.isEmpty() ? (juce::int64) 0 : juce::Time::fromISO8601 (r->info.date).toMilliseconds();
    };
    std::stable_sort (sorted.begin(), sorted.end(), [this, &when] (const PluginRow* a, const PluginRow* b)
    {
        if (a->canUse() != b->canUse())
            return a->canUse();
        switch (sort)
        {
            case Sort::name:      return a->info.name.compareNatural (b->info.name) < 0;
            case Sort::newest:    break;
        }
        return when (a) > when (b);
    });

    for (auto* r : sorted)
    {
        bool show = r->matches (q) && inSection (r->info);
        if (tab == Tab::installed)
            show = show && r->installed.any();
        // (what was just installed or updated here stays until another tab is opened: rows that vanish one by one would
        // push the next ones under the mouse, REMOVE included)
        auto justDone = stays.contains (r->info.id);
        if (tab == Tab::notInstalled)
            show = show && (justDone || ! r->installed.any());
        if (tab == Tab::updates)
            show = show && (justDone || r->status() == PluginRow::Status::update);
        r->setVisible (show);
        if (show)
        {
            r->setBounds (0, y, w, h);
            y += h + gap;
        }
    }
    listHolder.setSize (w, juce::jmax (y, 1));
    repaint();
}

void MainComponent::setSort (Sort s)
{
    sort = s;
    sortButton.setButtonText (juce::String ("SORT: ") + (s == Sort::name ? "A - Z" : "NEWEST"));
    settings.setValue ("sort", s == Sort::name ? "name" : "newest");
    layoutRows();
    viewport.setViewPosition (0, 0);
}

//======================================================================================================================
void MainComponent::installPlugin (const juce::String& id)
{
    PluginRow* row = nullptr;
    for (auto* r : rows)
        if (r->info.id == id)
            row = r;
    if (row == nullptr || row->busy)
        return;

    if ((tab == Tab::updates && row->status() == PluginRow::Status::update) || (tab == Tab::notInstalled && ! row->installed.any()))
        stays.addIfNotAlreadyThere (id);
    row->stopFlag->store (false);
    auto before = row->installed.any() ? row->installed.version : juce::String();
    row->setBusy (true, "Waiting");
    auto info = row->info;
    auto stop = row->stopFlag;
    auto* inst = installer.get();
    juce::Component::SafePointer<MainComponent> safe (this);

    jobs.addJob ([safe, info, stop, inst, before]
    {
        auto lastSent = std::make_shared<juce::uint32> (0);
        auto r = inst->install (info, [safe, id = info.id, stop, lastSent] (double p, const juce::String& w)
        {
            auto now = juce::Time::getMillisecondCounter();
            if (now - *lastSent > 60 || p >= 0.85)
            {
                *lastSent = now;
                juce::MessageManager::callAsync ([safe, id, p, w]
                {
                    if (safe != nullptr)
                        for (auto* rw : safe->rows)
                            if (rw->info.id == id && rw->busy)
                                rw->setProgress (p, w);
                });
            }
            return ! stop->load();
        });
        juce::MessageManager::callAsync ([safe, id = info.id, r, before]
        {
            if (safe == nullptr)
                return;
            for (auto* rw : safe->rows)
                if (rw->info.id == id)
                {
                    rw->setBusy (false);
                    rw->setInstalled (safe->installer->find (rw->info));
                    if (r.failed() && r.getErrorMessage() != "Stopped")
                        rw->setError (r.getErrorMessage());
                    // an update: what is new since the version before, shown once all updates are done
                    if (r.wasOk() && before.isNotEmpty() && compareVersions (rw->info.version, before) > 0
                        && safe->settings.getBoolValue (notesAfterUpdateKey, true))
                        safe->pendingNotes.push_back ({ rw->info.name, before, rw->info.version, before,
                                                        rw->info.notesSince (before), rw->info.page });
                }
            safe->refreshCounts();
            safe->layoutRows();
            if (! safe->isBusy() && ! safe->pendingNotes.empty())
            {
                auto entries = safe->pendingNotes;
                safe->pendingNotes.clear();
                showReleaseNotes (safe.getComponent(), "WHAT'S NEW", entries, &safe->settings);
            }
        });
    });
}

void MainComponent::showNotes (const juce::String& id)
{
    for (auto* r : rows)
        if (r->info.id == id)
        {
            NotesEntry e;
            e.name = r->info.name;
            e.installed = r->installed.any() ? r->installed.version : juce::String();
            e.notes = r->info.releases;
            e.page = r->info.page;
            showReleaseNotes (this, "RELEASE NOTES", { e }, &settings);
        }
}

void MainComponent::startPlugin (const juce::String& id)
{
    for (auto* r : rows)
        if (r->info.id == id)
        {
            if (r->info.isWeb())
                juce::URL (r->info.openUrl.isNotEmpty() ? r->info.openUrl : r->info.page).launchInDefaultBrowser();
            else if (r->installed.launch.isNotEmpty() && ! juce::File (r->installed.launch).startAsProcess())
                r->setError ("Could not start " + r->info.name + ".");
        }
}

void MainComponent::setInBackground (bool b)
{
    inBackground = b;
    // (hidden: the 20 Hz timer only repaints; it runs on while something is installed or the tests need it)
    if (b && ! isBusy() && options.autoInstall.isEmpty() && options.shot == juce::File())
        stopTimer();
    else if (! isTimerRunning())
        startTimerHz (20);
}

std::map<juce::String, juce::String> MainComponent::installedVersions() const
{
    std::map<juce::String, juce::String> m;
    for (auto* r : rows)
        if (r->installed.any())
            m[r->info.id] = r->installed.version;
    return m;
}

void MainComponent::showPlugin (const juce::String& id)
{
    auto* p = catalog.find (id);
    if (p == nullptr)
        return;
    search.clear();
    setTab (Tab::all);
    setSection (sectionOf (*p));
    for (auto* r : rows)
        if (r->info.id == id && r->isVisible())
            viewport.setViewPosition (0, juce::jmax (0, r->getY() - 8));
}

void MainComponent::setSection (Section s)
{
    section = s;
    stays.clear();
    for (int i = 0; i < 6; ++i)
        sectionButtons()[i]->setToggleState ((int) s == i, juce::dontSendNotification);
    settings.setValue ("section", s == Section::everything ? "all" : s == Section::tools ? "tools" : s == Section::instruments ? "instruments" : s == Section::drums ? "drums" : s == Section::fx ? "fx" : "synths");
    search.setTextToShowWhenEmpty (s == Section::everything ? "Search everything" : s == Section::tools ? "Search the tools" : s == Section::instruments ? "Search the instruments" : s == Section::drums ? "Search the drum machines"
                                   : s == Section::fx ? "Search the effects" : "Search the synths", colours::muted);
    refreshCounts();
    layoutRows();
    viewport.setViewPosition (0, 0);
    repaint();
}

// a newer P0RT4L: downloaded, put in place of this one and started; this one quits. If that does not work: the
// banner with GET IT (the download in the browser), and no new try for this version
void MainComponent::startSelfUpdate()
{
    selfUpdating = true;
    bannerColour = colours::cyan;
    bannerText = "Updating P0RT4L to " + catalog.hubVersion + " ...";
    bannerButton.setVisible (false);
    resized();
    repaint();

    auto file = catalog.hubFile;
    auto version = catalog.hubVersion;
    auto work = options.data.getChildFile ("self-update");
    auto args = options.args;
    args.removeString ("--tray");
    if (inBackground)
        args.add ("--tray");   // (the new P0RT4L stays in the background too)
    juce::Component::SafePointer<MainComponent> safe (this);
    fetches.addJob ([safe, file, version, work, args]
    {
        juce::File installed;
        auto r = updateSelf (file, work, runningApp(), [safe, version] (double p, const juce::String&)
        {
            juce::MessageManager::callAsync ([safe, version, p]
            {
                if (safe != nullptr && safe->selfUpdating)
                {
                    safe->bannerText = "Updating P0RT4L to " + version + " ... "
                                       + (p >= 0.0 ? juce::String (juce::roundToInt (p * 100.0)) + " %" : juce::String());
                    safe->repaint (safe->bannerArea);
                }
            });
            return true;
        }, installed);
        auto started = r.wasOk() && startUpdated (installed, args);
        juce::MessageManager::callAsync ([safe, r, started, version]
        {
            if (safe == nullptr)
                return;
            if (started)
            {
                juce::JUCEApplicationBase::quit();
                return;
            }
            safe->selfUpdating = false;
            safe->settings.setValue ("selfUpdateFailed", version);
            safe->bannerColour = colours::warn;
            ++safe->selfUpdateTries;
            safe->bannerText = "P0RT4L " + version + " could not update itself"
                               + (r.failed() ? ": " + r.getErrorMessage() : juce::String ("."));
            safe->showUpdateButton();
            safe->resized();
            safe->repaint();
        });
    });
}

// the banner's button for a newer P0RT4L: UPDATE NOW does it right here in P0RT4L. Only when that failed twice
// already: DOWNLOAD (the new version's file straight into the browser's downloads, no web page)
void MainComponent::showUpdateButton()
{
    if (selfUpdateTries < 2 && ! catalog.hubFile.isEmpty())
    {
        bannerButton.setButtonText ("UPDATE NOW");
        bannerButton.onClick = [this]
        {
            settings.removeValue ("selfUpdateFailed");
            startSelfUpdate();
        };
    }
    else
    {
        bannerButton.setButtonText ("DOWNLOAD");
        auto link = catalog.hubFile.url.isNotEmpty() ? catalog.hubFile.url : catalog.hubPage;
        bannerButton.onClick = [link] { juce::URL (link).launchInDefaultBrowser(); };
    }
    bannerButton.setVisible (true);
}

void MainComponent::stopPlugin (const juce::String& id)
{
    for (auto* r : rows)
        if (r->info.id == id)
            r->stopFlag->store (true);
}

void MainComponent::removePlugin (const juce::String& id)
{
    const PluginRow* row = nullptr;
    for (auto* r : rows)
        if (r->info.id == id)
            row = r;
    if (row == nullptr || row->busy)
        return;

    juce::StringArray where;
    for (auto& p : row->installed.paths)
        where.add (tilde (juce::File (p), options.home));
    auto name = row->info.name;
    juce::Component::SafePointer<MainComponent> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::NoIcon)
                                      .withTitle ("REMOVE " + name.toUpperCase() + "?")
                                      .withMessage ("This deletes:\n\n" + where.joinIntoString ("\n")
                                                    + "\n\nProjects that use it will miss it until you install it again."
                                                    + (Installer::needsAdmin (row->installed.paths)
                                                           ? "\n\nPart of it is in a folder for all users: your computer will ask you "
                                                             "to allow the change (an administrator's password)."
                                                           : juce::String()))
                                      .withButton ("REMOVE")
                                      .withButton ("CANCEL")
                                      .withAssociatedComponent (this),
                                  [safe, id] (int result)
                                  {
                                      if (safe == nullptr || result != 1)
                                          return;
                                      // (in the background: the system may ask for permission and wait for the answer)
                                      for (auto* r : safe->rows)
                                          if (r->info.id == id && ! r->busy)
                                          {
                                              r->setBusy (true, "Removing");
                                              auto info = r->info;
                                              auto* inst = safe->installer.get();
                                              safe->jobs.addJob ([safe, info, inst]
                                              {
                                                  auto res = inst->remove (info);
                                                  juce::MessageManager::callAsync ([safe, id = info.id, res]
                                                  {
                                                      if (safe == nullptr)
                                                          return;
                                                      for (auto* rw : safe->rows)
                                                          if (rw->info.id == id)
                                                          {
                                                              rw->setBusy (false);
                                                              rw->setInstalled (safe->installer->find (rw->info));
                                                              rw->setError (res.failed() ? res.getErrorMessage() : juce::String());
                                                          }
                                                      safe->refreshCounts();
                                                      safe->layoutRows();
                                                  });
                                              });
                                          }
                                  });
}

//======================================================================================================================
void MainComponent::setupFormats()
{
    for (auto k : installer->getPlaces().pluginKinds())
        formatKinds.add (k);      // (VST3, AU on the Mac, LV2 on Linux, CLAP)
    juce::Array<Kind> chosen;
    if (settings.containsKey (formatsKey))
        chosen = formatsFrom (settings.getValue (formatsKey));
    else
    {
        // the first time: VST3, and what P0RT4L already installed (so nothing someone has stops getting updates)
        chosen.add (Kind::vst3);
       #if JUCE_MAC
        chosen.add (Kind::au);    // (Logic and GarageBand only load AU)
       #endif
        for (auto k : installer->installedKinds())
            chosen.addIfNotAlreadyThere (k);
    }
   #if JUCE_MAC
    // once, for everyone who started an older P0RT4L (which ticked only VST3): AU ticked too, so Logic finds the plugins
    if (! settings.getBoolValue ("auTickedOnce", false))
    {
        chosen.addIfNotAlreadyThere (Kind::au);
        settings.setValue ("auTickedOnce", true);
    }
   #endif
    chosen.removeIf ([this] (Kind k) { return ! formatKinds.contains (k); });
    if (chosen.isEmpty())
        chosen.add (formatKinds.isEmpty() ? Kind::vst3 : formatKinds[0]);
    settings.setValue (formatsKey, formatsText (chosen));
    settings.saveIfNeeded();
    installer->setFormats (chosen);

    if (formatKinds.size() < 2)
        return;   // (only one format: nothing to choose)
    for (int i = 0; i < formatKinds.size(); ++i)
    {
        auto* t = formatToggles.add (new juce::ToggleButton (kindName (formatKinds[i])));
        t->setToggleState (chosen.contains (formatKinds[i]), juce::dontSendNotification);
        t->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        t->setTooltip ("Install and update the " + kindName (formatKinds[i]) + " version of the plugins");
        t->onClick = [this, i] { formatClicked (i); };
        addAndMakeVisible (t);
    }
}

void MainComponent::formatClicked (int index)
{
    auto* t = formatToggles[index];
    auto kind = formatKinds[index];
    juce::Array<Kind> chosen;
    for (int i = 0; i < formatToggles.size(); ++i)
        if (formatToggles[i]->getToggleState())
            chosen.add (formatKinds[i]);
    if (chosen.isEmpty())
    {
        t->setToggleState (true, juce::dontSendNotification);   // one format at least
        return;
    }
    settings.setValue (formatsKey, formatsText (chosen));
    settings.saveIfNeeded();
    installer->setFormats (chosen);

    // the installed plugins: which have this format, which not
    juce::StringArray with, without;
    for (auto* r : rows)
        if (r->installed.any() && ! r->info.isTool())
        {
            bool has = false;
            for (auto& p : r->installed.paths)
                has = has || kindOfPath (p) == kind;
            (has ? with : without).add (r->info.id);
        }

    juce::Component::SafePointer<MainComponent> safe (this);
    auto name = kindName (kind);
    if (t->getToggleState())
    {
        if (without.isEmpty())
            return;
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::NoIcon)
                                          .withTitle ("ADD " + name + "?")
                                          .withMessage ("Install the " + name + " version of the " + juce::String (without.size())
                                                        + (without.size() == 1 ? " plugin" : " plugins") + " you have now?\n\n"
                                                        + "Otherwise it comes with each plugin's next install or update.")
                                          .withButton ("ADD NOW")
                                          .withButton ("LATER")
                                          .withAssociatedComponent (this),
                                      [safe, without] (int result)
                                      {
                                          if (safe != nullptr && result == 1)
                                              for (auto& id : without)
                                                  safe->installPlugin (id);
                                      });
        return;
    }
    if (with.isEmpty())
        return;
    // unticked: asked once - the copies in this format are removed, or kept as they are (no more updates for them)
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::NoIcon)
                                      .withTitle ("REMOVE " + name + "?")
                                      .withMessage (juce::String (with.size()) + (with.size() == 1 ? " plugin is" : " plugins are")
                                                    + " installed as " + name + " too. Remove the " + name + " copies?\n\n"
                                                    + "Projects that use the " + name + " version will miss it. If you keep them, "
                                                    + "they stay as they are and get no more updates.")
                                      .withButton ("REMOVE")
                                      .withButton ("KEEP")
                                      .withAssociatedComponent (this),
                                  [safe, kind] (int result)
                                  {
                                      if (safe != nullptr && result == 1)
                                          safe->removeFormat (kind);
                                  });
}

void MainComponent::removeFormat (Kind kind)
{
    juce::Component::SafePointer<MainComponent> safe (this);
    for (auto* r : rows)
    {
        if (r->busy || ! r->installed.any() || r->info.isTool())
            continue;
        bool has = false;
        for (auto& p : r->installed.paths)
            has = has || kindOfPath (p) == kind;
        if (! has)
            continue;
        r->setBusy (true, "Removing " + kindName (kind));
        auto info = r->info;
        auto* inst = installer.get();
        jobs.addJob ([safe, info, inst, kind]
        {
            auto res = inst->remove (info, { kind });
            juce::MessageManager::callAsync ([safe, id = info.id, res]
            {
                if (safe == nullptr)
                    return;
                for (auto* rw : safe->rows)
                    if (rw->info.id == id)
                    {
                        rw->setBusy (false);
                        rw->setInstalled (safe->installer->find (rw->info));
                        rw->setError (res.failed() ? res.getErrorMessage() : juce::String());
                    }
                safe->refreshCounts();
                safe->layoutRows();
            });
        });
    }
}

void MainComponent::updateAll()
{
    for (auto* r : rows)
        if (r->status() == PluginRow::Status::update && ! r->busy)
            installPlugin (r->info.id);
}

void MainComponent::installCollection()
{
    collectionRun.clear();
    for (auto* r : rows)
        if (r->info.collection.isNotEmpty() && r->canInstall() && ! r->installed.any())
        {
            collectionRun.add (r->info.id);
            installPlugin (r->info.id);       // (one that is working already goes on)
        }
    layoutRows();
}

void MainComponent::stopCollection()
{
    for (auto& id : collectionRun)
        stopPlugin (id);
}

void MainComponent::refreshCollection()
{
    juce::String name;
    int total = 0, there = 0, failed = 0, working = 0;
    for (auto* r : rows)
    {
        if (r->info.collection.isEmpty() || ! r->canInstall())
            continue;
        name = r->info.collection;
        ++total;
        there += r->installed.any() ? 1 : 0;
        failed += ! r->installed.any() && r->error.isNotEmpty() ? 1 : 0;
        working += r->busy && collectionRun.contains (r->info.id) ? 1 : 0;
    }
    if (working == 0)
        collectionRun.clear();
    strip->set (name, total, there, failed, collectionRun.size() - working, collectionRun.size());
}

//======================================================================================================================
juce::Image MainComponent::imageFor (const juce::String& url)
{
    if (url.isEmpty())
        return {};
    {
        const juce::ScopedLock sl (imageLock);
        auto it = images.find (url);
        if (it != images.end())
            return it->second;
        if (imagesAsked.contains (url))
            return {};
        imagesAsked.add (url);
    }
    auto cache = options.data.getChildFile ("pictures").getChildFile (juce::String::toHexString (url.hashCode64()) + ".img");
    juce::Component::SafePointer<MainComponent> safe (this);
    fetches.addJob ([safe, url, cache]
    {
        juce::MemoryBlock mb;
        juce::String error;
        bool fresh = false;
        if (! cache.loadFileAsData (mb) || mb.isEmpty())
        {
            if (! fetch (url, mb, error))
                return;
            fresh = true;
        }
        auto img = juce::ImageFileFormat::loadFrom (mb.getData(), mb.getSize());
        if (! img.isValid())
            return;
        if (fresh)
        {
            cache.getParentDirectory().createDirectory();
            cache.replaceWithData (mb.getData(), mb.getSize());
        }
        // made small once here, so the list scrolls smoothly (twice the size on screen, for sharp high-DPI screens)
        if (img.getWidth() > 600)
            img = img.rescaled (600, juce::jmax (1, img.getHeight() * 600 / img.getWidth()), juce::Graphics::highResamplingQuality);
        juce::MessageManager::callAsync ([safe, url, img]
        {
            if (safe == nullptr)
                return;
            {
                const juce::ScopedLock sl (safe->imageLock);
                safe->images[url] = img;
            }
            for (auto* r : safe->rows)
                if (r->info.image == url)
                    r->repaint();
        });
    });
    return {};
}

//======================================================================================================================
void MainComponent::timerCallback()
{
    for (auto* r : rows)       // the running block of a download of unknown size
        if (r->busy && r->progress < 0.0)
            r->repaint();

    if (options.autoInstall.isNotEmpty() && ! loading && ! rows.isEmpty())
    {
        if (options.autoInstall == "collection")
            installCollection();
        else for (auto& id : juce::StringArray::fromTokens (options.autoInstall, ",", {}))
            installPlugin (id);
        options.autoInstall.clear();
    }

    if (options.shot != juce::File())
    {
        bool picturesThere = true;
        for (auto* r : rows)
            if (r->isVisible() && r->getBoundsInParent().getY() < viewport.getHeight())
            {
                const juce::ScopedLock sl (imageLock);
                if (images.find (r->info.image) == images.end())
                    picturesThere = false;
            }
        if ((! loading && picturesThere && ! isBusy() && ++shotWait > 4) || ++shotWait > 600)
            takeShot();
    }
}

void MainComponent::takeShot()
{
    auto shot = options.shot;
    options.shot = juce::File();
    auto img = createComponentSnapshot (getLocalBounds(), true, 1.0f);
    if (options.shotTab == "folders")   // (--tab folders: the FOLDERS window instead)
    {
        FoldersPanel panel (settings, Places::defaults (options.home), options.home, [] {}, [] {});
        img = panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f);
    }
    shot.deleteFile();
    juce::FileOutputStream out (shot);
    juce::PNGImageFormat().writeImageToStream (img, out);
    out.flush();
    juce::JUCEApplicationBase::quit();
}

//======================================================================================================================
void MainComponent::paint (juce::Graphics& g)
{
    using namespace colours;
    auto& look = Look::get();
    g.fillAll (bg);

    // header: the logo, the name, the line under it
    auto head = getLocalBounds().removeFromTop (88).reduced (20, 14);
    auto logoBox = head.removeFromLeft (60);
    g.drawImage (logo, logoBox.toFloat(), juce::RectanglePlacement::centred);
    g.setColour (line);
    g.drawRect (logoBox, 1);
    head.removeFromLeft (16);
    g.setColour (text);
    g.setFont (look.mono (30.0f, 2).withExtraKerningFactor (0.14f));
    g.drawText ("P0RT4L", head.removeFromTop (36), juce::Justification::bottomLeft);
    g.setColour (cyan);
    g.setFont (look.mono (12.0f, 1).withExtraKerningFactor (0.2f));
    g.drawText ("SWTDR34MZ PLUGIN HUB  //  v" + juce::String (P0RT4L_VERSION_STRING), head.removeFromTop (20),
                juce::Justification::centredLeft);

    g.setColour (line);
    g.fillRect (0, 88, getWidth(), 1);
    g.fillRect (0, tabsBottom, getWidth(), 1);

    if (bannerText.isNotEmpty())
    {
        g.setColour (bannerColour.withAlpha (0.12f));
        g.fillRect (bannerArea);
        g.setColour (bannerColour);
        g.fillRect (bannerArea.withWidth (3));
        g.setFont (look.sans (15.0f, 1));
        g.drawFittedText (bannerText, bannerArea.reduced (16, 0).withTrimmedRight (bannerButton.isVisible() ? 140 : 0),
                          juce::Justification::centredLeft, 2, 1.0f);
    }

    // the list is empty: why
    if (rows.isEmpty() || listHolder.getHeight() <= 1)
    {
        g.setColour (muted);
        g.setFont (look.mono (14.0f, 1));
        juce::String msg = loading && rows.isEmpty() ? "LOADING THE PLUGINS ..."
                         : rows.isEmpty()           ? "NO PLUGINS TO SHOW"
                         : section == Section::tools && tab == Tab::all && search.isEmpty() ? "NO TOOLS IN THE LIST YET"
                         : tab == Tab::installed    ? "NOTHING INSTALLED YET"
                         : tab == Tab::notInstalled ? "EVERYTHING IS INSTALLED"
                         : tab == Tab::updates      ? "EVERYTHING IS UP TO DATE"
                                                    : "NOTHING FOUND";
        g.drawText (msg, viewport.getBounds(), juce::Justification::centred);
    }

    // footer: where things go
    auto foot = footArea;
    g.setColour (line);
    g.fillRect (foot.removeFromTop (1));
    juce::StringArray parts;
    auto pl = installer->getPlaces();
    for (auto k : pl.kinds())
        if (k != Kind::clap && (k != Kind::app || section == Section::tools || section == Section::everything))
            parts.add (kindName (k) + "  " + tilde (pl.folderFor (k), options.home));
    auto textArea = foot.reduced (20, 0).withTrimmedRight (270);
    if (! formatToggles.isEmpty())
    {
        g.setColour (cyan);
        g.setFont (look.mono (13.0f, 2).withExtraKerningFactor (0.1f));
        g.drawText ("INSTALL", textArea.removeFromLeft (formatsLabelWidth), juce::Justification::centredLeft);
        textArea.removeFromLeft (84 * formatToggles.size() + 16);
    }
    g.setColour (muted);
    g.setFont (look.mono (12.0f));
    g.drawFittedText (parts.joinIntoString ("     "), textArea, juce::Justification::centredLeft, 1, 0.7f);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (88).reduced (20, 0);
    updateAllButton.setBounds (head.removeFromRight (190).withSizeKeepingCentre (190, 38));
    head.removeFromRight (10);
    refreshButton.setBounds (head.removeFromRight (120).withSizeKeepingCentre (120, 38));
    head.removeFromLeft (340);     // (the logo and the name)
    // the sections, as wide as their names (the hidden ones left out)
    juce::Array<juce::TextButton*> shown;
    int want = 0;
    for (auto* b : { &sectionAll, &sectionSynths, &sectionDrums, &sectionInstruments, &sectionFx, &sectionTools })    // (ALL first)
        if (b->isVisible())
        {
            shown.add (b);
            want += (int) juce::GlyphArrangement::getStringWidth (Look::get().mono (16.0f, 2).withExtraKerningFactor (0.12f), b->getButtonText()) + 34;
        }
    auto sec = head.withTrimmedRight (16).withSizeKeepingCentre (juce::jmin (head.getWidth() - 16, want), 44);
    for (auto* b : shown)
    {
        auto w = (int) juce::GlyphArrangement::getStringWidth (Look::get().mono (16.0f, 2).withExtraKerningFactor (0.12f), b->getButtonText()) + 34;
        b->setBounds (sec.removeFromLeft (juce::roundToInt (w * (double) sec.getWidth() / juce::jmax (1, want))));
        want -= w;
    }

    auto tabs = r.removeFromTop (54).reduced (12, 8);
    auto right = tabs.removeFromRight (juce::jmin (500, tabs.getWidth() / 2)).withTrimmedRight (8);
    sortButton.setBounds (right.removeFromRight (210).withSizeKeepingCentre (210, 34));
    right.removeFromRight (10);
    search.setBounds (right.withSizeKeepingCentre (right.getWidth(), 34));
    {
        const int tabW[] = { 110, 160, 200, 150 };   // (as wide as their names and counts)
        auto scale = juce::jmin (1.0, tabs.getWidth() / 620.0);
        int i = 0;
        for (auto* t : { &tabAll, &tabInstalled, &tabNotInstalled, &tabUpdates })
            t->setBounds (tabs.removeFromLeft (juce::roundToInt (tabW[i++] * scale)));
    }
    tabsBottom = 88 + 54;

    footArea = r.removeFromBottom (48);
    foldersButton.setBounds (footArea.withTrimmedRight (20).removeFromRight (110).withSizeKeepingCentre (110, 30)
                                 .translated (-140, 0));
    openButton.setBounds (footArea.withTrimmedRight (20).removeFromRight (130).withSizeKeepingCentre (130, 30));
    {
        auto f = footArea.withTrimmedLeft (20 + formatsLabelWidth);
        for (auto* t : formatToggles)
            t->setBounds (f.removeFromLeft (84).withSizeKeepingCentre (84, 30));
    }

    bannerArea = {};
    if (bannerText.isNotEmpty())
    {
        bannerArea = r.removeFromTop (52).reduced (20, 8);
        if (bannerButton.isVisible())
            bannerButton.setBounds (bannerArea.withTrimmedRight (8).removeFromRight (120).withSizeKeepingCentre (120, 30));
    }
    viewport.setBounds (r.reduced (20, 12));
    layoutRows();
}
} // namespace p0rt4l
