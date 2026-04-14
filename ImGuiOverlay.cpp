#include "ImGuiOverlay.h"
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

// imgui_impl_win32.h intentionally comments out the WndProc prototype.
// Forward-declare the handler so this TU can call it.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return 0; // message handled by ImGui
    if (msg == WM_DESTROY) PostQuitMessage(0);
    if (msg == WM_SIZE) {
        // Let default proc handle sizing; we avoid recreating RT here (keeps example simple).
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

bool CreateOverlayWindow(HWND& outHwnd, IDXGISwapChain*& outSwap, ID3D11Device*& outDev, ID3D11DeviceContext*& outCtx, ID3D11RenderTargetView*& outRtv) {
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0, 0, GetModuleHandle(0), 0, 0, 0, 0, L"BSOverlayClass", 0 };
    RegisterClassExW(&wc);
    outHwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        L"BSOverlayClass", L"Blood Strike Overlay", WS_POPUP,
        0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
        nullptr, nullptr, wc.hInstance, nullptr);
    if (!outHwnd) return false;

    // Color key transparent (we will clear to black so those pixels are transparent)
    SetLayeredWindowAttributes(outHwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(outHwnd, &margins);
    ShowWindow(outHwnd, SW_SHOW);
    UpdateWindow(outHwnd);

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.Width = GetSystemMetrics(SM_CXSCREEN);
    sd.BufferDesc.Height = GetSystemMetrics(SM_CYSCREEN);
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = outHwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &sd, &outSwap, &outDev, nullptr, &outCtx);
    if (FAILED(hr)) return false;
    ID3D11Texture2D* back = nullptr;
    outSwap->GetBuffer(0, IID_PPV_ARGS(&back));
    if (back) {
        outDev->CreateRenderTargetView(back, nullptr, &outRtv);
        back->Release();
    }
    return true;
}

bool Overlay::Initialize(HWND hwnd, IDXGISwapChain* swap, ID3D11Device* dev, ID3D11DeviceContext* ctx, ID3D11RenderTargetView* rtv) {
    m_hwnd = hwnd;
    m_device = dev;
    m_context = ctx;
    m_swapchain = swap;
    m_rtv = rtv;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(m_hwnd);
    ImGui_ImplDX11_Init(m_device, m_context);

    // Ensure the overlay starts in click-through mode if menu hidden
    UpdateClickThrough();

    return true;
}

void Overlay::UpdateClickThrough() {
    if (!m_hwnd) return;
    LONG_PTR style = GetWindowLongPtr(m_hwnd, GWL_EXSTYLE);
    if (m_menuVisible) {
        // Remove WS_EX_TRANSPARENT so window receives mouse input
        style &= ~WS_EX_TRANSPARENT;
    } else {
        // Add WS_EX_TRANSPARENT so clicks pass through
        style |= WS_EX_TRANSPARENT;
    }
    SetWindowLongPtr(m_hwnd, GWL_EXSTYLE, style);
    // Force update
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

void Overlay::SetMenuVisible(bool visible) {
    m_menuVisible = visible;
    UpdateClickThrough();
}

void Overlay::NewFrame() {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void Overlay::Render() {
    ImGui::Render();
    if (m_context && m_rtv) {
        // Clear to black (which we treated as color-key transparent) before rendering.
        const float clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        m_context->OMSetRenderTargets(1, &m_rtv, NULL);
        m_context->ClearRenderTargetView(m_rtv, clear_color);

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        // Present is done by main using swap->Present
    }
}

void Overlay::Cleanup() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (m_rtv) { m_rtv->Release(); m_rtv = nullptr; }
    if (m_swapchain) { m_swapchain->Release(); m_swapchain = nullptr; }
    if (m_context) { m_context->Release(); m_context = nullptr; }
    if (m_device) { m_device->Release(); m_device = nullptr; }
}