#include "Hooks/Implementations/ImGuiBridge.h"

#include <mutex>

#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"

#include "Systems/PluginManager.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace Jarvis::ImGuiBridge
{

namespace
{

// ImGui is not thread-safe, and the window thread and the render thread are different.
// Recursive, because ImGui's Win32 handler calls SetCapture/ReleaseCapture, which send
// WM_CAPTURECHANGED straight back into WndProc on the same thread while the lock is held.
std::recursive_mutex s_imGuiMutex;

// The device ImGui is initialised for.
IDirect3DDevice9* s_currentDevice = nullptr;

HWND s_hwnd = nullptr;
WNDPROC s_originalProc = nullptr;

// ---- Input -------------------------------------------------------------------------------

bool IsButtonUp(UINT msg)
{
    return msg == WM_LBUTTONUP || msg == WM_RBUTTONUP || msg == WM_MBUTTONUP || msg == WM_XBUTTONUP;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (!g_Gui)
        return CallWindowProcW(s_originalProc, hwnd, msg, wParam, lParam);

    if (wParam == kToggleKey && (msg == WM_KEYDOWN || msg == WM_KEYUP))
    {
        // Ignore auto-repeat.
        if (msg == WM_KEYDOWN && !(lParam & (1 << 30)))
            g_Gui->Toggle();

        return 0;
    }

    if (g_Gui->IsToggled())
    {
        bool consume = false;

        {
            std::lock_guard<std::recursive_mutex> lock(s_imGuiMutex);

            if (s_currentDevice)
            {
                ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);

                const ImGuiIO& io = ImGui::GetIO();

                // Button "up" always reaches the game, so it can never be left with a stuck button.
                const bool mouse = msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST && !IsButtonUp(msg);
                const bool key = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_CHAR || msg == WM_SYSCHAR;
                const bool cursor = msg == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT;

                consume = ((mouse || cursor) && io.WantCaptureMouse) || (key && io.WantCaptureKeyboard);
            }
        }

        // Never hold the lock while calling into the game.
        if (consume)
            return msg == WM_SETCURSOR ? TRUE : 0;
    }

    // Plugins see whatever the menu did not consume.
    int64_t pluginResult = 0;
    if (PluginManager::Instance().OnWindowMessage(hwnd, msg, wParam, lParam, pluginResult))
        return static_cast<LRESULT>(pluginResult);

    return CallWindowProcW(s_originalProc, hwnd, msg, wParam, lParam);
}

// ---- Rendering ---------------------------------------------------------------------------

HWND DeviceWindow(IDirect3DDevice9* device)
{
    HWND hwnd = nullptr;
    IDirect3DSwapChain9* swapChain = nullptr;

    if (SUCCEEDED(device->GetSwapChain(0, &swapChain)) && swapChain)
    {
        D3DPRESENT_PARAMETERS params{};

        if (SUCCEEDED(swapChain->GetPresentParameters(&params)))
            hwnd = params.hDeviceWindow;

        swapChain->Release();
    }

    return hwnd;
}

bool Attach(IDirect3DDevice9* device)
{
    HWND hwnd = DeviceWindow(device);

    if (!hwnd)
        return false;

    if (s_currentDevice)
    {
        // The device was recreated.
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
    }
    else
    {
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui::StyleColorsDark();
    }

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX9_Init(device);

    if (hwnd != s_hwnd)
    {
        // Subclass the game window.
        // Unlike SetWindowSubclass, this works from another thread.
        s_hwnd = hwnd;
        s_originalProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(hwnd, GWLP_WNDPROC));
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WndProc));
    }

    s_currentDevice = device;
    return true;
}

void Draw(IDirect3DDevice9* device)
{
    std::lock_guard<std::recursive_mutex> lock(s_imGuiMutex);

    if (device != s_currentDevice && !Attach(device))
        return;

    if (!g_Gui || !g_Gui->IsToggled())
        return;

    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    g_Gui->Draw();

    // Draw our own cursor only over our own windows.
    ImGuiIO& io = ImGui::GetIO();
    io.MouseDrawCursor = io.WantCaptureMouse;

    ImGui::Render();

    // At Present time the bound render target isn't guaranteed to be the back buffer.
    IDirect3DSurface9* oldTarget = nullptr;
    IDirect3DSurface9* backBuffer = nullptr;

    device->GetRenderTarget(0, &oldTarget);
    device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);

    if (backBuffer)
        device->SetRenderTarget(0, backBuffer);

    // Present comes after the game's EndScene.
    if (SUCCEEDED(device->BeginScene()))
    {
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
        device->EndScene();
    }

    if (oldTarget)
    {
        device->SetRenderTarget(0, oldTarget);
        oldTarget->Release();
    }

    if (backBuffer)
        backBuffer->Release();
}

} // namespace

HRESULT STDMETHODCALLTYPE Reset(
    IDirect3DDevice9* pDevice,
    D3DPRESENT_PARAMETERS* pPresentationParameters)
{
    {
        std::lock_guard<std::recursive_mutex> lock(s_imGuiMutex);

        if (pDevice == s_currentDevice)
            ImGui_ImplDX9_InvalidateDeviceObjects();
    }

    // The lock is not held here: Reset can send messages to the window thread.
    HRESULT hr = g_ResetOriginal(pDevice, pPresentationParameters);

    {
        std::lock_guard<std::recursive_mutex> lock(s_imGuiMutex);

        if (pDevice == s_currentDevice && SUCCEEDED(hr))
            ImGui_ImplDX9_CreateDeviceObjects();
    }

    return hr;
}

HRESULT STDMETHODCALLTYPE Present(
    IDirect3DDevice9* pDevice,
    const RECT* pSourceRect,
    const RECT* pDestRect,
    HWND hDestWindowOverride,
    const RGNDATA* pDirtyRegion)
{
    Draw(pDevice);

    return g_PresentOriginal(pDevice, pSourceRect, pDestRect, hDestWindowOverride, pDirtyRegion);
}

}  // namespace Jarvis::ImGuiBridge
