#import <Cocoa/Cocoa.h>

#include "Theme.h"

#include <algorithm>
#include <vector>

@interface NoctuaThemeObserver : NSObject
@end

@implementation NoctuaThemeObserver

- (void)observeValueForKeyPath:(NSString*)keyPath ofObject:(id)object change:(NSDictionary<NSKeyValueChangeKey, id>*)change context:(void*)context {
    (void)keyPath;
    (void)object;
    (void)change;
    (void)context;
    // Once the windows have it too
    dispatch_async(dispatch_get_main_queue(), ^{
        Noctua::Theme::schemesChanged();
    });
}

- (void)windowWillClose:(NSNotification*)notification {
    Noctua::Theme::windowClosed((__bridge void*)notification.object);
}

@end

// macOS draws its controls in the system's look, light or dark by each window's appearance. Only ColorScheme
// changes anything.
namespace Noctua::Theme {

namespace {

// A window themed, gone from the list once the gui library lets it go
struct ThemedWindow {
    __weak NSWindow* window;
    // Its own options, over the defaults
    Options options;
};

// Only used on the main thread
std::vector<ThemedWindow> windows;
Options defaults;

// nil follows the system's appearance, and changes with it
NSAppearance* appearanceOf(ColorScheme scheme) {
    if (@available(macOS 10.14, *)) {
        if (scheme == ColorScheme::Dark) return [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    }
    if (scheme == ColorScheme::Light) return [NSAppearance appearanceNamed:NSAppearanceNameAqua];
    return nil;
}

void themeWindow(ThemedWindow& themed) {
    Options options = defaults;
    options.merge(themed.options);
    [themed.window setAppearance:appearanceOf(options.colorScheme.value_or(ColorScheme::System))];
}

void forgetReleased() {
    windows.erase(std::remove_if(windows.begin(), windows.end(), [](const ThemedWindow& themed) { return themed.window == nil; }), windows.end());
}

} // namespace

void startPlatform() {}

void applyTheme(void* native, const Options& options) {
    @autoreleasepool {
        NSWindow* window = (__bridge NSWindow*)native;
        forgetReleased();
        auto found = std::find_if(windows.begin(), windows.end(), [&](const ThemedWindow& themed) { return themed.window == window; });
        if (found == windows.end()) {
            windows.push_back({ window, {} });
            found = windows.end() - 1;
        }
        found->options.merge(options);
        themeWindow(*found);
    }
}

void configureTheme(const Options& options) {
    @autoreleasepool {
        defaults.merge(options);
        forgetReleased();
        for (ThemedWindow& themed : windows) themeWindow(themed);
    }
}

// Light before macOS 10.14, which has no dark appearance
ColorScheme schemeOf(void* native) {
    @autoreleasepool {
        if (@available(macOS 10.14, *)) {
            NSWindow* window = (__bridge NSWindow*)native;
            NSAppearanceName name = [window.effectiveAppearance bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
            if ([name isEqualToString:NSAppearanceNameDarkAqua]) return ColorScheme::Dark;
        }
        return ColorScheme::Light;
    }
}

bool watchWindow(void* window) {
    (void)window;
    static NoctuaThemeObserver* observer = [] {
        NoctuaThemeObserver* made = [[NoctuaThemeObserver alloc] init];
        [[NSNotificationCenter defaultCenter] addObserver:made selector:@selector(windowWillClose:) name:NSWindowWillCloseNotification object:nil];
        if (@available(macOS 10.14, *)) {
            [NSApp addObserver:made forKeyPath:@"effectiveAppearance" options:0 context:nullptr];
        }
        return made;
    }();
    (void)observer;
    return true;
}

} // namespace Noctua::Theme
