#include "Hooks/Implementations/ClientAppWrapper.h"

#include <cstdio>
#include <string>

#include "version.h"
#include "Gazillion/ClientGame/System/ClientAppSettingsPostCoreInit.h"
#include "Gazillion/Core/String/String.h"
#include "Gazillion/Core/Tracing/Tracing.h"
#include "Systems/DataValidation.h"
#include "Systems/GFxOverrideManager.h"
#include "Systems/JarvisConfig.h"
#include "Systems/PluginManager.h"

namespace Jarvis::ClientAppWrapper
{

namespace
{

void UpdateDataValidationString(Gazillion::ClientAppSettingsPostCoreInit* clientConfig)
{
    if (!clientConfig)
        return;

    DataValidation::RefreshPakHashes();
    std::vector<uint32_t> pakHashes = DataValidation::GetPakHashes();

    std::string dataValidationString;
    char buffer[128];
    size_t count;
    
    count = snprintf(buffer, sizeof(buffer), "%s-%s", PROJECT_VERSION, PROJECT_GIT_COMMIT);
    dataValidationString.append(buffer, count);

    for (uint32_t crc : pakHashes)
    {
        count = snprintf(buffer, sizeof(buffer), "|%08x", crc);
        dataValidationString.append(buffer, count);
    }

    // We use TwoFactorAuthName because it's an unused string field
    // that's included in LoginDataPB and doesn't get reset after login.
    clientConfig->TwoFactorAuthName = dataValidationString.c_str();
}

}  // namespace

bool __fastcall Initialize(Gazillion::ClientApp* clientApp, const Gazillion::ClientAppInitSettings* settings)
{
    JarvisConfig::Instance().UpdateFromCommandLine(settings->args);

    // Plugins are loaded before the client initializes, so that they can hook the initialization itself.
    PluginManager::Instance().LoadPlugins();

    bool result = g_InitializeOriginal(clientApp, settings);

    UpdateDataValidationString(clientApp->m_clientAppSettingsPostCoreInit);
    GFxOverrideManager::Instance().Initialize();

    Gazillion::Tracing::OutputToLog(TRACE_LEVEL_INFORMATION, "[Jarvis]", TRACE_FLAG_CORE, "ClientAppWrapper initialized");

    PluginManager::Instance().OnGameInitialized();

    return result;
}

void __fastcall Shutdown(Gazillion::ClientApp* clientApp)
{
    PluginManager::Instance().OnShutdown();

    g_ShutdownOriginal(clientApp);
}

void __fastcall Tick(Gazillion::ClientApp* clientApp, float delta)
{
    g_TickOriginal(clientApp, delta);

    PluginManager::Instance().OnTick(delta);
}

Gazillion::SiteConfig::SiteConfigErrorCode __fastcall GetSiteConfigFromWeb(Gazillion::SiteConfig* siteConfig)
{
    // Skip the http request and use the built-in SiteConfig data if we have an auth server override passed as a launch argument.
    const Gazillion::CommandLineArgs& args = siteConfig->m_args;
    if (args.ContainsOption("authserver="))
    {
        siteConfig->AuthServerAddress = args.GetOption("authserver=", siteConfig->AuthServerAddress.ToAnsi());
        siteConfig->AuthServerPort = args.GetOption("authserverport=", siteConfig->AuthServerPort.ToAnsi());
        siteConfig->AuthServerUrl = args.GetOption("authurl=", siteConfig->AuthServerUrl.ToAnsi());

        Gazillion::Tracing::OutputToLog(TRACE_LEVEL_INFORMATION, "[Jarvis]", TRACE_FLAG_CORE, "Applied auth server override: %s:%s%s",
            siteConfig->AuthServerAddress.ToAnsi(),
            siteConfig->AuthServerPort.ToAnsi(),
            siteConfig->AuthServerUrl.ToAnsi());

        siteConfig->m_error.errorCode = Gazillion::SiteConfig::SCEC_Ok;
        siteConfig->m_error.httpError = 0;
        siteConfig->m_error.httpStatus = 200;

        return siteConfig->m_error.errorCode;
    }

    return g_GetSiteConfigFromWebOriginal(siteConfig);
}

Gazillion::String* __fastcall GetVersionString(Gazillion::ClientApp* clientApp, Gazillion::String* result)
{
    g_GetVersionStringOriginal(clientApp, result);

    // The version label on the login screen wraps when exceeds roughly 48-52 characters
    // (the font is not monospace), so we include just the most important stuff.
    // The full version string is printed via ImGui if needed.
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "%s J: %s-%s", result->ToAnsi(), PROJECT_VERSION, PROJECT_GIT_COMMIT);

    *result = buffer;
    return result;
}

}  // namespace Jarvis::ClientAppWrapper
