// RELEASE NOTES: what is new in a plugin, in a window of P0RT4L (no file, no web page). Shown with the plugin's
// RELEASE NOTES button, and by itself after updates (then the notes of every version that was skipped, for all the
// plugins updated, in one window).
#pragma once
#include "Catalog.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>

namespace p0rt4l
{
struct NotesEntry
{
    juce::String name;                 // PROBLEM 12
    juce::String from, to;             // after an update: the versions before and now (empty: just the notes)
    juce::String installed;            // the version installed: the notes newer than it are marked NEW
    std::vector<ReleaseNote> notes;    // newest first
    juce::String page;                 // the GitHub page
};

// the window; `title` e.g. "RELEASE NOTES" or "WHAT'S NEW". With `settings` it has the tick "Show after every
// update" (the setting notesAfterUpdateKey), so the window after updates can be switched off and on again.
void showReleaseNotes (juce::Component* centreAround, const juce::String& title, const std::vector<NotesEntry>& entries,
                       juce::PropertiesFile* settings = nullptr);

// the notes' text (a little Markdown: headings, bullets, **bold**, `code`, [links]) as styled text - for the window
// and the tests
juce::AttributedString notesText (const std::vector<NotesEntry>& entries);
} // namespace p0rt4l
