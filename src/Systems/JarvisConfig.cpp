#include "Systems/JarvisConfig.h"

#include "Gazillion/Core/CommandLineArgs.h"

namespace Jarvis
{

JarvisConfig::JarvisConfig() :
    m_gameVersion("unknown"),
    m_isPatchPakEnabled(false),
    m_patchPakName(""),
    m_arePluginsEnabled(true),
    m_isDevModeEnabled(false)
{
}

void JarvisConfig::UpdateFromCommandLine(const Gazillion::CommandLineArgs& commandLine)
{
    m_isPatchPakEnabled = commandLine.ContainsOption("patchpak");
    if (m_isPatchPakEnabled)
        m_patchPakName = commandLine.GetOption("patchpak=", "patch.sip");

    m_isDevModeEnabled = commandLine.ContainsOption("devmode");

    m_arePluginsEnabled = !commandLine.ContainsOption("noplugins");
}

}  // namespace Jarvis
