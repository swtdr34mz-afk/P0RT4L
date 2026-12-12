// The look of the website: black, cyan #00f6ff, Space Grotesk for text and JetBrains Mono for names, buttons and
// numbers (both in the app, so it looks the same everywhere).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace p0rt4l
{
namespace colours
{
    const juce::Colour bg      { 0xff000000 };
    const juce::Colour panel   { 0xff05090a };
    const juce::Colour panel2  { 0xff0a1314 };
    const juce::Colour line    { 0xff123033 };
    const juce::Colour cyan    { 0xff00f6ff };
    const juce::Colour cyanDim { 0x3300f6ff };
    const juce::Colour text    { 0xffd9fbfc };
    const juce::Colour muted   { 0xff7a9799 };
    const juce::Colour tag     { 0xff9fe9ec };
    const juce::Colour warn    { 0xffffb020 };
    const juce::Colour bad     { 0xffff4d6a };
    const juce::Colour good    { 0xff3dffa8 };
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    ~Look() override;

    // weight: 0 regular, 1 medium/bold, 2 extra bold
    juce::Font sans (float height, int weight = 0) const;
    juce::Font mono (float height, int weight = 0) const;

    static Look& get();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart,
                        int thumbSize, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    juce::Font getAlertWindowTitleFont() override { return mono (17.0f, 2); }
    juce::Font getAlertWindowMessageFont() override { return sans (15.0f); }
    juce::Font getAlertWindowFont() override { return sans (14.0f); }
    juce::Font getPopupMenuFont() override { return sans (15.0f); }
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;

private:
    juce::Typeface::Ptr sansFaces[3], monoFaces[3];
};

// a button: "solid" (filled cyan, black text - the main action), "ghost" (cyan outline) or "danger"
void styleButton (juce::Button&, const char* kind);

// the setting "show the release notes after an update" (on unless switched off)
const char* const notesAfterUpdateKey = "notesAfterUpdate";
const char* const formatsKey = "formats";       // the plugin formats to install, e.g. "VST3,AU"
constexpr int formatsLabelWidth = 84;          // (the footer's INSTALL)
} // namespace p0rt4l
