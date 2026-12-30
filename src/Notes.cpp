#include "Notes.h"
#include "Look.h"

namespace p0rt4l
{
// one line of Markdown, with **bold**, `code` and [text](link) inside
static void appendInline (juce::AttributedString& as, const juce::String& line, const juce::Font& normal, const juce::Font& bold,
                          const juce::Font& code, juce::Colour colour)
{
    auto& look = Look::get();
    juce::ignoreUnused (look);
    juce::String run;
    bool inBold = false;
    auto flush = [&] (const juce::Font& f, juce::Colour c)
    {
        if (run.isNotEmpty())
            as.append (run, f, c);
        run.clear();
    };
    for (int i = 0; i < line.length();)
    {
        auto rest = line.substring (i);
        if (rest.startsWith ("**"))
        {
            flush (inBold ? bold : normal, colour);
            inBold = ! inBold;
            i += 2;
            continue;
        }
        if (rest.startsWith ("`") && rest.indexOfChar (1, '`') > 0)
        {
            flush (inBold ? bold : normal, colour);
            auto end = rest.indexOfChar (1, '`');
            run = rest.substring (1, end);
            flush (code, colours::tag);
            i += end + 1;
            continue;
        }
        if (rest.startsWith ("[") && rest.indexOf ("](") > 0 && rest.indexOfChar (rest.indexOf ("]("), ')') > 0)
        {
            auto close = rest.indexOf ("](");
            flush (inBold ? bold : normal, colour);
            run = rest.substring (1, close);
            flush (inBold ? bold : normal, colours::cyan);
            i += rest.indexOfChar (close, ')') + 1;
            continue;
        }
        run << rest.substring (0, 1);
        ++i;
    }
    flush (inBold ? bold : normal, colour);
}

static juce::String niceDate (const juce::String& iso)
{
    if (iso.length() < 10)
        return {};
    auto t = juce::Time::fromISO8601 (iso);
    return t.toMilliseconds() > 0 ? t.formatted ("%d %b %Y") : iso.substring (0, 10);
}

juce::AttributedString notesText (const std::vector<NotesEntry>& entries)
{
    using namespace colours;
    auto& look = Look::get();
    const float big = 1.9f;   // users found the notes too small: everything in the notes almost twice as big
    auto body = look.sans (big * 15.5f), bodyBold = look.sans (big * 15.5f, 2), code = look.mono (big * 14.0f);
    juce::AttributedString as;
    as.setWordWrap (juce::AttributedString::byWord);
    as.setLineSpacing (big * 3.0f);

    bool firstEntry = true;
    for (auto& e : entries)
    {
        if (! firstEntry)
            as.append ("\n\n", body, text);
        firstEntry = false;
        if (entries.size() > 1 || e.from.isNotEmpty())
        {
            as.append (e.name, look.mono (big * 21.0f, 2), text);
            if (e.from.isNotEmpty())
                as.append ("   v" + e.from + "  >  v" + e.to, look.mono (big * 15.0f, 1), cyan);
            else if (e.to.isNotEmpty())
                as.append ("   v" + e.to, look.mono (big * 15.0f, 1), cyan);
            as.append ("\n", body, text);
        }
        if (e.notes.empty())
        {
            as.append ("\nNo notes for this version.", body, muted);
            continue;
        }
        for (auto& r : e.notes)
        {
            auto isNew = e.installed.isNotEmpty() && compareVersions (r.version, e.installed) > 0;
            as.append ("\n", body, text);
            as.append ("v" + r.version, look.mono (big * 16.0f, 2), cyan);
            auto d = niceDate (r.date);
            if (d.isNotEmpty())
                as.append ("   " + d, look.mono (big * 13.0f), muted);
            if (isNew)
                as.append ("   NEW", look.mono (big * 13.0f, 2), warn);
            as.append ("\n", body, text);

            auto lines = juce::StringArray::fromLines (r.notes.trim().isEmpty() ? juce::String ("(no notes written for this version)") : r.notes);
            bool lastEmpty = false;
            for (auto line : lines)
            {
                line = line.trimEnd();
                auto t = line.trimStart();
                if (t.isEmpty())
                {
                    if (! lastEmpty)
                        as.append ("\n", look.sans (big * 8.0f), text);
                    lastEmpty = true;
                    continue;
                }
                lastEmpty = false;
                if (t.startsWith ("#"))
                {
                    auto h = t.trimCharactersAtStart ("# ");
                    if (h == r.version || h == "v" + r.version)
                        continue;   // (the version's own heading: shown above already)
                    appendInline (as, h, bodyBold, bodyBold, code, text);
                }
                else if (t.startsWith ("- ") || t.startsWith ("* ") || t.startsWith (juce::String::fromUTF8 ("\xe2\x80\xa2 ")))
                {
                    auto indent = line.length() - t.length() >= 2 ? "      " : "  ";
                    as.append (juce::String (indent) + juce::String::fromUTF8 ("\xe2\x80\xa2  "), body, cyan);
                    appendInline (as, t.substring (2).trimStart(), body, bodyBold, code, text.withAlpha (0.92f));
                }
                else
                    appendInline (as, t, body, bodyBold, code, text.withAlpha (0.92f));
                as.append ("\n", body, text);
            }
        }
    }
    return as;
}

//======================================================================================================================
namespace
{
    class NotesText : public juce::Component
    {
    public:
        explicit NotesText (juce::AttributedString s) : as (std::move (s)) {}

