#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <string>
static ID3D11Device*            g_pd3dDevice = NULL;
static ID3D11DeviceContext*     g_pd3dDeviceContext = NULL;
static IDXGISwapChain*          g_pSwapChain = NULL;
static ID3D11RenderTargetView*  g_mainRenderTargetView = NULL;

// Forward declarations of helper functions
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Main code
int main(int, char**)
{
    // Create application window
    //ImGui_ImplWin32_EnableDpiAwareness();
    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, _T("Serial port"), NULL };
    ::RegisterClassEx(&wc);
    //HWND main_hwnd = ::CreateWindow(wc.lpszClassName, _T("**serial**"), WS_OVERLAPPEDWINDOW, 100, 100, 400, 600, NULL, NULL, wc.hInstance, NULL);
    HWND main_hwnd = ::CreateWindow(wc.lpszClassName, _T("Terminal"), WS_OVERLAPPEDWINDOW, 300,300, 520, 655, NULL, NULL, wc.hInstance, NULL);

    // Initialize Direct3D
    if (!CreateDeviceD3D(main_hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClass(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // Show the window
    ::ShowWindow(GetConsoleWindow(), SW_HIDE);
    ::ShowWindow(main_hwnd, SW_HIDE);
    ::ShowWindow(main_hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(main_hwnd);

    // Setup Dear ImGui context
    //IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();// (void)io;
    io.IniFilename = nullptr;

    //io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    //io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
    ImGui::StyleColorsLight();
    
    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(main_hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    //bool show_another_window = false;
    bool cr = true, lf = false;
    char in_send_buf[300] = "";

    struct Ser_set {
        int com;
        uint32_t timeout;
        uint32_t interval;

    };

    Ser_set serial_settings{1,1,1};
    const char* bud_items[] = { "110", "300", "600", "4800", "9600", "19200", "115200" };
    static int current_bud = 4;
    const char* parity_items[] = { "None", "Even", "Odd" };
    static int current_parity = 0;
    const char* bit_size_items[] = { "8", "7", "6" ,"5"};
    static int current_bit_size = 0;
    char config_status[20]{"Nothing!"};

    //
    struct Ser_reci {
        char message[24000];
    };
    Ser_reci serial_receive{};
    // Main loop
    bool done = false;
    while (!done)
    {
        // Poll and handle messages (inputs, window resize, etc.)
        // See the WndProc() function below for our to dispatch events to the Win32 backend.
        MSG msg;
        while (::PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        // Start the Dear ImGui frame
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // 1. config
        {
            ImGui::SetNextWindowPos({ 2,0 }, ImGuiCond_Once);
            ImGui::SetNextWindowSize({ 500,100 });
            ImGui::SetNextWindowBgAlpha(1.0f);
            
            ImGui::Begin("config", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBringToFrontOnFocus);
            ImGui::Text("COM:");
            ImGui::SameLine();
            ImGui::PushItemWidth(70);
            
            if (ImGui::InputInt("##", &serial_settings.com))
            {
                if (serial_settings.com < 1)
                    serial_settings.com = 1;
                else if (serial_settings.com > 100)
                    serial_settings.com = 100;
            }
            ImGui::SameLine();
            ImGui::Text("Bud:");
            ImGui::SameLine();
            ImGui::PushItemWidth(80);
            ImGui::Combo("##1", &current_bud, bud_items, IM_ARRAYSIZE(bud_items));

            ImGui::SameLine();
            ImGui::Text("Parity:");
            ImGui::PushItemWidth(60);
            ImGui::SameLine();
            ImGui::Combo("##2", &current_parity, parity_items, IM_ARRAYSIZE(parity_items));
            ImGui::SameLine();
            ImGui::Text("Bit Size:");
            ImGui::PushItemWidth(50);
            ImGui::SameLine();
            ImGui::Combo("##3", &current_bit_size, bit_size_items, IM_ARRAYSIZE(bit_size_items));
            
            if (ImGui::Button(" Connect "))
            {
                //try to connect
                strcpy(config_status, "Try to connect!\0");
            }
            
            ImGui::Text("Status:%s,COM:%d,Bud:%s,Parity:%s,Bit Size:%s",
                config_status ,serial_settings.com , bud_items[current_bud],parity_items[current_parity],bit_size_items[current_bit_size]);
            ImGui::End();
        }
        // 2.Receive
        {
            ImGui::SetNextWindowPos({ 2,105 }, ImGuiCond_Once);
            ImGui::SetNextWindowSize({ 500,250 });
            ImGui::SetNextWindowBgAlpha(1.0f);

            ImGui::Begin("Receive", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBringToFrontOnFocus);
            //ImGui::Text("Sample text");
            //ImGui::PushItemWidth(500);
            ImGui::InputTextMultiline("##21", serial_receive.message, IM_ARRAYSIZE(serial_receive.message), {485,215},ImGuiInputTextFlags_::ImGuiInputTextFlags_ReadOnly);

            ImGui::End();
        }
        // 3.Send
        {
            ImGui::SetNextWindowPos({2,360}, ImGuiCond_Once);
            ImGui::SetNextWindowSize({500,250});
            ImGui::SetNextWindowBgAlpha(1.0f);

            ImGui::Begin("Send",nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | 
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBringToFrontOnFocus);                          // Create a window called "Hello, world!" and append into it.

            ImGui::Text("Write your message:");               // Display some text (you can use a format strings too)
            
            
            ImGui::InputText("##31", in_send_buf, IM_ARRAYSIZE(in_send_buf));
            ImGui::SameLine();
            // ameLine(GetWindowWidth() - 30);
            char buf[30];
            if (ImGui::Button(" submit "))                            // Buttons return true when clicked (most widgets return true when edited/activated)
            {
                buf[0] = 'S';buf[1] = 'e';buf[2] = 'n';
                buf[3] = 't'; buf[4] = '!'; buf[5] = '\0';
                strcpy(serial_receive.message, "a\n message\n added\n to\n receive\n area\n!! ");

            }
            ImGui::Checkbox("CR", &cr);
            ImGui::SameLine();
            ImGui::Checkbox("LF", &lf);

            ImGui::Text("Status = %s", buf);


            //ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);

            ImGui::End();
        }

        // Rendering
        ImGui::Render();
        const float clear_color_with_alpha[4] = {1,1,1,1};
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, NULL);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_pSwapChain->Present(1, 0); // Present with vsync
        //g_pSwapChain->Present(0, 0); // Present without vsync
    }

    // Cleanup
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(main_hwnd);
    ::UnregisterClass(wc.lpszClassName, wc.hInstance);

    return 0;
}

// Helper functions

bool CreateDeviceD3D(HWND hWnd)
{
    // Setup swap chain
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    //createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    if (D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext) != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = NULL; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = NULL; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = NULL; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, NULL, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = NULL; }
}

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Win32 message handler
// You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
// - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application, or clear/overwrite your copy of the mouse data.
// - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application, or clear/overwrite your copy of the keyboard data.
// Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (g_pd3dDevice != NULL && wParam != SIZE_MINIMIZED)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProc(hWnd, msg, wParam, lParam);
}
