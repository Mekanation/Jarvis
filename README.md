# Jarvis

Jarvis is a code extension mod for the Marvel Heroes game client. It focuses on extending the game's modding capabilities, improving compatibility with modern hardware, and fixing various bugs.

Supported client builds:

- 1.48.0.1712

- 1.52.0.1700

- 1.53.0.203

## Setup

1. Find your game client installation directory. If you are running the game through Steam, you can do this by right clicking the game in your Steam library and selecting `Manage` -> `Browse local files`.

2. Find the game client's main executable located under `UnrealEngine3/Binaries/Win64` in the client's installation directory. The executable should be named `MarvelHeroesOmega.exe` for later versions of the game, and `MarvelHeroes2016.exe` for pre-BUE versions.

3. Download the [latest release](https://github.com/Crypto137/Jarvis/releases) of Jarvis and extract it.

4. In the release you extracted you should have three folders named `v48`, `v52`, and `v53`. Copy the `dinput8.dll` file from the one that matches your client version to the client's main executable folder. If you are not sure which one to pick, use `v52`.

5. Run the game. If Jarvis is installed and running, you should see its version in the bottom left corner of the login screen.

If you running the game on Linux using Proton, you also need to do the following:

1. Right click the game in your Steam library and select `Properties...`.

2. Add `WINEDLLOVERRIDES="dinput8=n,b" %command%` before your `-siteconfigurl` line.

## Building

This project is developed with building on Windows using Visual Studio in mind, other build environments are currently not supported out of the box.

1. Install Visual Studio 2026 with "Desktop development with C++" enabled.

2. Clone this repository. Make sure to do a recursive clone so that all submodules are included.

3. Open the repository folder in Visual Studio and enable CMake integration if prompted.

4. Wait for CMake to finish configuring.

5. Select `dinput8.dll` as the build target.

6. Select the build configuration that matches your client version.

7. Run the build via `Build` -> `Build input8.dll` or by pressing `Ctrl+B`.

## Features

- Implemented patch pak (`.sip`) archives, which can be used to override data in the game's default paks (`mu_cdata.sip` and `Calligraphy.sip`).
  
  - When the game requests a file, if it is present in the patch pak, it will be loaded from it.
  
  - This feature can be enabled using the new `-patchpak` launch argument.
  
  - By default the patch pak file name is `patch.sip`. This can be customized by including a different name in the argument (e.g. `-patchpak=customname.sip`). This can be used to install multiple game data patches for the different servers you are playing on.

- Implemented validation to make sure the client's game data mods match the server it is connecting to. This validation can be toggled server-side.

- Scaleform GFx (`.gfx`) files can now be placed in the `Marvel Heroes/Data/GFx` folder to be loaded instead of the ones stored in `.upk` archives. This can be used to create UI mods.

- Restored `-authserver`, `-authserverport`, and `-authurl` launch arguments, which can be used to directly connect to a game server without a reverse proxy.

- Disabled SHA hash verification for protected `.upk` archives. This enables modification of the following archives:
  
  - `Core.upk`, `Engine.upk`, `GFxUI.upk`, `IpDrv.upk`, `WinDrv.upk`, `GameFramework.upk`, `AkAudio.upk`, `Awesomium.upk`, `OnlineSubsystemSteamworks.upk`, `MarvelGame.upk`, `MarvelEntry.upk`, `Startup.upk`.

- Enabled resolution selection up to 8K via the in-game options menu.

- Implemented UI scaling when rendering in resolutions above 1080p.

- Added a Dear ImGui based configuration menu, toggleable via the `F8` key.

- Added a plugin loader. Plugins are `.dll` files that extend the game through Jarvis without replacing it.
  
  - To install a plugin, put its `.dll` file in a folder named `JarvisPlugins` next to `dinput8.dll`. Create the folder if it does not exist.
  
  - The `Plugins` tab of the `F8` menu lists every plugin that was found, and why a plugin was not loaded if it was not.
  
  - Plugins are code that runs inside the game. Only install plugins from sources you trust.
  
  - Plugins can be switched off with the new `-noplugins` launch argument.
  
  - To write a plugin, see `include/JarvisPlugin.h` for the interface and `examples/ExamplePlugin` for a minimal example. The interface is plain C, so plugins do not have to be built with the same compiler as Jarvis.

## Bug Fixes

- Fixed the crash on exit issue affecting pre-BUE versions of the game.

- Fixed an issue preventing login token encryption when running the game under legacy versions of Wine.
