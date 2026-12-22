#include "GUI/GuiTabs.h"

#include "GUI/GuiImpl.h"

#define GUI_TAB_DECLARE(tabName) namespace tabName { void Draw(); }
#define GUI_TAB_REGISTER(tabName) gui.RegisterTab({ #tabName, &tabName::Draw, false });
#define GUI_TAB_REGISTER_DEV(tabName) gui.RegisterTab({ #tabName, &tabName::Draw, true });

namespace Jarvis::GuiTabs
{

GUI_TAB_DECLARE(About)
GUI_TAB_DECLARE(Core)
GUI_TAB_DECLARE(Dashboard)
GUI_TAB_DECLARE(Game)
GUI_TAB_DECLARE(GameDatabase)
GUI_TAB_DECLARE(Logging)
GUI_TAB_DECLARE(Plugins)
GUI_TAB_DECLARE(XmlConfig)

void Initialize()
{
    GuiImpl& gui = GuiImpl::Instance();
    gui.ClearTabs();

    GUI_TAB_REGISTER(Dashboard)
    GUI_TAB_REGISTER(Plugins)
    GUI_TAB_REGISTER_DEV(Logging)
    GUI_TAB_REGISTER_DEV(XmlConfig)
    GUI_TAB_REGISTER_DEV(Core)
    GUI_TAB_REGISTER_DEV(GameDatabase)
    GUI_TAB_REGISTER_DEV(Game)
    GUI_TAB_REGISTER(About)
}

}  // namespace Jarvis::GuiTabs
