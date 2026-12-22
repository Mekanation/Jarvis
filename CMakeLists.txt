cmake_minimum_required(VERSION 3.20)
project(jarvis VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # static CRT: no runtime DLLs next to the game

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/imgui" CACHE PATH "Dear ImGui checkout")
set(MINHOOK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/minhook" CACHE PATH "MinHook checkout")

set(GAME_VERSION "0" CACHE STRING "Target game version")
option(JARVIS_BUILD_EXAMPLES "Build the example plugin" OFF)

# Version header generation on build
add_custom_target(update_version
  COMMAND ${CMAKE_COMMAND}
          -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
          -DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}
          -DPROJECT_VERSION=${PROJECT_VERSION}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/update_version.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
  COMMENT "Generating version header"
  VERBATIM
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
    @ONLY
)

# Source code
add_subdirectory("${MINHOOK_DIR}")

add_library(jarvis SHARED
  src/dllmain.cpp
  src/Core/Utils/Hashing.cpp
  src/Gazillion/Core/CommandLineArgs.cpp
  src/GUI/GuiImpl.cpp
  src/GUI/GuiTabs.cpp
  src/GUI/Tabs/About.cpp
  src/GUI/Tabs/Core.cpp
  src/GUI/Tabs/Dashboard.cpp
  src/GUI/Tabs/Game.cpp
  src/GUI/Tabs/GameDatabase.cpp
  src/GUI/Tabs/Logging.cpp
  src/GUI/Tabs/Plugins.cpp
  src/GUI/Tabs/XmlConfig.cpp
  src/Hooks/Hooks.cpp
  src/Hooks/HookUtils.cpp
  src/Hooks/VersionInfo.cpp
  src/Hooks/Implementations/BugFixes.cpp
  src/Hooks/Implementations/ClientAppWrapper.cpp
  src/Hooks/Implementations/ImGuiBridge.cpp
  src/Hooks/Implementations/PakFileSystemWrapper.cpp
  src/Hooks/Implementations/UIScaling.cpp
  src/Hooks/Implementations/UnrealExtensions.cpp
  src/Hooks/Implementations/WinApiWrapper.cpp
  src/Systems/DataValidation.cpp
  src/Systems/GFxOverrideManager.cpp
  src/Systems/JarvisConfig.cpp
  src/Systems/PluginManager.cpp
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
  ${IMGUI_DIR}/backends/imgui_impl_dx9.cpp
)

# The game imports DirectInput8Create from dinput8.dll, so this DLL is named dinput8.dll.
set_target_properties(jarvis PROPERTIES OUTPUT_NAME dinput8 PREFIX "")

add_dependencies(jarvis update_version)

target_include_directories(jarvis PRIVATE
  include
  src
  ${CMAKE_BINARY_DIR}/generated
  ${IMGUI_DIR}
  ${IMGUI_DIR}/backends
  ${MINHOOK_DIR}/include
)

target_compile_definitions(jarvis PRIVATE
  UNICODE
  _UNICODE
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  GAME_VERSION=${GAME_VERSION}
)

target_link_libraries(jarvis PRIVATE
  d3d9
  dwmapi
  user32
  gdi32
  minhook
)

# Example plugin: a DLL that goes into the JarvisPlugins folder next to dinput8.dll.
if(JARVIS_BUILD_EXAMPLES)
  add_library(example_plugin SHARED
    examples/ExamplePlugin/ExamplePlugin.cpp
  )

  set_target_properties(example_plugin PROPERTIES OUTPUT_NAME ExamplePlugin PREFIX "")

  target_include_directories(example_plugin PRIVATE
    include
  )
endif()
