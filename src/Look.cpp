#include "Look.h"
#include <BinaryData.h>

namespace p0rt4l
{
static Look* current = nullptr;

Look& Look::get()
{
    jassert (current != nullptr);
    return *current;
}

Look::Look()
{
    current = this;
    auto face = [] (const void* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
    sansFaces[0] = face (BinaryData::SpaceGroteskRegular_ttf, BinaryData::SpaceGroteskRegular_ttfSize);
    sansFaces[1] = face (BinaryData::SpaceGroteskMedium_ttf, BinaryData::SpaceGroteskMedium_ttfSize);
    sansFaces[2] = face (BinaryData::SpaceGroteskBold_ttf, BinaryData::SpaceGroteskBold_ttfSize);
    monoFaces[0] = face (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize);
    monoFaces[1] = face (BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize);
    monoFaces[2] = face (BinaryData::JetBrainsMonoExtraBold_ttf, BinaryData::JetBrainsMonoExtraBold_ttfSize);

    using namespace colours;
    setColourScheme ({ bg, panel, panel2, line, text, cyan, bg, cyan, text });
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::DocumentWindow::backgroundColourId, bg);
    setColour (juce::TextButton::buttonColourId, bg);
    setColour (juce::TextButton::textColourOffId, cyan);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::TextEditor::backgroundColourId, panel);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, cyan);
    setColour (juce::TextEditor::highlightColourId, cyanDim);
    setColour (juce::CaretComponent::caretColourId, cyan);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ScrollBar::thumbColourId, cyan.withAlpha (0.55f));
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, cyan);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cyanDim);
    setColour (juce::PopupMenu::highlightedTextColourId, cyan);
    setColour (juce::TooltipWindow::backgroundColourId, panel2);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);

    setDefaultSansSerifTypeface (sansFaces[0]);
}

Look::~Look()
{
    if (current == this)
        current = nullptr;
}

juce::Font Look::sans (float h, int w) const { return juce::Font (juce::FontOptions (sansFaces[juce::jlimit (0, 2, w)]).withHeight (h)); }
juce::Font Look::mono (float h, int w) const { return juce::Font (juce::FontOptions (monoFaces[juce::jlimit (0, 2, w)]).withHeight (h)); }

juce::Typeface::Ptr Look::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return f.isBold() ? sansFaces[2] : sansFaces[0];
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void styleButton (juce::Button& b, const char* kind)
{
    b.getProperties().set ("kind", juce::String (kind));
    b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    b.repaint();
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    using namespace colours;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto kind = b.getProperties()["kind"].toString();
    auto on = b.getToggleState();
    auto accent = kind == "danger" ? bad : cyan;
    auto alpha = b.isEnabled() ? 1.0f : 0.35f;

    if (kind == "tab" || kind == "section")
    {
        if (over)
        {
            g.setColour (cyan.withAlpha (0.08f));
            g.fillRect (r);
        }
        return;
    }
    if (kind == "solid" || on)
    {
        g.setColour (accent.withAlpha (alpha * (down ? 0.75f : over ? 0.9f : 1.0f)));
        g.fillRect (r);
        if (over && b.isEnabled())   // the glow of the website's buttons
        {
            g.setColour (accent.withAlpha (0.18f));
            g.drawRect (r.expanded (2.0f), 2.0f);
        }
        return;
    }
    g.setColour (accent.withAlpha ((over ? 0.16f : 0.0f) + (down ? 0.1f : 0.0f)));
    g.fillRect (r);
    g.setColour (accent.withAlpha (alpha * (over ? 1.0f : 0.55f)));
    g.drawRect (r, 1.0f);
}

void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    using namespace colours;
    auto box = juce::Rectangle<float> (1.5f, (float) b.getHeight() * 0.5f - 9.0f, 18.0f, 18.0f);
    auto on = b.getToggleState();
    if (on)
    {
        g.setColour (cyan);
        g.fillRect (box);
        juce::Path tick;   // the tick, in black on the cyan box
        tick.startNewSubPath (box.getX() + 4.0f, box.getCentreY() + 0.5f);
        tick.lineTo (box.getX() + 7.5f, box.getBottom() - 4.5f);
        tick.lineTo (box.getRight() - 4.0f, box.getY() + 5.0f);
        g.setColour (bg);
        g.strokePath (tick, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setColour (cyan.withAlpha (over ? 0.16f : 0.0f));
        g.fillRect (box);
        g.setColour (cyan.withAlpha (over ? 1.0f : 0.55f));
        g.drawRect (box, 1.0f);
    }
    g.setColour (over || on ? text : muted);
    g.setFont (sans (14.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (30), juce::Justification::centredLeft, 1, 0.85f);
}

juce::Font Look::getTextButtonFont (juce::TextButton& b, int h)
{
    if (b.getProperties()["kind"].toString() == "section")
        return mono (16.0f, 2).withExtraKerningFactor (0.12f);
    return mono (juce::jmin (14.0f, (float) h * 0.42f), 1).withExtraKerningFactor (0.08f);
}

void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    using namespace colours;
    auto kind = b.getProperties()["kind"].toString();
    auto on = b.getToggleState();
    juce::Colour c = (kind == "solid" || (on && kind != "tab" && kind != "section")) ? bg : kind == "danger" ? bad : cyan;
    if (kind == "tab" || kind == "section")
        c = on ? cyan : (over ? text : muted);
    if (! b.isEnabled())
        c = c.withAlpha (0.4f);
    g.setColour (c);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 2), juce::Justification::centred, 1, 0.8f);
    if ((kind == "tab" || kind == "section") && on)
    {
        g.setColour (cyan);
        g.fillRect (b.getLocalBounds().removeFromBottom (kind == "section" ? 3 : 2).reduced (8, 0));
    }
}

void Look::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart,
                          int thumbSize, bool over, bool down)
{
    juce::Rectangle<int> thumb = vertical ? juce::Rectangle<int> (x + 3, thumbStart, w - 6, thumbSize)
                                          : juce::Rectangle<int> (thumbStart, y + 3, thumbSize, h - 6);
    g.setColour (colours::cyan.withAlpha (down ? 0.8f : over ? 0.6f : 0.35f));
    g.fillRect (thumb);
}

void Look::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (colours::panel);
    g.fillRect (0, 0, w, h);
}

void Look::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? colours::cyan : colours::line);
    g.drawRect (0, 0, w, h, 1);
}

void Look::drawAlertBox (juce::Graphics& g, juce::AlertWindow& a, const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    g.fillAll (colours::panel);
    g.setColour (colours::cyan);
    g.drawRect (a.getLocalBounds(), 1);
    g.setColour (colours::text);
    layout.draw (g, textArea.toFloat());
}
} // namespace p0rt4l
