// P0RT4L updates itself: when the list says there is a newer P0RT4L, it downloads it, puts it in place of the running
// one and starts it (the old one quits). Without admin rights where possible:
//   Windows / Linux   the running program is renamed to <name>.old (allowed while it runs), the new one takes its name
//   Mac               the running P0RT4L.app is renamed to P0RT4L.app.old next to it, the new app takes its place
// The .old is deleted at the next start. Where P0RT4L may not write (e.g. an app in a folder without rights), it says so
// and the download is opened in the browser instead.
#pragma once
#include "Catalog.h"
#include "Installer.h"

namespace p0rt4l
{
// what is replaced: the running program (Windows, Linux) or the running .app (Mac)
juce::File runningApp();

// the leftovers of the last update (<name>.old): deleted
void cleanUpAfterUpdate();

// downloads the new P0RT4L into work and puts it in place of `app`; `installed` is then what to start
juce::Result updateSelf (const FileRef& file, const juce::File& work, const juce::File& app, const Progress& progress,
                         juce::File& installed);

// starts the new P0RT4L (with --updated, so it may start while this one is still quitting) and the same options
bool startUpdated (const juce::File& installed, const juce::StringArray& args);
} // namespace p0rt4l
