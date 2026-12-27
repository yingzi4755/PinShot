#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <stdlib.h>
#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
#include <wchar.h>
#include <math.h>
#include <stdio.h>

static HWND mainwin, overlay;
static HINSTANCE instance;
static HFONT font;
static BOOL pending, selecting, registered;
static int vx, vy, vw, vh, pins;
static HBITMAP desktop, shade;
static POINT origin;
static RECT area;
typedef struct {
    HBITMAP image;
    POINT grab;
    BOOL moving;
} Pin;

static void show_error(const WCHAR *msg) {

    MessageBox(mainwin, msg, L"PinShot", MB_ICONWARNING | MB_TOPMOST);
}
static void blit(HDC out, HBITMAP image, int x, int y, int w, int h, int sx, int sy) {
    HDC dc = CreateCompatibleDC(out);
    HGDIOBJ old = SelectObject(dc, image);
    BitBlt(out, x, y, w, h, dc, sx, sy, SRCCOPY);
    SelectObject(dc, old);
    DeleteDC(dc);
}
static HBITMAP copy_region(HDC screen, HBITMAP source, int x, int y, int w, int h, BOOL dim) {
    HDC dst = CreateCompatibleDC(screen), src = source ? CreateCompatibleDC(screen) : screen;
    HBITMAP result = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ a = SelectObject(dst, result), b = source ? SelectObject(src, source) : NULL;
    BOOL ok = FALSE;
    if (a && (!source || b)) {
        if (dim) {
            BLENDFUNCTION blend = {AC_SRC_OVER, 0, 155, 0};
            PatBlt(dst, 0, 0, w, h, BLACKNESS);
            ok = AlphaBlend(dst, 0, 0, w, h, src, x, y, w, h, blend);
        } else
            ok = BitBlt(dst, 0, 0, w, h, src, x, y, SRCCOPY | (source ? 0 : CAPTUREBLT));
    }
    if (source) {
        SelectObject(src, b);
        DeleteDC(src);
    }
    SelectObject(dst, a);
    DeleteDC(dst);
    if (!ok) {
        DeleteObject(result);
        return NULL;
    }
    return result;
}
static LRESULT CALLBACK pin_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Pin *p = (Pin *)GetWindowLongPtr(h, GWLP_USERDATA);
    if (m == WM_CREATE) {
        p = ((CREATESTRUCT *)l)->lpCreateParams;
        SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR)p);
        pins++;
        return 0;
    }
    if (p)
        switch (m) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT r;
            GetClientRect(h, &r);
            blit(dc, p->image, 1, 1, r.right - 2, r.bottom - 2, 0, 0);
            SetDCBrushColor(dc, RGB(50, 124, 245));
            FrameRect(dc, &r, GetStockObject(DC_BRUSH));
            EndPaint(h, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
            p->grab = (POINT){GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            p->moving = TRUE;
            SetCapture(h);
            SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            return 0;
        case WM_MOUSEMOVE:
            if (p->moving && (w & MK_LBUTTON)) {
                POINT pt;
                GetCursorPos(&pt);
                SetWindowPos(h, HWND_TOPMOST, pt.x - p->grab.x, pt.y - p->grab.y, 0, 0,
                             SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;
        case WM_LBUTTONUP:
            ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED:
            p->moving = FALSE;
            return 0;
        case WM_LBUTTONDBLCLK:
            DestroyWindow(h);
            return 0;
        case WM_CLOSE:
            return 0;
        case WM_DESTROY:
            SetWindowLongPtr(h, GWLP_USERDATA, 0);
            DeleteObject(p->image);
            free(p);
            pins--;
            return 0;
        }
    return DefWindowProc(h, m, w, l);
}
static void cleanup(void) {
    if (desktop)
        DeleteObject(desktop);
    if (shade)
        DeleteObject(shade);
    desktop = shade = NULL;
    selecting = FALSE;
    overlay = NULL;
}
#include "ocr.h"
#include "tools.h"
static void capture(void) {
    vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HDC dc = GetDC(NULL);
    desktop = copy_region(dc, NULL, vx, vy, vw, vh, FALSE);
    if (desktop)
        shade = copy_region(dc, desktop, 0, 0, vw, vh, TRUE);
    ReleaseDC(NULL, dc);
    if (shade)
        overlay = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"PS_Select", L"",
                                 WS_POPUP | WS_CLIPCHILDREN, vx, vy, vw, vh, NULL, NULL, instance, NULL);
    if (!overlay) {
        cleanup();
        show_error(L"截图失败。请确认系统允许截图。");
        return;
    }
    ShowWindow(overlay, SW_SHOW);
    SetForegroundWindow(overlay);
    SetFocus(overlay);
}
#include "tray.h"
int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR args, int show) {
    (void)prev;
    (void)args;
    (void)show;
    instance = inst;
    HWND existing = FindWindow(L"PS_Main", L"PinShot 2.4.0 · 截图快捷键");
    if (existing) {
        SetForegroundWindow(existing);
        PostMessage(existing, SHOW_SETTINGS, 0, 0);
        return 0;
    }
    INITCOMMONCONTROLSEX cc = {sizeof cc, ICC_HOTKEY_CLASS};
    if (!InitCommonControlsEx(&cc))
        return 1;
    typedef BOOL(WINAPI * SetDpi)(HANDLE);
    SetDpi dpi =
        (SetDpi)(void *)GetProcAddress(GetModuleHandle(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (!dpi || !dpi((HANDLE)-4))
        SetProcessDPIAware();
    WNDCLASS cls = {0};
    cls.hInstance = inst;
    cls.hIcon = LoadIcon(inst, MAKEINTRESOURCE(101));
    cls.hCursor = LoadCursor(NULL, IDC_ARROW);
    cls.lpfnWndProc = main_proc;
    cls.lpszClassName = L"PS_Main";
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    if (!RegisterClass(&cls))
        return 1;
    cls.lpfnWndProc = reader_proc;
    cls.lpszClassName = L"PS_Reader";
    if (!RegisterClass(&cls))
        return 1;
    cls.hbrBackground = NULL;
    cls.style = CS_DBLCLKS;
    cls.lpfnWndProc = pin_proc;
    cls.lpszClassName = L"PS_Pin";
    if (!RegisterClass(&cls))
        return 1;
    cls.style = 0;
    cls.lpfnWndProc = select_proc;
    cls.lpszClassName = L"PS_Select";
    cls.hCursor = NULL;
    if (!RegisterClass(&cls))
        return 1;
    DWORD style = WS_CAPTION | WS_SYSMENU;
    RECT r = {0, 0, 390, 158};
    AdjustWindowRect(&r, style, FALSE);
    if (!CreateWindow(L"PS_Main", L"PinShot 2.4.0 · 截图快捷键", style, CW_USEDEFAULT, CW_USEDEFAULT,
                      r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL))
        return 1;
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
