#include "Systems/PluginManager.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include <windows.h>

#include <imgui.h>
#include <MinHook.h>

#include "version.h"

#include "Gazillion/Core/Tracing/Tracing.h"
#include "Hooks/HookUtils.h"
#include "Systems/JarvisConfig.h"

namespace Jarvis
{

namespace
{

constexpr const wchar_t* kPluginDirectoryName = L"JarvisPlugins";
constexpr const char* kLogCategory = "[Jarvis.PluginManager]";

void Log(int level, const char* format, ...)
{
    if (!Gazillion::Tracing::OutputToLog)
        return;

    char buffer[512];

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    Gazillion::Tracing::OutputToLog(level, kLogCategory, TRACE_FLAG_CORE, "%s", buffer);
}

std::string ToUtf8(const std::wstring& text)
{
    if (text.empty())
        return {};

    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0)
        return {};

    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

// ---- Services handed to plugins ---------------------------------------------------------

void JARVIS_CALL ApiLog(int level, const char* tag, const char* message)
{
    if (!Gazillion::Tracing::OutputToLog || !message)
        return;

    char category[96];
    snprintf(category, sizeof(category), "[Jarvis.Plugin.%s]", tag ? tag : "?");

    Gazillion::Tracing::OutputToLog(level, category, TRACE_FLAG_CORE, "%s", message);
}

void* JARVIS_CALL ApiGetPointer(uint64_t offset)
{
    return HookUtils::GetPointer(offset);
}

int JARVIS_CALL ApiCreateDetour(void* target, void* detour, void** original)
{
    if (!target || !detour || !original)
        return 0;

    if (MH_CreateHook(target, detour, original) != MH_OK)
        return 0;

    if (MH_EnableHook(target) != MH_OK)
    {
        MH_RemoveHook(target);
        return 0;
    }

    return 1;
}

int JARVIS_CALL ApiRemoveDetour(void* target)
{
    if (!target)
        return 0;

    MH_DisableHook(target);
    return MH_RemoveHook(target) == MH_OK;
}

int JARVIS_CALL ApiPatchPointer(void** slot, void* hook, void** original)
{
    if (!slot || !hook || !original)
        return 0;

    *original = nullptr;
    HookUtils::Patch(slot, hook, original);
    return *original != nullptr;
}

void JARVIS_CALL ApiGetImGuiAllocators(void** allocFunc, void** freeFunc, void** userData)
{
    ImGuiMemAllocFunc alloc = nullptr;
    ImGuiMemFreeFunc free = nullptr;
    void* data = nullptr;

    ImGui::GetAllocatorFunctions(&alloc, &free, &data);

    if (allocFunc)
        *allocFunc = reinterpret_cast<void*>(alloc);

    if (freeFunc)
        *freeFunc = reinterpret_cast<void*>(free);

    if (userData)
        *userData = data;
}

// ---- Guarded calls into plugins ---------------------------------------------------------

// A plugin that crashes inside one of its functions is switched off instead of taking the game down with it.
// These helpers hold no C++ objects, which is what allows the __try blocks. They return false on a crash.

bool GuardedGetInfo(JarvisPluginGetInfoFn func, const JarvisPluginInfo** info)
{
    __try
    {
        *info = func();
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool GuardedLoad(JarvisPluginLoadFn func, const JarvisApi* api, int* result)
{
    __try
    {
        *result = func(api);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool GuardedCall(void (JARVIS_CALL* func)(void))
{
    __try
    {
        func();
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool GuardedTick(JarvisPluginOnTickFn func, float delta)
{
    __try
    {
        func(delta);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool GuardedWindowMessage(JarvisPluginOnWindowMessageFn func, void* hwnd, uint32_t message, uint64_t wParam, int64_t lParam,
    int64_t* result, int* consumed)
{
    __try
    {
        *consumed = func(hwnd, message, wParam, lParam, result);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool GuardedDrawGui(JarvisPluginOnDrawGuiFn func, void* imguiContext)
{
    __try
    {
        func(imguiContext);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

const char* OrEmpty(const char* text)
{
    return text ? text : "";
}

}  // namespace

PluginManager::PluginManager() :
    m_api{},
    m_hasLoaded(false),
    m_isEnabled(true),
    m_isReady(false)
{
    m_api.structSize = sizeof(JarvisApi);
    m_api.apiMajor = JARVIS_PLUGIN_API_MAJOR;
    m_api.apiMinor = JARVIS_PLUGIN_API_MINOR;
    m_api.jarvisVersion = PROJECT_VERSION;
    m_api.Log = &ApiLog;
    m_api.GetPointer = &ApiGetPointer;
    m_api.CreateDetour = &ApiCreateDetour;
    m_api.RemoveDetour = &ApiRemoveDetour;
    m_api.PatchPointer = &ApiPatchPointer;
    m_api.imguiVersion = IMGUI_VERSION;
    m_api.GetImGuiAllocators = &ApiGetImGuiAllocators;
}

void PluginManager::LoadPlugins()
{
    if (m_hasLoaded)
        return;

    m_hasLoaded = true;

    m_isEnabled = JarvisConfig::Instance().ArePluginsEnabled();
    if (!m_isEnabled)
    {
        Log(TRACE_LEVEL_INFORMATION, "Plugins are switched off by the -noplugins launch argument");
        m_isReady = true;
        return;
    }

    // The plugin folder sits next to this DLL.
    HMODULE self = nullptr;
    wchar_t path[MAX_PATH];

    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ApiLog), &self))
    {
        m_isReady = true;
        return;
    }

    DWORD length = GetModuleFileNameW(self, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
    {
        m_isReady = true;
        return;
    }

    m_pluginDirectory.assign(path, length);
    size_t separator = m_pluginDirectory.find_last_of(L"\\/");
    m_pluginDirectory.resize(separator == std::wstring::npos ? 0 : separator + 1);
    m_pluginDirectory += kPluginDirectoryName;

    m_api.gameVersion = JarvisConfig::Instance().GetGameVersion();
    m_api.gameModule = GetModuleHandleW(nullptr);
    m_api.pluginDirectory = m_pluginDirectory.c_str();

    // Load in file name order, so that the order does not depend on the file system.
    std::vector<std::wstring> fileNames;

    WIN32_FIND_DATAW findData{};
    HANDLE find = FindFirstFileW((m_pluginDirectory + L"\\*.dll").c_str(), &findData);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                fileNames.emplace_back(findData.cFileName);
        }
        while (FindNextFileW(find, &findData));

        FindClose(find);
    }

    std::sort(fileNames.begin(), fileNames.end());

    for (const std::wstring& fileName : fileNames)
        LoadPlugin(fileName);

    Log(TRACE_LEVEL_INFORMATION, "%zu plugin file(s) found in %s", fileNames.size(), ToUtf8(m_pluginDirectory).c_str());

    m_isReady = true;
}

void PluginManager::LoadPlugin(const std::wstring& fileName)
{
    Plugin& plugin = *m_plugins.emplace_back(std::make_unique<Plugin>());
    plugin.fileName = ToUtf8(fileName);
    plugin.name = plugin.fileName;

    std::wstring path = m_pluginDirectory + L"\\" + fileName;

    // The altered search path lets a plugin keep its own dependencies next to it.
    HMODULE module = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module)
    {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "Could not be loaded (error %lu)", GetLastError());
        plugin.status = buffer;
        Log(TRACE_LEVEL_WARNING, "%s: %s", plugin.fileName.c_str(), plugin.status.c_str());
        return;
    }

    auto getInfo = reinterpret_cast<JarvisPluginGetInfoFn>(GetProcAddress(module, "JarvisPlugin_GetInfo"));
    auto load = reinterpret_cast<JarvisPluginLoadFn>(GetProcAddress(module, "JarvisPlugin_Load"));

    // Until JarvisPlugin_Load has been called the plugin cannot have hooked anything, so it is safe to unload.
    auto refuse = [&](const char* status)
    {
        plugin.status = status;
        FreeLibrary(module);
        Log(TRACE_LEVEL_WARNING, "%s: %s", plugin.fileName.c_str(), plugin.status.c_str());
    };

    if (!getInfo || !load)
        return refuse("Not a Jarvis plugin");

    const JarvisPluginInfo* info = nullptr;
    if (!GuardedGetInfo(getInfo, &info))
        return refuse("Crashed in JarvisPlugin_GetInfo");

    if (!info || info->structSize < sizeof(JarvisPluginInfo) || !info->name || !info->version)
        return refuse("Its description is incomplete");

    plugin.name = info->name;
    plugin.version = info->version;
    plugin.author = OrEmpty(info->author);
    plugin.description = OrEmpty(info->description);

    if (info->apiMajor != JARVIS_PLUGIN_API_MAJOR || info->apiMinor > JARVIS_PLUGIN_API_MINOR)
    {
        char buffer[128];
        snprintf(buffer, sizeof(buffer), "Built for plugin interface %u.%u, this Jarvis has %u.%u",
            info->apiMajor, info->apiMinor, JARVIS_PLUGIN_API_MAJOR, JARVIS_PLUGIN_API_MINOR);
        return refuse(buffer);
    }

    if (info->gameVersion && strcmp(info->gameVersion, m_api.gameVersion) != 0)
    {
        char buffer[128];
        snprintf(buffer, sizeof(buffer), "Made for game version %.32s, this is %.32s", info->gameVersion, m_api.gameVersion);
        return refuse(buffer);
    }

    plugin.module = module;
    plugin.onGameInitialized = reinterpret_cast<JarvisPluginOnGameInitializedFn>(GetProcAddress(module, "JarvisPlugin_OnGameInitialized"));
    plugin.onTick = reinterpret_cast<JarvisPluginOnTickFn>(GetProcAddress(module, "JarvisPlugin_OnTick"));
    plugin.onWindowMessage = reinterpret_cast<JarvisPluginOnWindowMessageFn>(GetProcAddress(module, "JarvisPlugin_OnWindowMessage"));
    plugin.onDrawGui = reinterpret_cast<JarvisPluginOnDrawGuiFn>(GetProcAddress(module, "JarvisPlugin_OnDrawGui"));
    plugin.onShutdown = reinterpret_cast<JarvisPluginOnShutdownFn>(GetProcAddress(module, "JarvisPlugin_OnShutdown"));

    int loaded = 0;
    if (!GuardedLoad(load, &m_api, &loaded))
    {
        // It may have installed hooks before it crashed, so the DLL has to stay in memory.
        plugin.status = "Crashed in JarvisPlugin_Load";
        Log(TRACE_LEVEL_ERROR, "%s: %s", plugin.name.c_str(), plugin.status.c_str());
        return;
    }

    if (!loaded)
    {
        plugin.module = nullptr;
        return refuse("Chose not to load");
    }

    plugin.status = "Loaded";
    plugin.isActive = true;

    Log(TRACE_LEVEL_INFORMATION, "Loaded %s %s (%s)", plugin.name.c_str(), plugin.version.c_str(), plugin.fileName.c_str());
}

void PluginManager::Deactivate(Plugin& plugin, const char* callbackName)
{
    bool wasActive = plugin.isActive.exchange(false);
    if (!wasActive)
        return;

    plugin.crashedIn = callbackName;
    Log(TRACE_LEVEL_ERROR, "%s crashed in %s and was switched off", plugin.name.c_str(), callbackName);
}

void PluginManager::OnGameInitialized()
{
    if (!m_isReady)
        return;

    for (const std::unique_ptr<Plugin>& plugin : m_plugins)
    {
        if (plugin->isActive && plugin->onGameInitialized && !GuardedCall(plugin->onGameInitialized))
            Deactivate(*plugin, "JarvisPlugin_OnGameInitialized");
    }
}

void PluginManager::OnTick(float delta)
{
    if (!m_isReady)
        return;

    for (const std::unique_ptr<Plugin>& plugin : m_plugins)
    {
        if (plugin->isActive && plugin->onTick && !GuardedTick(plugin->onTick, delta))
            Deactivate(*plugin, "JarvisPlugin_OnTick");
    }
}

void PluginManager::OnShutdown()
{
    if (!m_isReady)
        return;

    for (const std::unique_ptr<Plugin>& plugin : m_plugins)
    {
        if (plugin->isActive && plugin->onShutdown && !GuardedCall(plugin->onShutdown))
            Deactivate(*plugin, "JarvisPlugin_OnShutdown");
    }
}

bool PluginManager::OnWindowMessage(void* hwnd, uint32_t message, uint64_t wParam, int64_t lParam, int64_t& result)
{
    if (!m_isReady)
        return false;

    for (const std::unique_ptr<Plugin>& plugin : m_plugins)
    {
        if (!plugin->isActive || !plugin->onWindowMessage)
            continue;

        int consumed = 0;
        int64_t pluginResult = 0;

        if (!GuardedWindowMessage(plugin->onWindowMessage, hwnd, message, wParam, lParam, &pluginResult, &consumed))
        {
            Deactivate(*plugin, "JarvisPlugin_OnWindowMessage");
            continue;
        }

        if (consumed)
        {
            result = pluginResult;
            return true;
        }
    }

    return false;
}

void PluginManager::DrawPluginGui(Plugin& plugin)
{
    if (!plugin.isActive || !plugin.onDrawGui)
        return;

    if (!GuardedDrawGui(plugin.onDrawGui, ImGui::GetCurrentContext()))
        Deactivate(plugin, "JarvisPlugin_OnDrawGui");
}

}  // namespace Jarvis
