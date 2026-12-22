#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "JarvisPlugin.h"

#include "Core/Singleton.h"

namespace Jarvis
{

struct Plugin
{
    std::string fileName;
    std::string name;
    std::string version;
    std::string author;
    std::string description;

    // Why the plugin is not running, or "Loaded". Written once while loading.
    std::string status;

    // Cleared when the plugin failed to load, or crashed in a callback later on.
    std::atomic<bool> isActive = false;

    // The callback the plugin crashed in, if it did. Can be set from any thread.
    std::atomic<const char*> crashedIn = nullptr;

    void* module = nullptr;

    JarvisPluginOnGameInitializedFn onGameInitialized = nullptr;
    JarvisPluginOnTickFn onTick = nullptr;
    JarvisPluginOnWindowMessageFn onWindowMessage = nullptr;
    JarvisPluginOnDrawGuiFn onDrawGui = nullptr;
    JarvisPluginOnShutdownFn onShutdown = nullptr;
};

// Loads plugin DLLs from the JarvisPlugins folder next to dinput8.dll and forwards game events to them.
// See include/JarvisPlugin.h for the interface plugins are written against.
class PluginManager : public Singleton<PluginManager>
{
    friend class Singleton<PluginManager>;

public:
    // Loads every plugin once. Called on the game thread before the game client initializes.
    void LoadPlugins();

    // Game thread.
    void OnGameInitialized();
    void OnTick(float delta);
    void OnShutdown();

    // Window thread. Returns true when a plugin consumed the message, with the value to return in result.
    bool OnWindowMessage(void* hwnd, uint32_t message, uint64_t wParam, int64_t lParam, int64_t& result);

    // Render thread, between ImGui::NewFrame() and ImGui::Render().
    void DrawPluginGui(Plugin& plugin);

    // Stable once IsReady() returns true: plugins are never added or removed afterwards.
    inline bool IsReady() const { return m_isReady; }
    inline bool IsEnabled() const { return m_isEnabled; }
    inline const std::wstring& GetPluginDirectory() const { return m_pluginDirectory; }
    inline const std::vector<std::unique_ptr<Plugin>>& GetPlugins() const { return m_plugins; }

private:
    PluginManager();

    void LoadPlugin(const std::wstring& fileName);
    void Deactivate(Plugin& plugin, const char* callbackName);

    JarvisApi m_api;
    std::wstring m_pluginDirectory;
    std::vector<std::unique_ptr<Plugin>> m_plugins;

    bool m_hasLoaded;
    bool m_isEnabled;
    std::atomic<bool> m_isReady;
};

}  // namespace Jarvis
