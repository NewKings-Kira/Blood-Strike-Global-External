#pragma once
#include <windows.h>
#include <d3d11.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

class Overlay {
public:
    // Now accept swapchain and rtv so the overlay stores and uses them
    bool Initialize(HWND hwnd, IDXGISwapChain* swap, ID3D11Device* dev, ID3D11DeviceContext* ctx, ID3D11RenderTargetView* rtv);
    void NewFrame();
    void Render();
    void Cleanup();

    // Toggle menu visibility (affects click-through)
    void SetMenuVisible(bool visible);
    bool IsMenuVisible() const { return m_menuVisible; }

private:
    void UpdateClickThrough();

    bool m_menuVisible = true;
    HWND m_hwnd = nullptr;
    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    IDXGISwapChain* m_swapchain = nullptr;
    ID3D11RenderTargetView* m_rtv = nullptr;
};

bool CreateOverlayWindow(HWND& outHwnd, IDXGISwapChain*& outSwap, ID3D11Device*& outDev, ID3D11DeviceContext*& outCtx, ID3D11RenderTargetView*& outRtv);