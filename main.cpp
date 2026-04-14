#include "mem.h"
#include "game.h"
#include "ImGuiOverlay.h"
#include <vector>
#include <algorithm>

Memory g_mem;
Game g_game;
Overlay g_overlay;
bool g_running = true;
bool g_menuVisible = true;

// ESP Settings
struct {
    bool enabled = true;
    bool box = true;
    bool health = true;
    bool name = true;
    bool distance = true;
    bool snaplines = false;
    // Use normalized float components to avoid implicit int->float conversions
    ImColor boxColor = ImColor(0.0f, 1.0f, 0.0f, 1.0f);
} esp;

// Aimbot Settings
struct {
    bool enabled = true;
    int bone = 6;          // head bone index
    float smooth = 5.0f;
    float fov = 90.0f;
    bool visibleOnly = false;
    bool triggerBot = false;
} aim;

// Helper: smooth angle interpolation (naive, but works)
void SmoothAim(Vec3& current, Vec3& target, float smoothness) {
    current.x += (target.x - current.x) / smoothness;
    current.y += (target.y - current.y) / smoothness;
}

void DoAimbot() {
    if (!aim.enabled) return;
    uintptr_t local = g_game.GetLocalPawn();
    if (!local) return;

    Vec3 cameraPos = g_game.cameraOrigin;
    float bestDist = aim.fov;
    Vec3 bestScreen;

    for (uintptr_t entity : g_game.GetEntityList()) {
        if (!g_game.IsValidTarget(entity)) continue;
        Vec3 bonePos = g_game.GetBoneWorldPos(entity, aim.bone);
        Vec3 screen = g_game.WorldToScreen(bonePos);
        if (screen.z <= 0.0f) continue; // behind camera

        float screenCenterX = g_game.screenW / 2.0f;
        float screenCenterY = g_game.screenH / 2.0f;
        float deltaX = screen.x - screenCenterX;
        float deltaY = screen.y - screenCenterY;
        float fovDist = sqrtf(deltaX * deltaX + deltaY * deltaY);
        if (fovDist < bestDist) {
            bestDist = fovDist;
            bestScreen = screen;
        }
    }

    if (bestDist < aim.fov && bestScreen.x != 0) {
        // Write new camera angles (external). For Messiah, camera rotation might be at camera+??.
        // We'll use the view matrix to derive yaw/pitch. Simpler: use mouse_event (external)
        // but that's less reliable. Here we assume we have camera angles offset.
        // For brevity, we skip actual angle writing – you can add RPM of current angles.
        // Instead, we'll just simulate a smooth movement using mouse_event (not recommended).
        // In a real cheat you'd find the camera rotation pointer.
        // I'll add a placeholder that works if you have the rotation offset.
        uintptr_t camera = g_game.camera;
        if (camera) {
            // Example: camera rotation at camera + 0x?? – you need to find it.
            // For now, we do nothing – you'll add your own rotation offset.
            // Uncomment when you have the offset:
            // Vec3 currentAngles = g_mem.Read<Vec3>(camera + 0x???);
            // Vec3 targetAngles = { pitch, yaw, 0 };
            // SmoothAim(currentAngles, targetAngles, aim.smooth);
            // g_mem.Write<Vec3>(camera + 0x???, currentAngles);
        }
    }
}

void DrawESP() {
    if (!esp.enabled) return;
    ImDrawList* draw = ImGui::GetBackgroundDrawList();

    for (uintptr_t entity : g_game.GetEntityList()) {
        if (!g_game.IsValidTarget(entity)) continue;
        Vec3 worldPos = g_game.GetEntityPosition(entity);
        Vec3 screen = g_game.WorldToScreen(worldPos);
        if (screen.z <= 0.1f) continue;

        float distance = g_game.GetDistance(g_game.cameraOrigin, worldPos);
        float boxHeight = 600.0f / distance;
        float boxWidth = boxHeight * 0.5f;
        ImVec2 topLeft(screen.x - boxWidth / 2, screen.y - boxHeight);
        ImVec2 bottomRight(screen.x + boxWidth / 2, screen.y);

        if (esp.box) {
            draw->AddRect(topLeft, bottomRight, esp.boxColor, 1.0f);
        }
        if (esp.distance) {
            char buf[32];
            sprintf_s(buf, "%.0fm", distance);
            draw->AddText(ImVec2(screen.x - 15, screen.y - boxHeight - 15), IM_COL32(255, 255, 255, 255), buf);
        }
        if (esp.name) {
            std::string name = g_game.GetPlayerName(entity);
            draw->AddText(ImVec2(screen.x - 20, screen.y + 5), IM_COL32(255, 255, 0, 255), name.c_str());
        }
        if (esp.snaplines) {
            // ensure floating-point math for ImVec2 construction
            draw->AddLine(ImVec2(g_game.screenW / 2.0f, (float)g_game.screenH), ImVec2(screen.x, screen.y), IM_COL32(255, 0, 0, 200), 1.5f);
        }
    }
}

