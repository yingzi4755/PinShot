// Flat GDI+ entry points for the two built-in image encoders.
typedef struct {
    UINT32 version;
    void *debug;
    BOOL suppressThread, suppressCodecs;
} ImageStartup;
int WINAPI GdiplusStartup(ULONG_PTR *, const ImageStartup *, void *);
void WINAPI GdiplusShutdown(ULONG_PTR);
int WINAPI GdipCreateBitmapFromHBITMAP(HBITMAP, HPALETTE, void **);
int WINAPI GdipSaveImageToFile(void *, PCWSTR, const GUID *, const void *);
int WINAPI GdipDisposeImage(void *);

static BOOL encode_image(HBITMAP bitmap, PCWSTR path, BOOL jpeg) {
    static const GUID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
    static const GUID jpg = {0x557cf401, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
    ULONG_PTR token = 0;
    ImageStartup config = {1, NULL, FALSE, TRUE};
    if (GdiplusStartup(&token, &config, NULL))
        return FALSE;
    void *img = NULL;
    BOOL ok = FALSE;
    if (!GdipCreateBitmapFromHBITMAP(bitmap, NULL, &img)) {
        ok = GdipSaveImageToFile(img, path, jpeg ? &jpg : &png, NULL) == 0;
        GdipDisposeImage(img);
    }
    GdiplusShutdown(token);
    return ok;
}
static BOOL format_path(WCHAR *path, BOOL jpeg) {
    WCHAR *base = wcsrchr(path, L'\\');
    base = base ? base + 1 : path;
    WCHAR *ext = wcsrchr(base, L'.');
    if (ext && (!_wcsicmp(ext, L".jpg") || !_wcsicmp(ext, L".jpeg") || !_wcsicmp(ext, L".png")))
        *ext = 0;
    if (!*base || wcslen(path) > MAX_PATH - 5)
        return FALSE;
    wcscat(path, jpeg ? L".jpg" : L".png");
    return TRUE;
}
static BOOL save_image(HWND h, HBITMAP image) {
    SYSTEMTIME now;
    GetLocalTime(&now);
    WCHAR path[MAX_PATH];
    swprintf(path, MAX_PATH, L"PinShot_%04u%02u%02u_%02u%02u%02u", now.wYear, now.wMonth, now.wDay, now.wHour,
             now.wMinute, now.wSecond);
    OPENFILENAME of = {0};
    of.lStructSize = sizeof of;
    of.hwndOwner = h;
    of.lpstrFile = path;
    of.nMaxFile = MAX_PATH;
    of.lpstrFilter = L"PNG 图片 (*.png)\0*.png\0JPEG 图片 (*.jpg)\0*.jpg;*.jpeg\0";
    of.nFilterIndex = 1;
    of.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileName(&of))
        return FALSE;
    BOOL jpeg = of.nFilterIndex == 2;
    if (!format_path(path, jpeg)) {
        MessageBox(h, L"文件名无效或路径过长，请选择较短的路径。", L"PinShot", MB_ICONWARNING);
        return FALSE;
    }
    DWORD attrs = GetFileAttributes(path);
    if (attrs != INVALID_FILE_ATTRIBUTES) {
        WCHAR prompt[MAX_PATH + 60];
        swprintf(prompt, MAX_PATH + 60, L"以下文件已存在，确定替换？\n%ls", path);
        if (MessageBox(h, prompt, L"PinShot", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
            return FALSE;
    }
    // Encode into a sibling file first so a failed export leaves the previous file intact.
    WCHAR dir[MAX_PATH], tmp[MAX_PATH];
    lstrcpy(dir, path);
    WCHAR *end = wcsrchr(dir, L'\\');
    if (end)
        end[1] = 0;
    if (end && GetTempFileName(dir, L"PS", 0, tmp)) {
        if (encode_image(image, tmp, jpeg) &&
            MoveFileEx(tmp, path, attrs == INVALID_FILE_ATTRIBUTES ? 0 : MOVEFILE_REPLACE_EXISTING))
            return TRUE;
        DeleteFile(tmp);
    }
    MessageBox(h, L"未保存图片，请检查文件夹权限和可用空间。", L"PinShot", MB_ICONWARNING);
    return FALSE;
}
