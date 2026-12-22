// A minimal Jarvis plugin. It needs nothing but include/JarvisPlugin.h.
// Build it with -DJARVIS_BUILD_EXAMPLES=ON and copy ExamplePlugin.dll to the JarvisPlugins folder next to dinput8.dll.
// It should then show up as "Loaded" in the Plugins tab of the Jarvis menu (F8) and write a few lines to the game's log.

#include <stdio.h>

#include "JarvisPlugin.h"

namespace
{

const JarvisApi* s_api = nullptr;
unsigned int s_tickCount = 0;

const JarvisPluginInfo s_info =
{
    sizeof(JarvisPluginInfo),
    JARVIS_PLUGIN_API_MAJOR,
    JARVIS_PLUGIN_API_MINOR,
    "Example Plugin",
    "1.0.0",
    "Jarvis contributors",
    "Does nothing useful: it logs when the game starts and counts client ticks.",
    nullptr,    // works with every game version Jarvis supports
};

void Log(const char* message)
{
    s_api->Log(JARVIS_LOG_INFO, "Example", message);
}

}  // namespace

extern "C"
{

JARVIS_PLUGIN_EXPORT const JarvisPluginInfo* JARVIS_CALL JarvisPlugin_GetInfo(void)
{
    return &s_info;
}

JARVIS_PLUGIN_EXPORT int JARVIS_CALL JarvisPlugin_Load(const JarvisApi* api)
{
    s_api = api;

    char buffer[256];
    snprintf(buffer, sizeof(buffer), "Loaded into game version %s by Jarvis %s (game executable at %p)",
        api->gameVersion, api->jarvisVersion, api->gameModule);
    Log(buffer);

    // This is where a real plugin installs its hooks, for example:
    //
    //   void* target = api->GetPointer(0x123456);
    //   api->CreateDetour(target, &MyDetour, reinterpret_cast<void**>(&g_original));
    //
    // Return 0 to tell Jarvis that the plugin cannot run here. It is then unloaded.
    return 1;
}

JARVIS_PLUGIN_EXPORT void JARVIS_CALL JarvisPlugin_OnGameInitialized(void)
{
    Log("The game client has finished initializing");
}

JARVIS_PLUGIN_EXPORT void JARVIS_CALL JarvisPlugin_OnTick(float delta)
{
    (void)delta;

    // Once, and then about every ten thousand ticks, so the log does not fill up.
    if (s_tickCount++ % 10000 != 0)
        return;

    char buffer[64];
    snprintf(buffer, sizeof(buffer), "Client ticks so far: %u", s_tickCount);
    Log(buffer);
}

JARVIS_PLUGIN_EXPORT void JARVIS_CALL JarvisPlugin_OnShutdown(void)
{
    Log("The game client is shutting down");
}

}  // extern "C"
