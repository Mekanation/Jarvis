#include <imgui.h>

#include "Systems/PluginManager.h"

namespace Jarvis::GuiTabs::Plugins
{

void Draw()
{
    PluginManager& pluginManager = PluginManager::Instance();

    if (!pluginManager.IsReady())
    {
        ImGui::TextUnformatted("Plugins have not been loaded yet.");
        return;
    }

    if (!pluginManager.IsEnabled())
    {
        ImGui::TextWrapped("Plugins are switched off by the -noplugins launch argument.");
        return;
    }

    const auto& plugins = pluginManager.GetPlugins();

    if (plugins.empty())
    {
        ImGui::TextWrapped("No plugins found. Plugins are .dll files placed in the JarvisPlugins folder next to dinput8.dll.");
        return;
    }

    for (const auto& plugin : plugins)
    {
        ImGui::PushID(plugin.get());

        if (ImGui::CollapsingHeader(plugin->name.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
        {
            const char* crashedIn = plugin->crashedIn;

            if (crashedIn)
                ImGui::TextWrapped("Status: crashed in %s and was switched off", crashedIn);
            else
                ImGui::TextWrapped("Status: %s", plugin->status.c_str());

            ImGui::Text("File: %s", plugin->fileName.c_str());

            if (!plugin->version.empty())
                ImGui::Text("Version: %s", plugin->version.c_str());

            if (!plugin->author.empty())
                ImGui::Text("Author: %s", plugin->author.c_str());

            if (!plugin->description.empty())
                ImGui::TextWrapped("%s", plugin->description.c_str());

            if (plugin->isActive && plugin->onDrawGui)
            {
                ImGui::Separator();
                pluginManager.DrawPluginGui(*plugin);
            }
        }

        ImGui::PopID();
    }
}

}  // namespace Jarvis::GuiTabs::Plugins
