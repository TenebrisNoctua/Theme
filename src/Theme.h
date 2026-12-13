#pragma once

#include "Options.h"

// What each platform's Theme file implements, run on the gui library's main thread
namespace Noctua::Theme {

// Readies the platform's theming as the library loads, at startup before any window is made
void startPlatform();

// Themes the window, the platform's object of a gui Window, and the controls it has and gets later. Its own
// options take the fields options has, over the defaults. Each platform uses the options it has a look for.
void applyTheme(void* window, const Options& options);

// The defaults take the fields options has, and the windows themed are themed again with them
void configureTheme(const Options& options);

// The scheme the window is drawn in now, Light or Dark
ColorScheme schemeOf(void* window);

// Watch the window for changes in theme, or if it's been closed
bool watchWindow(void* window);

// The schemes windows are drawn in may have changed
void schemesChanged();
// A window watched closed
void windowClosed(void* window);

} // namespace Noctua::Theme
