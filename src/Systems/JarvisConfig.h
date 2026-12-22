#pragma once

#include <string>

#include "Core/Singleton.h"

namespace Gazillion
{

class CommandLineArgs;

}  // namespace Gazillion

namespace Jarvis
{

class JarvisConfig : public Singleton<JarvisConfig>
{
    friend class Singleton<JarvisConfig>;

public:
    void UpdateFromCommandLine(const Gazillion::CommandLineArgs& commandLine);

    inline const char* GetGameVersion() const { return m_gameVersion.c_str(); }
    inline void SetGameVersion(const char* gameVersion) { m_gameVersion = gameVersion; }

    inline bool IsDevModeEnabled() const { return m_isDevModeEnabled; }
    inline void SetIsDevModeEnabled(bool enabled) { m_isDevModeEnabled = enabled; }

    inline bool IsPatchPakEnabled() const { return m_isPatchPakEnabled; }
    inline const char* GetPatchPakName() const { return m_patchPakName.c_str(); }

    inline bool ArePluginsEnabled() const { return m_arePluginsEnabled; }

private:
    JarvisConfig();

    std::string m_gameVersion;
    bool m_isDevModeEnabled;
    bool m_isPatchPakEnabled;
    std::string m_patchPakName;
    bool m_arePluginsEnabled;
};

}  // namespace Jarvis
