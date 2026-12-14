#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include "bmp.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <vector>

namespace {
constexpr UINT OpenBmpCommand = 100;
constexpr int Padding = 18;
constexpr std::uint32_t Canvas = 0x00f1f3f6;
Image figure;
bool dragged = false;
bool moved = false;
POINT grab{}, initial{};
double centerX = 0.5, centerY = 0.5;
int colorIndex = -1;

RECT FigureRect(const RECT& client)
{
    const int width = client.right, height = client.bottom;
    const double scale = std::min({1.0, std::max(1, width - 2 * Padding) / double(figure.width),
        std::max(1, height - 2 * Padding) / double(figure.height)});
    const int w = std::max(1, int(figure.width * scale));
    const int h = std::max(1, int(figure.height * scale));
    const int x = std::clamp(int(std::lround(width * centerX)) - w / 2, 0, std::max(0, width - w));
    const int y = std::clamp(int(std::lround(height * centerY)) - h / 2, 0, std::max(0, height - h));
    return {x, y, x + w, y + h};
}

int SourceIndex(POINT point, const RECT& rect)
{
    if (!PtInRect(&rect, point)) return -1;
    const int x = (point.x - rect.left) * figure.width / (rect.right - rect.left);
    const int y = (point.y - rect.top) * figure.height / (rect.bottom - rect.top);
    return y * figure.width + x;
}

bool HitFigure(HWND window, POINT point)
{
    if (figure.pixels.empty()) return false;
    RECT client{};
    GetClientRect(window, &client);
    const int index = SourceIndex(point, FigureRect(client));
    return index >= 0 && figure.visible[index];
}

void DisplayFile(HWND window, const wchar_t* path)
{
    try {
        figure = LoadFigure(path);
        centerX = centerY = 0.5;
        colorIndex = -1;
        InvalidateRect(window, nullptr, FALSE);
    } catch (const std::exception&) {
        MessageBoxW(window, L"Не удалось открыть BMP с фигурой на однотонном фоне.",
                    L"Открытие изображения", MB_OK | MB_ICONWARNING);
    }
}

void ChooseBmp(HWND window)
{
    wchar_t file[32768]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = window;
    dialog.lpstrFilter = L"Изображения BMP (*.bmp)\0*.bmp\0Все файлы\0*.*\0";
    dialog.lpstrFile = file;
    dialog.nMaxFile = sizeof(file) / sizeof(*file);
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (GetOpenFileNameW(&dialog)) DisplayFile(window, file);
}

void Paint(HWND window)
{
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window, &paint);
    RECT client{};
    GetClientRect(window, &client);
    if (client.right > 0 && client.bottom > 0) {
        if (figure.pixels.empty()) {
            HBRUSH brush = CreateSolidBrush(RGB(241, 243, 246));
            FillRect(dc, &client, brush);
            DeleteObject(brush);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(41, 47, 60));
            DrawTextW(dc, L"Выберите изображение BMP в меню «Файл».", -1, &client,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            const auto target = FigureRect(client);
            constexpr std::uint32_t palette[] = {0x2457a9, 0xc24639, 0x26724b};
            const int w = int(client.right), h = int(client.bottom);
            std::vector<std::uint32_t> surface(std::size_t(w) * h, Canvas);
            for (int y = target.top; y < target.bottom; ++y) {
                for (int x = target.left; x < target.right; ++x) {
                    const int index = SourceIndex({x, y}, target);
                    if (!figure.visible[index]) continue;
                    const auto pixel = figure.pixels[index];
                    surface[y * w + x] = colorIndex >= 0 && pixel == figure.figureColor
                        ? palette[colorIndex] : pixel;
                }
            }
            BITMAPINFO dib{};
            dib.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            dib.bmiHeader.biWidth = w;
            dib.bmiHeader.biHeight = -h;
            dib.bmiHeader.biPlanes = 1;
            dib.bmiHeader.biBitCount = 32;
            dib.bmiHeader.biCompression = BI_RGB;
            SetDIBitsToDevice(dc, 0, 0, w, h, 0, 0, 0, h, surface.data(), &dib, DIB_RGB_COLORS);
        }
    }
    EndPaint(window, &paint);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    const POINT mouse{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == OpenBmpCommand) {
            ChooseBmp(hwnd);
            return 0;
        }
        break;
    case WM_PAINT:
        Paint(hwnd);
        return 0;
    case WM_SIZE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_LBUTTONDOWN:
        if (HitFigure(hwnd, mouse)) {
            RECT client{};
            GetClientRect(hwnd, &client);
            const RECT rect = FigureRect(client);
            initial = mouse;
            grab = {mouse.x - (rect.left + rect.right) / 2, mouse.y - (rect.top + rect.bottom) / 2};
            moved = false;
            dragged = true;
            SetCapture(hwnd);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (dragged) {
            if (!moved && std::abs(mouse.x - initial.x) < 4 && std::abs(mouse.y - initial.y) < 4)
                return 0;
            moved = true;
            RECT client{};
            GetClientRect(hwnd, &client);
            centerX = std::clamp(double(mouse.x - grab.x) / std::max(1L, client.right), 0.0, 1.0);
            centerY = std::clamp(double(mouse.y - grab.y) / std::max(1L, client.bottom), 0.0, 1.0);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (dragged) {
            dragged = false;
            ReleaseCapture();
            if (!moved && HitFigure(hwnd, mouse)) {
                const int next = colorIndex + 1;
                colorIndex = next < 3 ? next : -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    case WM_CAPTURECHANGED:
        dragged = false;
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    WNDCLASSW cls{};
    cls.hInstance = instance;
    cls.lpfnWndProc = WindowProc;
    cls.lpszClassName = L"Practice2Bmp";
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&cls)) {
        CoUninitialize();
        return 1;
    }
    HMENU menu = CreateMenu(), fileMenu = CreatePopupMenu();
    AppendMenuW(fileMenu, MF_STRING, OpenBmpCommand, L"&Открыть BMP…\tCtrl+O");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), L"&Файл");
    HWND window = CreateWindowExW(0, cls.lpszClassName, L"Практика № 2 — Просмотр BMP",
                    WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 760, 550,
                    nullptr, menu, instance, nullptr);
    if (!window) {
        DestroyMenu(menu);
        CoUninitialize();
        return 1;
    }
    int count = 0;
    wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (args && count > 1) DisplayFile(window, args[1]);
    LocalFree(args);
    ShowWindow(window, show);
    ACCEL accel{FVIRTKEY | FCONTROL, 'O', OpenBmpCommand};
    HACCEL shortcuts = CreateAcceleratorTableW(&accel, 1);
    MSG msg{};
    int result;
    while ((result = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        if (!TranslateAcceleratorW(window, shortcuts, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    DestroyAcceleratorTable(shortcuts);
    CoUninitialize();
    return result < 0 ? 1 : static_cast<int>(msg.wParam);
}
