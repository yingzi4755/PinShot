enum { BOX, OVAL, ARROW, MOSAIC, TEXTTOOL, PEN, UNDO, OCR, PIN, SAVE, CANCEL, COPY_IMAGE, NTOOLS };
enum { NEW = 16, MOVEBOX, DRAW, MOVETEXT };
#define BLUE RGB(48, 123, 247)
#define INK RGB(244, 66, 60)
#define BW 42
#define BH 46
#define BARWIDTH (BW * NTOOLS + 40)
typedef struct {
    int kind;
    POINT a, b, path[1024];
    int n;
    WCHAR text[256];
} Mark;
static Mark marks[128];
static int count, mode, tool = -1, hover = -1;
static BOOL ready, dialog;
static RECT bar, initial;
static HWND input;
static POINT textAt;
static const WCHAR *names[] = {L"矩形",     L"椭圆",       L"箭头",         L"马赛克",
                               L"添加文字", L"画笔",       L"撤销  Ctrl+Z", L"识别文字  O",
                               L"置顶  P",  L"保存  Ctrl+S", L"取消  Esc",    L"复制图片  Enter"};
static int clamp(int v, int a, int b) { return max(a, min(v, b)); }
static RECT between(POINT a, POINT b) {
    return (RECT){min(a.x, b.x), min(a.y, b.y), max(a.x, b.x), max(a.y, b.y)};
}
static void line(HDC dc, int x, int y, int a, int b) {
    MoveToEx(dc, x, y, NULL);
    LineTo(dc, a, b);
}
static void arrow(HDC dc, POINT a, POINT b, int size) {
    line(dc, a.x, a.y, b.x, b.y);
    double angle = atan2(b.y - a.y, b.x - a.x);
    for (int sign = -1; sign <= 1; sign += 2) {
        double t = angle + sign * 0.56;
        line(dc, b.x, b.y, b.x - round(size * cos(t)), b.y - round(size * sin(t)));
    }
}
static void fill(HDC dc, RECT r, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
}
static void label(HDC dc, RECT r, PCWSTR text, COLORREF color) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    SelectObject(dc, font);
    DrawText(dc, text, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
}
static void annotate(HDC dc) {
    int state = SaveDC(dc);
    IntersectClipRect(dc, area.left, area.top, area.right, area.bottom);
    HPEN pen = CreatePen(PS_SOLID, 3, INK);
    SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    SelectObject(dc, font);
    SetTextColor(dc, INK);
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < count; i++) {
        Mark *m = &marks[i];
        RECT r = between(m->a, m->b);
        switch (m->kind) {
        case BOX:
            Rectangle(dc, r.left, r.top, r.right, r.bottom);
            break;
        case OVAL:
            Ellipse(dc, r.left, r.top, r.right, r.bottom);
            break;
        case ARROW:
            arrow(dc, m->a, m->b, 15);
            break;
        case PEN:
            Polyline(dc, m->path, m->n);
            break;
        case TEXTTOOL:
            TextOut(dc, m->a.x, m->a.y, m->text, lstrlenW(m->text));
            break;
        case MOSAIC: {
            int w = r.right - r.left, h = r.bottom - r.top;
            if (!w || !h)
                break;
            int tw = (w + 11) / 12, th = (h + 11) / 12;
            HDC tmp = CreateCompatibleDC(dc);
            HBITMAP tiny = CreateCompatibleBitmap(dc, tw, th);
            HGDIOBJ old = SelectObject(tmp, tiny);
            SetStretchBltMode(tmp, HALFTONE);
            SetBrushOrgEx(tmp, 0, 0, NULL);
            StretchBlt(tmp, 0, 0, tw, th, dc, r.left, r.top, w, h, SRCCOPY);
            SetStretchBltMode(dc, COLORONCOLOR);
            StretchBlt(dc, r.left, r.top, w, h, tmp, 0, 0, tw, th, SRCCOPY);
            SelectObject(tmp, old);
            DeleteObject(tiny);
            DeleteDC(tmp);
            break;
        }
        }
    }
    RestoreDC(dc, state);
    DeleteObject(pen);
}
static RECT monitor_bounds(void) {
    POINT center = {vx + (area.left + area.right) / 2, vy + (area.top + area.bottom) / 2};
    MONITORINFO mi = {0};
    mi.cbSize = sizeof mi;
    GetMonitorInfo(MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST), &mi);
    OffsetRect(&mi.rcMonitor, -vx, -vy);
    return mi.rcMonitor;
}
static void position_bar(void) {
    RECT r = monitor_bounds();
    int x = clamp(area.right - BARWIDTH, r.left, r.right - BARWIDTH);
    int y = area.bottom + 10;
    if (y + BH > r.bottom)
        y = area.top - BH - 10;
    if (y < r.top)
        y = r.bottom - BH - 8;
    bar = (RECT){x, y, x + BARWIDTH, y + BH};
}
static RECT button(int i) {
    int x = bar.left + 4 + i * BW + (i > OCR ? 32 : 0);
    return (RECT){x, bar.top + 3, x + BW + (i == OCR ? 32 : 0), bar.bottom - 3};
}
static int hit(POINT p) {
    if (ready)
        for (int i = 0; i < NTOOLS; i++) {
            RECT r = button(i);
            if (PtInRect(&r, p))
                return i;
        }
    return -1;
}
static void toolbar(HDC dc) {
    RECT border = bar;
    InflateRect(&border, 1, 1);
    fill(dc, border, RGB(195, 201, 209));
    fill(dc, bar, RGB(255, 255, 255));
    for (int i = 0; i < NTOOLS; i++) {
        RECT r = button(i);
        int x = r.left + BW / 2, y = (r.top + r.bottom) / 2;
        COLORREF color = i == CANCEL                                            ? RGB(220, 54, 69)
                         : i == UNDO && !count                                  ? RGB(193, 201, 210)
                         : i == COPY_IMAGE || i == PIN || i == OCR || i == tool ? BLUE
                                                                                : RGB(63, 74, 90);
        if (i == hover || i == tool || i == OCR)
            fill(dc, r, i == hover || i == tool ? RGB(210, 232, 255) : RGB(237, 245, 255));
        HPEN pen = CreatePen(PS_SOLID, 2, color);
        HGDIOBJ old = SelectObject(dc, pen);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        switch (i) {
        case BOX:
            Rectangle(dc, x - 9, y - 9, x + 10, y + 10);
            break;
        case OVAL:
            Ellipse(dc, x - 10, y - 10, x + 11, y + 11);
            break;
        case ARROW:
            arrow(dc, (POINT){x - 10, y + 10}, (POINT){x + 9, y - 9}, 12);
            break;
        case MOSAIC:
            for (int j = 0; j < 9; j++) {
                int a = x - 10 + j % 3 * 7, b = y - 10 + j / 3 * 7;
                fill(dc, (RECT){a, b, a + 7, b + 7}, j % 2 ? RGB(175, 188, 200) : color);
            }
            break;
        case TEXTTOOL:
            line(dc, x - 9, y - 9, x + 10, y - 9);
            line(dc, x, y - 9, x, y + 10);
            break;
        case PEN:
            line(dc, x - 10, y + 10, x - 8, y + 4);
            line(dc, x - 8, y + 4, x + 6, y - 10);
            line(dc, x + 6, y - 10, x + 10, y - 6);
            line(dc, x + 10, y - 6, x - 4, y + 8);
            line(dc, x - 4, y + 8, x - 10, y + 10);
            break;
        case UNDO:
            arrow(dc, (POINT){x + 8, y - 5}, (POINT){x - 10, y - 5}, 8);
            line(dc, x + 8, y - 5, x + 8, y + 8);
            line(dc, x + 8, y + 8, x - 5, y + 8);
            break;
        case OCR:
            for (int a = -1; a <= 1; a += 2)
                for (int b = -1; b <= 1; b += 2) {
                    line(dc, x + 10 * a, y + 10 * b, x + 4 * a, y + 10 * b);
                    line(dc, x + 10 * a, y + 10 * b, x + 10 * a, y + 4 * b);
                }
            label(dc, (RECT){x - 9, y - 10, x + 10, y + 10}, L"A", BLUE);
            r.left = x + 12;
            label(dc, r, L"识字", BLUE);
            break;
        case SAVE:
            Rectangle(dc, x - 10, y - 10, x + 11, y + 11);
            Rectangle(dc, x - 5, y - 10, x + 6, y - 2);
            Rectangle(dc, x - 6, y + 3, x + 7, y + 10);
            break;
        case CANCEL:
            line(dc, x - 9, y - 9, x + 10, y + 10);
            line(dc, x - 9, y + 9, x + 10, y - 10);
            break;
        case PIN:
            line(dc, x - 7, y - 10, x + 8, y - 10);
            line(dc, x - 5, y - 10, x - 5, y - 2);
            line(dc, x + 5, y - 10, x + 5, y - 2);
            line(dc, x - 5, y - 2, x - 9, y + 3);
            line(dc, x + 5, y - 2, x + 9, y + 3);
            line(dc, x - 9, y + 3, x + 10, y + 3);
            line(dc, x, y + 3, x, y + 12);
            break;
        case COPY_IMAGE:
            line(dc, x - 10, y, x - 3, y + 8);
            line(dc, x - 3, y + 8, x + 11, y - 9);
            break;
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    if (hover >= 0) {
        RECT r = button(hover);
        int x = clamp(r.left - 48, bar.left, bar.right - 142);
        int y = bar.top >= monitor_bounds().top + 34 ? bar.top - 32 : bar.bottom + 2;
        RECT tip = {x, y, x + 142, y + 30};
        fill(dc, tip, RGB(31, 41, 55));
        label(dc, tip, names[hover], RGB(255, 255, 255));
    }
}
static POINT handle(int i) {
    return (POINT){i & 1   ? area.left
                   : i & 2 ? area.right
                           : (area.left + area.right) / 2,
                   i & 4   ? area.top
                   : i & 8 ? area.bottom
                           : (area.top + area.bottom) / 2};
}
static int grip(POINT p) {
    for (int i = 10; i > 0; i--) {
        if ((i & 3) == 3)
            continue;
        POINT q = handle(i);
        if (abs(p.x - q.x) <= 6 && abs(p.y - q.y) <= 6)
            return i;
    }
    return 0;
}
static int movingText;
static POINT textStart;
static HBRUSH editPaper;
static RECT editBounds;
static int text_hit(POINT p) {
    if (!ready || !PtInRect(&area, p) || (tool != -1 && tool != TEXTTOOL))
        return -1;
    for (int i = count - 1; i >= 0; i--) {
        Mark *m = &marks[i];
        if (m->kind != TEXTTOOL)
            continue;
        RECT r = {m->a.x - 2, m->a.y - 2, m->a.x + m->b.x + 2, m->a.y + m->b.y + 2};
        if (PtInRect(&r, p))
            return i;
    }
    return -1;
}
static BOOL edit_hit(POINT p) {
    RECT r = editBounds;
    InflateRect(&r, 5, 5);
    r.left -= 12;
    return input && PtInRect(&r, p);
}
static void place_edit(void) {
    int x = textAt.x, y = textAt.y, w = max(1, min(260, area.right - x)), height = min(23, area.bottom - y);
    editBounds = (RECT){x, y, x + w, y + height};
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP tile = copy_region(screen, desktop, x, y, w, height, FALSE);
    HGDIOBJ old = SelectObject(dc, tile);
    if (old) {
        SetViewportOrgEx(dc, -x, -y, NULL);
        annotate(dc);
        SelectObject(dc, old);
    }
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    if (editPaper)
        DeleteObject(editPaper);
    editPaper = tile ? CreatePatternBrush(tile) : NULL;
    DeleteObject(tile);
    MoveWindow(input, x, y, w, height, TRUE);
    InvalidateRect(input, NULL, TRUE);
    InvalidateRect(overlay, NULL, FALSE);
}
static void update_pointer(POINT p) {
    LPCWSTR id = IDC_CROSS;
    if (ready && (PtInRect(&bar, p) || edit_hit(p) || text_hit(p) >= 0))
        id = IDC_HAND;
    else if (ready) {
        int g = grip(p);
        id = g == 5 || g == 10                ? IDC_SIZENWSE
             : g == 6 || g == 9               ? IDC_SIZENESW
             : g == 1 || g == 2               ? IDC_SIZEWE
             : g                              ? IDC_SIZENS
             : tool < 0 && PtInRect(&area, p) ? IDC_HAND
                                              : IDC_CROSS;
    }
    SetCursor(LoadCursor(NULL, id));
}
static void render(HDC dc) {
    blit(dc, shade, 0, 0, vw, vh, 0, 0);
    if (!ready && !selecting)
        return;
    int w = area.right - area.left, h = area.bottom - area.top;
    blit(dc, desktop, area.left, area.top, w, h, area.left, area.top);
    annotate(dc);
    HPEN pen = CreatePen(PS_SOLID, 2, BLUE);
    HGDIOBJ old = SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, area.left - 1, area.top - 1, area.right + 2, area.bottom + 2);
    SelectObject(dc, old);
    DeleteObject(pen);
    SelectObject(dc, GetStockObject(WHITE_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, BLUE);
    for (int i = 1; i <= 10; i++)
        if ((i & 3) != 3) {
            POINT q = handle(i);
            Ellipse(dc, q.x - 5, q.y - 5, q.x + 6, q.y + 6);
        }
    WCHAR dims[50];
    swprintf(dims, 50, L"%d × %d", w, h);
    RECT mon = monitor_bounds();
    int x = clamp(area.left, mon.left, mon.right - 136), y = area.top - 39;
    if (y < mon.top)
        y = area.top + 8;
    RECT size = {x, y, x + 136, y + 30};
    fill(dc, size, RGB(32, 42, 58));
    label(dc, size, dims, RGB(255, 255, 255));
    if (input) {
        RECT r = editBounds;
        InflateRect(&r, 4, 4);
        SetDCBrushColor(dc, BLUE);
        FrameRect(dc, &r, GetStockObject(DC_BRUSH));
        fill(dc, (RECT){r.left - 12, r.top, r.left, r.bottom}, BLUE);
        for (int i = 0; i < 3; i++)
            fill(dc, (RECT){r.left - 9, r.top + 9 + i * 6, r.left - 3, r.top + 11 + i * 6},
                 RGB(255, 255, 255));
    }
    if (ready && !selecting)
        toolbar(dc);
}
static void commit_text(void) {
    if (!input)
        return;
    if (GetWindowTextLength(input) && count < 128) {
        Mark *m = &marks[count++];
        m->kind = TEXTTOOL;
        m->a = m->b = textAt;
        GetWindowText(input, m->text, 256);
        HDC dc = GetDC(input);
        HGDIOBJ old = SelectObject(dc, font);
        SIZE size = {0};
        GetTextExtentPoint32(dc, m->text, lstrlenW(m->text), &size);
        SelectObject(dc, old);
        ReleaseDC(input, dc);
        m->b = (POINT){size.cx, size.cy};
    }
    DestroyWindow(input);
    if (editPaper)
        DeleteObject(editPaper);
    editPaper = NULL;
    input = NULL;
    SetFocus(overlay);
}
static LRESULT CALLBACK text_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
static WNDPROC originalEdit;
static LRESULT CALLBACK text_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) {
        if (w == VK_ESCAPE)
            SetWindowText(h, L"");
        commit_text();
        InvalidateRect(overlay, NULL, FALSE);
        return 0;
    }
    return CallWindowProc(originalEdit, h, msg, w, l);
}
#include "export.h"
// Packed bottom-up 24-bit CF_DIB. No file header, palette or ambiguous alpha channel.
static BOOL copy_image(HBITMAP image, int width, int height) {
    if (width <= 0 || height <= 0)
        return FALSE;
    SIZE_T stride = ((SIZE_T)width * 3 + 3) & ~(SIZE_T)3;
    if (stride > MAXDWORD / (SIZE_T)height)
        return FALSE;
    DWORD bytes = (DWORD)(stride * height);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(BITMAPINFOHEADER) + bytes);
    if (!mem)
        return FALSE;
    BITMAPINFOHEADER *header = GlobalLock(mem);
    BOOL ok = FALSE;
    if (header) {
        *header = (BITMAPINFOHEADER){sizeof *header, width, height, 1, 24, BI_RGB, bytes, 0, 0, 0, 0};
        HDC dc = GetDC(NULL);
        int rows = dc ? GetDIBits(dc, image, 0, height, header + 1, (BITMAPINFO *)header, DIB_RGB_COLORS) : 0;
        if (dc)
            ReleaseDC(NULL, dc);
        GlobalUnlock(mem);
        if (rows == height) {
            for (int i = 0; i < 6; i++) {
                if (OpenClipboard(mainwin)) {
                    ok = EmptyClipboard() && SetClipboardData(CF_DIB, mem) != NULL;
                    CloseClipboard();
                    break;
                }
                Sleep(15);
            }
        }
    }
    if (!ok)
        GlobalFree(mem);
    return ok;
}
static void action(HWND h, int id) {
    if (id == CANCEL) {
        DestroyWindow(h);
        return;
    }
    if (id < UNDO) {
        tool = tool == id ? -1 : id;
        return;
    }
    if (id == UNDO) {
        if (count)
            count--;
        return;
    }
    int x = area.left, y = area.top, width = area.right - x, height = area.bottom - y;
    dialog = TRUE;
    if (id == OCR && (reader || reading)) {
        MessageBox(h, L"请先关闭之前的识字窗口，等上次识别完成后再试。", L"PinShot", MB_OK);
        dialog = FALSE;
        return;
    }
    HDC dc = GetDC(NULL);
    HBITMAP image = copy_region(dc, desktop, x, y, width, height, FALSE);
    if (image && count) {
        HDC tmp = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(tmp, image);
        SetViewportOrgEx(tmp, -x, -y, NULL);
        annotate(tmp);
        SelectObject(tmp, old);
        DeleteDC(tmp);
    }
    ReleaseDC(NULL, dc);
    if (!image) {
        dialog = FALSE;
        DestroyWindow(h);
        show_error(L"无法创建截图。");
        return;
    }
    if (id == COPY_IMAGE) {
        BOOL ok = copy_image(image, width, height);
        DeleteObject(image);
        if (ok)
            DestroyWindow(h);
        else {
            MessageBox(h, L"图片未能写入剪贴板。选区已保留，请稍后重试。", L"PinShot", MB_ICONWARNING);
            SetFocus(h);
        }
        dialog = FALSE;
        return;
    }
    if (id == SAVE) {
        BOOL ok = save_image(h, image);
        DeleteObject(image);
        dialog = FALSE;
        if (ok)
            DestroyWindow(h);
        else
            SetFocus(h);
        return;
    }
    DestroyWindow(h);
    dialog = FALSE;
    if (id == OCR) {
        start_ocr(image);
        return;
    }
    Pin *p = calloc(1, sizeof(Pin));
    if (p)
        p->image = image;
    if (p && CreateWindowEx(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"PS_Pin", L"",
                            WS_POPUP | WS_VISIBLE, vx + x - 1, vy + y - 1, width + 2, height + 2, NULL, NULL,
                            instance, p))
        return;
    DeleteObject(image);
    free(p);
    show_error(L"无法创建贴图。");
}
static void drag_to(POINT p) {
    p.x = clamp(p.x, 0, vw);
    p.y = clamp(p.y, 0, vh);
    if (mode == MOVETEXT) {
        int w = movingText < 0 ? 32 : marks[movingText].b.x;
        int h = movingText < 0 ? 23 : marks[movingText].b.y;
        POINT q = {clamp(textStart.x + p.x - origin.x, area.left, area.right - w),
                   clamp(textStart.y + p.y - origin.y, area.top, area.bottom - h)};
        if (movingText < 0) {
            textAt = q;
            place_edit();
        } else
            marks[movingText].a = q;
    } else if (mode == NEW)
        area = between(origin, p);
    else if (mode == MOVEBOX) {
        int dx = clamp(p.x - origin.x, -initial.left, vw - initial.right);
        int dy = clamp(p.y - origin.y, -initial.top, vh - initial.bottom);
        OffsetRect(&area, initial.left + dx - area.left, initial.top + dy - area.top);
    } else if (mode == DRAW) {
        Mark *m = &marks[count - 1];
        m->b = (POINT){clamp(p.x, area.left, area.right - 1), clamp(p.y, area.top, area.bottom - 1)};
        if (m->kind == PEN && m->n < 1024)
            m->path[m->n++] = m->b;
    } else {
        if (mode & 1)
            area.left = min(p.x, area.right - 3);
        if (mode & 2)
            area.right = max(p.x, area.left + 3);
        if (mode & 4)
            area.top = min(p.y, area.bottom - 3);
        if (mode & 8)
            area.bottom = max(p.y, area.top + 3);
    }
}
static LRESULT CALLBACK select_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    switch (msg) {
    case WM_CREATE:
        ready = FALSE;
        count = mode = 0;
        tool = hover = -1;
        input = NULL;
        return 0;
    case WM_SETCURSOR:
        if ((HWND)w == h && LOWORD(l) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(h, &pt);
            update_pointer(pt);
            return TRUE;
        }
        break;
    case WM_CTLCOLOREDIT:
        if ((HWND)l == input && editPaper) {
            SetTextColor((HDC)w, INK);
            SetBkMode((HDC)w, TRANSPARENT);
            SetBrushOrgEx((HDC)w, 0, 0, NULL);
            return (LRESULT)editPaper;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        HDC tmp = CreateCompatibleDC(dc);
        HBITMAP buf = CreateCompatibleBitmap(dc, vw, vh);
        if (tmp && buf) {
            HGDIOBJ old = SelectObject(tmp, buf);
            render(tmp);
            BitBlt(dc, 0, 0, vw, vh, tmp, 0, 0, SRCCOPY);
            SelectObject(tmp, old);
        } else
            render(dc);
        DeleteObject(buf);
        DeleteDC(tmp);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        if (dialog || selecting)
            return 0;
        if (edit_hit(p)) {
            mode = MOVETEXT;
            movingText = -1;
            origin = p;
            textStart = textAt;
            selecting = TRUE;
            SetCapture(h);
            return 0;
        }
        commit_text();
        int id = hit(p);
        hover = -1;
        if (id >= 0) {
            action(h, id);
            if (IsWindow(h))
                InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        origin = p;
        initial = area;
        mode = ready ? grip(p) : 0;
        if (!mode && ready && PtInRect(&area, p)) {
            movingText = text_hit(p);
            if (movingText >= 0) {
                mode = MOVETEXT;
                textStart = marks[movingText].a;
            } else if (tool == -1)
                mode = MOVEBOX;
            else if (count == 128) {
                MessageBeep(MB_ICONWARNING);
                return 0;
            } else if (tool == TEXTTOOL) {
                textAt =
                    (POINT){clamp(p.x, area.left, area.right - 32), clamp(p.y, area.top, area.bottom - 23)};
                input = CreateWindow(L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 1, 1, h, NULL, instance,
                                     NULL);
                if (!input)
                    return 0;
                place_edit();
                ShowWindow(input, SW_SHOW);
                SendMessage(input, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
                SendMessage(input, WM_SETFONT, (WPARAM)font, TRUE);
                SendMessage(input, EM_SETLIMITTEXT, 255, 0);
                originalEdit = (WNDPROC)SetWindowLongPtr(input, GWLP_WNDPROC, (LONG_PTR)text_proc);
                SetFocus(input);
                return 0;
            } else {
                mode = DRAW;
                Mark *m = &marks[count++];
                m->kind = tool;
                m->a = m->b = m->path[0] = p;
                m->n = 1;
            }
        } else if (!mode) {
            mode = NEW;
            ready = FALSE;
            tool = -1;
            count = 0;
            area = between(p, p);
        }
        selecting = TRUE;
        SetCapture(h);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (selecting) {
            drag_to(p);
            InvalidateRect(h, NULL, FALSE);
        } else if (ready) {
            int id = hit(p);
            if (id != hover) {
                hover = id;
                InvalidateRect(h, NULL, FALSE);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (selecting) {
            drag_to(p);
            selecting = FALSE;
            ReleaseCapture();
            ready = area.right - area.left >= 3 && area.bottom - area.top >= 3;
            if (ready)
                position_bar();
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) {
            DestroyWindow(h);
            return 0;
        }
        if (ready && !selecting && !dialog) {
            if (w == VK_RETURN || (w == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)))
                action(h, COPY_IMAGE);
            else if (w == 'S' && (GetKeyState(VK_CONTROL) & 0x8000))
                action(h, SAVE);
            else if (w == 'P')
                action(h, PIN);
            else if (w == 'O')
                action(h, OCR);
            else if (w == 'Z' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                action(h, UNDO);
                InvalidateRect(h, NULL, FALSE);
            }
        }
        return 0;
    case WM_CANCELMODE:
        if (!dialog)
            DestroyWindow(h);
        return 0;
    case WM_RBUTTONDOWN:
    case WM_DISPLAYCHANGE:
        DestroyWindow(h);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE && overlay == h && !dialog)
            PostMessage(h, WM_CLOSE, 0, 0);
        return 0;
    case WM_DESTROY:
        if (editPaper)
            DeleteObject(editPaper);
        editPaper = NULL;
        input = NULL;
        cleanup();
        return 0;
    }
    return DefWindowProc(h, msg, w, l);
}
