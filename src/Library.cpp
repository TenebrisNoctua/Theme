#include "Library.h"
#include "IGuiModule.h"
#include "Options.h"
#include "SignalCore.h"
#include "Theme.h"

#include "lua.h"
#include "lualib.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Noctua::Theme {

namespace {

ILuauHost* host = nullptr;

struct Watched {
    int signal;
    ColorScheme scheme;
};

std::unordered_map<void*, Watched> watched;

const char* schemeName(ColorScheme scheme) {
    return scheme == ColorScheme::Dark ? "Dark" : "Light";
}

// The native handle of the gui Window at index, erroring for anything else or a closed window
void* windowArg(lua_State* L, int index) {
    luaL_checkany(L, index);
    lua_pushvalue(L, index);
    Luwow::Engine::Message message;
    message.topic = Luwow::Gui::Topics::NativeHandle;
    message.state = L;
    bool handled = host->request(message);
    lua_pop(L, 1);

    char type[32] = {};
    uintptr_t address = 0;
    bool window = handled && message.result == 1
        && std::sscanf(message.data.c_str(), "%31s %" SCNuPTR, type, &address) == 2
        && std::strcmp(type, "Window") == 0;
    if (!window) luaL_typeerror(L, index, "Window");
    if (!address) luaL_error(L, "the window is closed");
    return reinterpret_cast<void*>(address);
}

void runWork(void* work) {
    (*static_cast<const std::function<void()>*>(work))();
}

// Runs work on the gui library's main thread, where its windows are used, or right here without the gui library
void onMainThread(lua_State* L, const std::function<void()>& work) {
    Luwow::Engine::Message message;
    message.topic = Luwow::Gui::Topics::RunOnMainThread;
    message.state = L;
    message.data = std::to_string(reinterpret_cast<uintptr_t>(&runWork)) + " " + std::to_string(reinterpret_cast<uintptr_t>(&work));
    if (!host->request(message)) work();
    else if (message.result != 1) luaL_error(L, "the gui library's main loop has ended");
}

// theme.configure(options)
int configure(lua_State* L) {
    Options options = readOptions(L, 1);
    onMainThread(L, [&] {
        configureTheme(options);
        schemesChanged();
    });
    return 0;
}

// theme.apply(window, options?)
int apply(lua_State* L) {
    void* window = windowArg(L, 1);
    Options options = lua_isnoneornil(L, 2) ? Options() : readOptions(L, 2);
    onMainThread(L, [&] {
        applyTheme(window, options);
        schemesChanged();
    });
    return 0;
}

// theme.getColorScheme(window)
int getColorScheme(lua_State* L) {
    void* window = windowArg(L, 1);
    ColorScheme scheme = ColorScheme::Light;
    onMainThread(L, [&] { scheme = schemeOf(window); });
    lua_pushstring(L, schemeName(scheme));
    return 1;
}

// theme.bindToColorSchemeChanged(window)
int bindToColorSchemeChanged(lua_State* L) {
    void* window = windowArg(L, 1);
    bool open = true;
    onMainThread(L, [&] {
        Luwow::Engine::StateLock lock(host);
        auto found = watched.find(window);
        if (found != watched.end()) {
            lua_getref(L, found->second.signal);
            return;
        }
        open = watchWindow(window);
        if (!open) return;
        Luwow::Signals::pushSignal(L);
        watched[window] = { lua_ref(L, -1), schemeOf(window) };
    });
    if (!open) luaL_error(L, "the window is closed");
    return 1;
}

LuauExport exports[] = {
    { "configure", configure },
    { "apply", apply },
    { "getColorScheme", getColorScheme },
    { "bindToColorSchemeChanged", bindToColorSchemeChanged },
    { nullptr, nullptr }
};

} // namespace

void schemesChanged() {
    if (watched.empty()) return;
    Luwow::Engine::StateLock lock(host);
    lua_State* L = host->getMainState();
    std::vector<std::pair<void*, ColorScheme>> changed;
    for (auto& [window, watching] : watched) {
        ColorScheme scheme = schemeOf(window);
        if (scheme == watching.scheme) continue;
        watching.scheme = scheme;
        changed.emplace_back(window, scheme);
    }
    for (const auto& [window, scheme] : changed) {
        auto found = watched.find(window);
        if (found == watched.end()) continue;
        lua_getref(L, found->second.signal);
        lua_pushstring(L, schemeName(scheme));
        Luwow::Signals::fireSignal(L, -2, 1);
        lua_pop(L, 1);
    }
}

void windowClosed(void* window) {
    auto found = watched.find(window);
    if (found == watched.end()) return;
    int signal = found->second.signal;
    watched.erase(found);
    Luwow::Engine::StateLock lock(host);
    lua_State* L = host->getMainState();
    lua_getref(L, signal);
    Luwow::Signals::disconnectAll(L, -1);
    lua_pop(L, 1);
    lua_unref(L, signal);
}

ILuauModule* Library::initialize(ILuauHost* luauHost) {
    host = luauHost;
    startPlatform();
    return new Library();
}

RunMode Library::getRunMode() const {
    return LUWOW_MODULE_RUN_MODE;
}

const char* Library::getModuleName() const {
    return "theme";
}

const char* Library::getModuleAlias() const {
    return "Noctua";
}

const LuauExport* Library::getExports() const {
    return exports;
}

} // namespace Noctua::Theme

LUWOW_REGISTER_MODULE(Noctua::Theme::Library)
