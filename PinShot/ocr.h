// Windows Runtime ABI, x64. All references are local to the worker thread.
#include <roapi.h>
#include <winstring.h>
static const GUID engineIID = {0x5bffa85a, 0x3384, 0x3540, {0x99, 0x40, 0x69, 0x91, 0x20, 0xd4, 0x28, 0xa8}};
static const GUID languageIID = {
    0x9b0252ac, 0x0c27, 0x44f8, {0xb7, 0x92, 0x97, 0x93, 0xfb, 0x66, 0xc6, 0x3e}};
static const GUID bufferIID = {0x71af914d, 0xc10f, 0x484b, {0xbc, 0x50, 0x14, 0xbc, 0x62, 0x3b, 0x3a, 0x27}};
static const GUID bytesIID = {0x905a0fef, 0xbc53, 0x11df, {0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const GUID bitmapIID = {0xdf0385db, 0x672f, 0x4a9d, {0x80, 0x6e, 0xc2, 0x44, 0x2f, 0x34, 0x3e, 0x86}};
static const GUID asyncIID = {0x36, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
#define METHOD(obj, slot, ...) ((HRESULT(WINAPI *)(void *, __VA_ARGS__))(*(void ***)(obj))[slot])
#define OUTPUT(obj, slot, dst) METHOD(obj, slot, void **)(obj, &dst)
#define QUERY(obj, iid, dst) METHOD(obj, 0, const GUID *, void **)(obj, &iid, &dst)
#define CHECK(call)                                                                                          \
    do {                                                                                                     \
        hr = (call);                                                                                         \
        if (FAILED(hr))                                                                                      \
            goto done;                                                                                       \
    } while (0)
static void drop(void *obj) {
    if (obj)
        ((ULONG(WINAPI *)(void *))(*(void ***)obj)[2])(obj);
}
static HRESULT factory(PCWSTR name, const GUID *iid, void **out) {
    HSTRING id = NULL;
    HRESULT hr = WindowsCreateString(name, lstrlenW(name), &id);
    if (SUCCEEDED(hr))
        hr = RoGetActivationFactory(id, iid, out);
    WindowsDeleteString(id);
    return hr;
}
static HWND reader, editor, statusLabel, copyButton;
static BOOL reading;
static HBITMAP sourceImage;
static HWND retryButton, rawButton;
static WCHAR *otherText;
static BOOL rawShown;
static void run_ocr(BOOL code);
#define OCR_DONE (WM_APP + 12)
typedef struct {
    HBITMAP image;
    WCHAR *text, *raw;
    PCWSTR message;
    BOOL code;
} Job;
static BOOL append_line(WCHAR **text, size_t *length, PCWSTR s, UINT32 len) {
    WCHAR *next = realloc(*text, ((*length) + len + 3) * sizeof(WCHAR));
    if (!next) {
        return FALSE;
    }
    *text = next;
    if ((*length)) {
        next[(*length)++] = 13;
        next[(*length)++] = 10;
    }
    memcpy(next + (*length), s, len * sizeof(WCHAR));
    (*length) += len;
    next[(*length)] = 0;
    return TRUE;
}
#include "layout.h"
// Match the engine's words to the returned line. If alignment fails preserve the line verbatim.
static WCHAR *recover_spaces(void *line, PCWSTR raw, UINT32 length, const BYTE *data, int width, int height) {
    void *words = NULL, *word = NULL;
    HSTRING str = NULL;
    UINT32 n = 0, pos = 0, out = 0;
    HRESULT hr = S_OK;
    WordBox prev = {0};
    WCHAR *text = calloc(length + 1, sizeof(WCHAR));
    if (!text)
        return NULL;
    CHECK(OUTPUT(line, 6, words));
    CHECK(METHOD(words, 7, UINT32 *)(words, &n));
    for (UINT32 i = 0; i < n; i++) {
        WordBox box = {0};
        CHECK(METHOD(words, 6, UINT32, void **)(words, i, &word));
        CHECK(METHOD(word, 6, WordBox *)(word, &box));
        CHECK(METHOD(word, 7, HSTRING *)(word, &str));
        UINT32 len;
        PCWSTR value = WindowsGetStringRawBuffer(str, &len);
        UINT32 from = pos;
        while (pos < length && raw[pos] == ' ')
            pos++;
        if (!len || len > length - pos || memcmp(raw + pos, value, len * sizeof(WCHAR)) != 0) {
            hr = E_FAIL;
            goto done;
        }
        if (pos == from + 1 && out) {
            WCHAR join = separator(text[out - 1], value[0], prev, box, data, width, height);
            if (join)
                text[out++] = join;
        } else
            while (from < pos)
                text[out++] = raw[from++];
        memcpy(text + out, value, len * sizeof(WCHAR));
        pos += len;
        out += len;
        prev = box;
        WindowsDeleteString(str);
        str = NULL;
        drop(word);
        word = NULL;
    }
done:
    WindowsDeleteString(str);
    drop(word);
    drop(words);
    if (FAILED(hr) || pos != length) {
        free(text);
        return NULL;
    }
    return text;
}
static DWORD WINAPI recognize(void *param) {
    Job *job = param;
    void *ocr = NULL, *langFactory = NULL, *lang = NULL, *engine = NULL, *buffers = NULL, *buf = NULL,
         *bytes = NULL, *bitmaps = NULL, *image = NULL, *op = NULL, *info = NULL, *result = NULL,
         *lines = NULL, *line = NULL;
    HSTRING tag = NULL, str = NULL;
    UINT32 count = 0, limit = 0, state = 0;
    size_t used = 0, rawLen = 0;
    BYTE *data = NULL;
    BOOL chinese = FALSE;
    BITMAP bm;
    GetObject(job->image, sizeof bm, &bm);
    int width = bm.bmWidth, height = bm.bmHeight;
    UINT32 size = width * height * 4u;
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    BOOL initialized = SUCCEEDED(hr);
    job->message = L"无法启动 Windows OCR，请检查系统版本和语言组件。";
    if (!initialized)
        goto done;
    CHECK(factory(L"Windows.Media.Ocr.OcrEngine", &engineIID, &ocr));
    CHECK(METHOD(ocr, 6, UINT32 *)(ocr, &limit));
    if ((UINT32)width > limit || (UINT32)height > limit) {
        job->message = L"选区超过系统识别上限，请分块截图。";
        goto done;
    }
    PCWSTR tags[] = {L"zh-Hans-CN", L"zh-Hant-TW", L"en-US", L"en-GB"};
    job->message = L"未找到中英文 OCR，请联系 IT 检查 Windows 语言组件。";
    CHECK(factory(L"Windows.Globalization.Language", &languageIID, &langFactory));
    if (job->code)
        job->message = L"未找到英文 OCR 组件，原结果已保留。";
    for (int i = job->code ? 2 : 0; i < 4 && !engine; i++) {
        CHECK(WindowsCreateString(tags[i], lstrlenW(tags[i]), &tag));
        CHECK(METHOD(langFactory, 6, HSTRING, void **)(langFactory, tag, &lang));
        hr = METHOD(ocr, 9, void *, void **)(ocr, lang, &engine);
        chinese = i < 2;
        WindowsDeleteString(tag);
        tag = NULL;
        drop(lang);
        lang = NULL;
    }
    if (!engine)
        goto done;
    job->message = L"识别失败，请缩小选区后重试，或检查系统 OCR 组件。";
    CHECK(factory(L"Windows.Storage.Streams.Buffer", &bufferIID, &buffers));
    CHECK(METHOD(buffers, 6, UINT32, void **)(buffers, size, &buf));
    CHECK(METHOD(buf, 8, UINT32)(buf, size));
    CHECK(QUERY(buf, bytesIID, bytes));
    CHECK(METHOD(bytes, 3, BYTE **)(bytes, &data));
    BITMAPINFO bi = {0};
    bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    HDC dc = GetDC(NULL);
    int rows = GetDIBits(dc, job->image, 0, height, data, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, dc);
    if (rows != height)
        goto done;
    prepare_pixels(data, width, height);
    CHECK(factory(L"Windows.Graphics.Imaging.SoftwareBitmap", &bitmapIID, &bitmaps));
    // BitmapPixelFormat.Bgra8, BitmapAlphaMode.Ignore
    CHECK(
        METHOD(bitmaps, 10, void *, int, int, int, int, void **)(bitmaps, buf, 87, width, height, 2, &image));
    CHECK(METHOD(engine, 6, void *, void **)(engine, image, &op));
    CHECK(QUERY(op, asyncIID, info));
    for (int i = 0; i < 1500; i++) {
        CHECK(METHOD(info, 7, UINT32 *)(info, &state));
        if (state)
            break;
        Sleep(20);
    }
    if (state != 1) {
        if (!state)
            ((HRESULT(WINAPI *)(void *))(*(void ***)info)[9])(info);
        goto done;
    }
    CHECK(OUTPUT(op, 8, result));
    CHECK(OUTPUT(result, 6, lines));
    CHECK(METHOD(lines, 7, UINT32 *)(lines, &count));
    for (UINT32 i = 0; i < count; i++) {
        CHECK(METHOD(lines, 6, UINT32, void **)(lines, i, &line));
        CHECK(METHOD(line, 7, HSTRING *)(line, &str));
        UINT32 len;
        PCWSTR s = WindowsGetStringRawBuffer(str, &len);
        if (!append_line(&job->raw, &rawLen, s, len)) {
            hr = E_OUTOFMEMORY;
            goto done;
        }
        WCHAR *adjusted = recover_spaces(line, s, len, data, width, height);
        BOOL added = append_line(&job->text, &used, adjusted ? adjusted : s,
                                 adjusted ? (UINT32)lstrlenW(adjusted) : len);
        free(adjusted);
        if (!added) {
            hr = E_OUTOFMEMORY;
            goto done;
        }
        WindowsDeleteString(str);
        str = NULL;
        drop(line);
        line = NULL;
    }
    job->message = used ? (job->code ? L"英文 / 代码 · 请核对下划线、井号及标点"
                           : chinese ? L"混合识别 · 已调整字距，请核对空格、下划线及 1 / I"
                                     : L"中文组件不可用 · 当前仅识别英文和数字")
                        : (chinese ? L"未识别到文字，请放大原文后重新框选。"
                                   : L"未识别到文字，请检查中文 OCR 语言组件。");
done:
    if (FAILED(hr) || !used) {
        free(job->text);
        job->text = NULL;
    }
    WindowsDeleteString(str);
    WindowsDeleteString(tag);
    drop(line);
    drop(lines);
    drop(result);
    drop(info);
    drop(op);
    drop(image);
    drop(bitmaps);
    drop(bytes);
    drop(buf);
    drop(buffers);
    drop(engine);
    drop(lang);
    drop(langFactory);
    drop(ocr);
    if (initialized)
        RoUninitialize();

    if (!PostMessage(mainwin, OCR_DONE, 0, (LPARAM)job)) {
        free(job->raw);
        free(job->text);
        free(job);
    }
    return 0;
}
static LRESULT CALLBACK reader_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        statusLabel = CreateWindow(L"STATIC", L"正在本机识别文字…", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, h,
                                   NULL, instance, NULL);
        editor =
            CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", L"",
                           WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
                           0, 0, 0, 0, h, NULL, instance, NULL);
        copyButton = CreateWindow(L"BUTTON", L"复制全部", WS_CHILD | WS_VISIBLE | WS_DISABLED, 0, 0, 0, 0, h,
                                  (HMENU)10, instance, NULL);
        retryButton = CreateWindow(L"BUTTON", L"英文 / 代码", WS_CHILD | WS_VISIBLE | WS_DISABLED, 0, 0, 0, 0,
                                   h, (HMENU)11, instance, NULL);
        rawButton = CreateWindow(L"BUTTON", L"对照原文", WS_CHILD | WS_VISIBLE | WS_DISABLED, 0, 0, 0, 0, h,
                                 (HMENU)12, instance, NULL);
        SendMessage(rawButton, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessage(retryButton, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessage(editor, EM_SETLIMITTEXT, 4000000, 0);
        SendMessage(editor, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessage(statusLabel, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessage(copyButton, WM_SETFONT, (WPARAM)font, TRUE);
        return 0;
    case WM_SIZE: {
        int x = LOWORD(l), y = HIWORD(l);
        MoveWindow(statusLabel, 14, 12, x - 28, 46, TRUE);
        MoveWindow(editor, 14, 58, x - 28, y - 116, TRUE);
        MoveWindow(retryButton, 14, y - 48, 128, 36, TRUE);
        MoveWindow(rawButton, 150, y - 48, 110, 36, TRUE);
        MoveWindow(copyButton, x - 140, y - 48, 126, 36, TRUE);
        return 0;
    }
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){450, 240};
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == 12 && !reading && otherText) {
            int size = GetWindowTextLength(editor) + 1;
            WCHAR *current = calloc(size, sizeof(WCHAR));
            if (!current)
                return 0;
            GetWindowText(editor, current, size);
            SetWindowText(editor, otherText);
            free(otherText);
            otherText = current;
            rawShown = !rawShown;
            SetWindowText(rawButton, rawShown ? L"返回调整版" : L"原始 OCR");
            SetWindowText(statusLabel, rawShown ? L"原始 OCR · 未调整空格和下划线"
                                                : L"已按字距和笔画调整 · 请核对代码符号");
            SendMessage(editor, EM_SETMODIFY, TRUE, 0);
            return 0;
        }
        if (LOWORD(w) == 11 && !reading) {
            if (SendMessage(editor, EM_GETMODIFY, 0, 0) &&
                MessageBox(h, L"重新识别将替换已编辑的文字，继续吗？", L"PinShot",
                           MB_YESNO | MB_DEFBUTTON2) != IDYES)
                return 0;
            run_ocr(TRUE);
            return 0;
        }
        if (LOWORD(w) == 10) {
            int n = GetWindowTextLength(editor);
            if (!n)
                return 0;
            HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (n + 1) * sizeof(WCHAR));
            WCHAR *p = GlobalLock(mem);
            BOOL ok = FALSE;
            if (p) {
                GetWindowText(editor, p, n + 1);
                GlobalUnlock(mem);
                if (OpenClipboard(h)) {
                    ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem);
                    CloseClipboard();
                }
            }
            if (!ok)
                GlobalFree(mem);
            SetWindowText(statusLabel, ok ? L"已复制，可按 Ctrl+V 粘贴。" : L"剪贴板正忙，请重试。");
        }
        return 0;
    case WM_DESTROY:
        free(otherText);
        otherText = NULL;
        reader = NULL;
        if (!reading) {
            DeleteObject(sourceImage);
            sourceImage = NULL;
        }
        return 0;
    }
    return DefWindowProc(h, m, w, l);
}
static void start_ocr(HBITMAP image) {
    if (reading || reader) {
        DeleteObject(image);
        if (reader) {
            ShowWindow(reader, SW_RESTORE);
            SetForegroundWindow(reader);
        } else
            show_error(L"上一次识别还未结束，请稍后重试。");
        return;
    }
    reader = CreateWindowEx(WS_EX_TOPMOST, L"PS_Reader", L"PinShot   ·   提取文字",
                            WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, 620, 430, NULL,
                            NULL, instance, NULL);
    if (!reader) {
        DeleteObject(image);
        show_error(L"无法启动识别窗口。");
        return;
    }
    sourceImage = image;
    BITMAP bm;
    if (GetObject(image, sizeof bm, &bm) && bm.bmWidth <= 2000 && bm.bmHeight <= 2000) {
        HDC screen = GetDC(NULL), src = CreateCompatibleDC(screen), dst = CreateCompatibleDC(screen);
        int width = bm.bmWidth, height = bm.bmHeight;
        int scale = width <= 1300 && height <= 1000 ? 3 : 2;
        // Leave a margin around tightly cropped punctuation without altering the saved screenshot.
        int border = 24;
        HBITMAP enlarged =
            CreateCompatibleBitmap(screen, scale * width + 2 * border, scale * height + 2 * border);
        HGDIOBJ a = SelectObject(src, image), b = SelectObject(dst, enlarged);
        SetStretchBltMode(dst, HALFTONE);
        SetBrushOrgEx(dst, 0, 0, NULL);
        BOOL ok =
            a && b &&
            StretchBlt(dst, 0, 0, scale * width + 2 * border, scale * height + 2 * border, src, 0, 0, 1, 1,
                       SRCCOPY) &&
            StretchBlt(dst, border, border, scale * width, scale * height, src, 0, 0, width, height, SRCCOPY);
        SelectObject(src, a);
        SelectObject(dst, b);
        DeleteDC(src);
        DeleteDC(dst);
        ReleaseDC(NULL, screen);
        if (ok) {
            DeleteObject(image);
            sourceImage = enlarged;
        } else
            DeleteObject(enlarged);
    }
    run_ocr(FALSE);
}
static void run_ocr(BOOL code) {
    Job *job = calloc(1, sizeof(Job));
    if (job) {
        job->image = sourceImage;
        job->code = code;
        reading = TRUE;
        SetWindowText(statusLabel, L"正在本机识别文字…");
        EnableWindow(rawButton, FALSE);
        EnableWindow(retryButton, FALSE);
        EnableWindow(copyButton, FALSE);
        SendMessage(editor, EM_SETREADONLY, TRUE, 0);
        HANDLE t = CreateThread(NULL, 0, recognize, job, 0, NULL);
        if (t) {
            CloseHandle(t);
            return;
        }
        reading = FALSE;
    }
    free(job);
    DestroyWindow(reader);
    show_error(L"无法启动识别线程。");
}
static void deliver(Job *job) {
    reading = FALSE;
    if (reader) {
        EnableWindow(retryButton, TRUE);
        SendMessage(editor, EM_SETREADONLY, FALSE, 0);
        SetWindowText(statusLabel, job->message);
        if (job->text) {
            free(otherText);
            otherText = job->raw;
            job->raw = NULL;
            rawShown = FALSE;
            SetWindowText(rawButton, L"原始 OCR");
            SetWindowText(editor, job->text);
            SendMessage(editor, EM_SETMODIFY, FALSE, 0);
            SetFocus(editor);
        }
        EnableWindow(rawButton, otherText != NULL);
        EnableWindow(copyButton, GetWindowTextLength(editor) > 0);
    } else {
        DeleteObject(sourceImage);
        sourceImage = NULL;
    }
    free(job->raw);
    free(job->text);
    free(job);
}