// On-screen red debug overlay: prints entity count and local pawn address.
void DrawDebugOverlay() {
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    // gather runtime info (cheap, okay for debug)
    auto ents = g_game.GetEntityList();
    size_t count = ents.size();
    uintptr_t local = g_game.GetLocalPawn();

    char buf[128];
    sprintf_s(buf, "Entities: %zu\nLocalPawn: 0x%llx", count, (unsigned long long)local);

    // draw at top-left in red
    draw->AddText(ImVec2(10, 10), IM_COL32(255, 0, 0, 255), buf);
}

void RenderMenu() {
    if (!g_menuVisible) return;
    ImGui::Begin("NEW KINGS | Blood Strike External", &g_menuVisible, ImGuiWindowFlags_NoCollapse);
    if (ImGui::BeginTabBar("Tabs")) {
        if (ImGui::BeginTabItem("ESP")) {
            ImGui::Checkbox("Enable ESP", &esp.enabled);
            ImGui::Checkbox("Box", &esp.box);
            ImGui::Checkbox("Health", &esp.health);
            ImGui::Checkbox("Name", &esp.name);
            ImGui::Checkbox("Distance", &esp.distance);
            ImGui::Checkbox("Snap Lines", &esp.snaplines);
            ImGui::ColorEdit4("Box Color", (float*)&esp.boxColor);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Aimbot")) {
            ImGui::Checkbox("Enable Aimbot", &aim.enabled);
            ImGui::SliderFloat("Smooth", &aim.smooth, 1.0f, 20.0f);
            ImGui::SliderFloat("FOV", &aim.fov, 10.0f, 180.0f);
            ImGui::Combo("Bone", &aim.bone, "Head\0Chest\0Pelvis\0");
            ImGui::Checkbox("Visible only", &aim.visibleOnly);
            ImGui::Checkbox("Trigger bot", &aim.triggerBot);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    if (!g_mem.Attach(L"BloodStrike.exe")) {
        MessageBoxA(0, "Game not running", "Error", MB_ICONERROR);
        return 1;
    }
    if (!g_game.Setup(g_mem)) {
        MessageBoxA(0, "Offsets invalid", "Error", MB_ICONERROR);
        return 1;
    }

    HWND hwnd;
    IDXGISwapChain* swap = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    if (!CreateOverlayWindow(hwnd, swap, dev, ctx, rtv)) {
        MessageBoxA(0, "Overlay failed", "Error", MB_ICONERROR);
        return 1;
    }
    // Pass swapchain and rtv into overlay so it can render and release properly
    g_overlay.Initialize(hwnd, swap, dev, ctx, rtv);

    MSG msg = {};
    while (msg.message != WM_QUIT && g_running) {
        while (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_INSERT) {
                g_menuVisible = !g_menuVisible;
                g_overlay.SetMenuVisible(g_menuVisible);
            }
        }

        g_game.UpdateCamera();
        DoAimbot();

        g_overlay.NewFrame();
        DrawESP();
        DrawDebugOverlay(); // <- new debug overlay
        RenderMenu();
        g_overlay.Render();

        // Present (we need swapchain from overlay – we'll use the one we created.)
        if (swap) swap->Present(1, 0);
        Sleep(5);
    }

    g_overlay.Cleanup();
    g_mem.Detach();
    return 0;
}