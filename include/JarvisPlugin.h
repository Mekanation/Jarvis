/*
 * Jarvis plugin interface.
 *
 * A plugin is a 64-bit DLL placed in the "JarvisPlugins" folder next to dinput8.dll. Jarvis loads every DLL in
 * that folder once, in file name order, right before the game client initializes. Plugins are not loaded when
 * the game is started with the -noplugins launch argument.
 *
 * The interface is plain C so that plugins can be built with any compiler and any C runtime. Nothing that is
 * allocated on one side is freed on the other, and no C++ objects cross the boundary.
 *
 * A plugin exports the functions below by name. JarvisPlugin_GetInfo and JarvisPlugin_Load are required,
 * everything else is optional. Declare them with JARVIS_PLUGIN_EXPORT.
 *
 *   const JarvisPluginInfo* JarvisPlugin_GetInfo(void);
 *       Called first. Returns a description of the plugin that stays valid for as long as the DLL is loaded.
 *       Nothing else is called if the plugin was built for an incompatible interface or another game version.
 *
 *   int JarvisPlugin_Load(const JarvisApi* api);
 *       Called on the game thread before the game client initializes. This is the place to install hooks.
 *       The api pointer stays valid until the process exits. Return nonzero on success. A plugin that returns
 *       zero is unloaded and has to leave no hooks behind.
 *
 *   void JarvisPlugin_OnGameInitialized(void);
 *       Called on the game thread after the game client has finished initializing.
 *
 *   void JarvisPlugin_OnTick(float delta);
 *       Called on the game thread once per client tick, after the game's own tick.
 *
 *   int JarvisPlugin_OnWindowMessage(void* hwnd, uint32_t message, uint64_t wParam, int64_t lParam, int64_t* result);
 *       Called on the window thread for messages the Jarvis menu did not consume. Return nonzero to consume
 *       the message; *result is then returned to Windows. Only called once the game window exists.
 *
 *   void JarvisPlugin_OnDrawGui(void* imguiContext);
 *       Called on the render thread while the plugin's section of the Jarvis menu (F8) is open. To draw, the
 *       plugin has to be built against the same Dear ImGui version as Jarvis (JarvisApi::imguiVersion) and
 *       call ImGui::SetCurrentContext(imguiContext) and ImGui::SetAllocatorFunctions() with the functions
 *       from JarvisApi::GetImGuiAllocators first.
 *
 *   void JarvisPlugin_OnShutdown(void);
 *       Called on the game thread when the game client shuts down.
 *
 * Callbacks arrive on different threads, as noted above. A plugin that crashes inside a callback is switched
 * off for the rest of the session.
 */

#ifndef JARVIS_PLUGIN_H
#define JARVIS_PLUGIN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A plugin is accepted when its major version equals the host's and its minor version is not newer. */
#define JARVIS_PLUGIN_API_MAJOR 1
#define JARVIS_PLUGIN_API_MINOR 0

#define JARVIS_CALL __cdecl
#define JARVIS_PLUGIN_EXPORT __declspec(dllexport)

/* Same values as the game's trace levels. */
typedef enum JarvisLogLevel
{
    JARVIS_LOG_ERROR = 3,
    JARVIS_LOG_WARNING = 4,
    JARVIS_LOG_INFO = 5,
    JARVIS_LOG_VERBOSE = 6
} JarvisLogLevel;

typedef struct JarvisPluginInfo
{
    uint32_t structSize;        /* sizeof(JarvisPluginInfo) */
    uint16_t apiMajor;          /* JARVIS_PLUGIN_API_MAJOR the plugin was built with */
    uint16_t apiMinor;          /* JARVIS_PLUGIN_API_MINOR the plugin was built with */
    const char* name;
    const char* version;
    const char* author;         /* may be NULL */
    const char* description;    /* may be NULL */
    const char* gameVersion;    /* the one game build this plugin works with, e.g. "1.52.0.1700"; NULL for any build */
} JarvisPluginInfo;

typedef struct JarvisApi
{
    uint32_t structSize;        /* sizeof(JarvisApi) in this build of Jarvis; later minor versions only add to the end */
    uint16_t apiMajor;
    uint16_t apiMinor;

    const char* jarvisVersion;
    const char* gameVersion;            /* e.g. "1.52.0.1700" */
    void* gameModule;                   /* where the game executable is loaded */
    const wchar_t* pluginDirectory;     /* the JarvisPlugins folder, without a trailing separator */

    /* Writes a line to the game's log. tag may be NULL. */
    void (JARVIS_CALL* Log)(int level, const char* tag, const char* message);

    /* Turns an offset from the start of the game executable into an address. */
    void* (JARVIS_CALL* GetPointer)(uint64_t offset);

    /* Detours a function and switches the detour on. *original receives the function to call instead of target.
       Jarvis and all plugins share one hooking engine, so one function can only be detoured once.
       Returns nonzero on success. */
    int (JARVIS_CALL* CreateDetour)(void* target, void* detour, void** original);

    /* Removes a detour made with CreateDetour. Returns nonzero on success. */
    int (JARVIS_CALL* RemoveDetour)(void* target);

    /* Replaces one pointer (a vtable slot, an import table entry) and stores the previous value in *original.
       Returns nonzero on success. */
    int (JARVIS_CALL* PatchPointer)(void** slot, void* hook, void** original);

    /* For JarvisPlugin_OnDrawGui: the version string of the Dear ImGui that Jarvis was built with, and the
       allocator functions its context uses (ImGuiMemAllocFunc, ImGuiMemFreeFunc and their user data). */
    const char* imguiVersion;
    void (JARVIS_CALL* GetImGuiAllocators)(void** allocFunc, void** freeFunc, void** userData);
} JarvisApi;

typedef const JarvisPluginInfo* (JARVIS_CALL* JarvisPluginGetInfoFn)(void);
typedef int (JARVIS_CALL* JarvisPluginLoadFn)(const JarvisApi* api);
typedef void (JARVIS_CALL* JarvisPluginOnGameInitializedFn)(void);
typedef void (JARVIS_CALL* JarvisPluginOnTickFn)(float delta);
typedef int (JARVIS_CALL* JarvisPluginOnWindowMessageFn)(void* hwnd, uint32_t message, uint64_t wParam, int64_t lParam, int64_t* result);
typedef void (JARVIS_CALL* JarvisPluginOnDrawGuiFn)(void* imguiContext);
typedef void (JARVIS_CALL* JarvisPluginOnShutdownFn)(void);

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif  /* JARVIS_PLUGIN_H */