        void layoutFor (int width)
        {
            layout.createLayout (as, (float) width);
            setSize (width, (int) std::ceil (layout.getHeight()) + 24);
        }

        void paint (juce::Graphics& g) override { layout.draw (g, getLocalBounds().toFloat()); }

    private:
        juce::AttributedString as;
        juce::TextLayout layout;
    };

    class NotesPanel : public juce::Component
    {
    public:
        NotesPanel (const juce::String& t, const std::vector<NotesEntry>& entries, juce::PropertiesFile* s)
            : title (t), text (notesText (entries)), settings (s)
        {
            if (settings != nullptr)
            {
                addAndMakeVisible (afterUpdate);
                afterUpdate.setMouseCursor (juce::MouseCursor::PointingHandCursor);
                afterUpdate.setToggleState (settings->getBoolValue (notesAfterUpdateKey, true), juce::dontSendNotification);
                afterUpdate.onClick = [this]
                {
                    settings->setValue (notesAfterUpdateKey, afterUpdate.getToggleState());
                    settings->saveIfNeeded();
                };
            }
            addAndMakeVisible (viewport);
            viewport.setViewedComponent (&text, false);
            viewport.setScrollBarsShown (true, false);
            viewport.setSingleStepSizes (0, 30);
            addAndMakeVisible (close);
            styleButton (close, "solid");
            close.onClick = [this]
            {
                if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                    dw->exitModalState (0);
            };
            if (entries.size() == 1)
                subtitle = entries[0].from.isNotEmpty() ? "Updated just now - what is new since your version" : entries[0].name;
            else
                subtitle = juce::String ((int) entries.size()) + " plugins updated";
            // bigger for the bigger text, but never larger than the screen
            auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                          ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea : juce::Rectangle<int> (0, 0, 1280, 900);
            setSize (juce::jmin (960, area.getWidth() - 80), juce::jmin (820, area.getHeight() - 120));
        }

        void paint (juce::Graphics& g) override
        {
            using namespace colours;
            auto& look = Look::get();
            g.fillAll (panel);
            g.setColour (cyan);
            g.setFont (look.mono (22.0f, 2).withExtraKerningFactor (0.12f));
            g.drawText (title, 24, 12, getWidth() - 48, 30, juce::Justification::centredLeft);
            g.setColour (muted);
            g.setFont (look.sans (18.0f));
            g.drawText (subtitle, 24, 42, getWidth() - 48, 20, juce::Justification::centredLeft);
            g.setColour (line);
            g.fillRect (0, 70, getWidth(), 1);
            g.fillRect (0, getHeight() - 64, getWidth(), 1);
        }

        void resized() override
        {
            viewport.setBounds (getLocalBounds().withTrimmedTop (71).withTrimmedBottom (65).reduced (24, 0));
            text.layoutFor (viewport.getWidth() - viewport.getScrollBarThickness() - 8);
            auto bottom = getLocalBounds().removeFromBottom (64).reduced (24, 14);
            close.setBounds (bottom.removeFromRight (120));
            bottom.removeFromRight (16);
            if (afterUpdate.isVisible())
                afterUpdate.setBounds (bottom);
        }

    private:
        juce::String title, subtitle;
        NotesText text;
        juce::Viewport viewport;
        juce::TextButton close { "CLOSE" };
        juce::PropertiesFile* settings;
        juce::ToggleButton afterUpdate { "Show after every update" };
    };
} // namespace

void showReleaseNotes (juce::Component* centreAround, const juce::String& title, const std::vector<NotesEntry>& entries,
                       juce::PropertiesFile* settings)
{
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new NotesPanel (title, entries, settings));
    o.dialogTitle = title;
    o.dialogBackgroundColour = colours::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.componentToCentreAround = centreAround;
    o.launchAsync();
}
} // namespace p0rt4l
