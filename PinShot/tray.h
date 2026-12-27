#define TRAY_EVENT (WM_APP + 16)
#define SHOW_SETTINGS (WM_APP + 17)
#define DEFAULT_KEY MAKEWORD('S', HOTKEYF_CONTROL | HOTKEYF_ALT)
static NOTIFYICONDATA icon;
static UINT shellRestart;
static HWND keyBox;
static WORD activeKey;
static int keyId = 1;
static const WCHAR prefPath[] = L"Software\\PinShot";
static const WCHAR runPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR startupValue[] = L"PinShot";
static BOOL auto_enabled(void) {
    DWORD bytes = 0;
    return RegGetValue(HKEY_CURRENT_USER, runPath, startupValue, RRF_RT_REG_SZ, NULL, NULL, &bytes) ==
           ERROR_SUCCESS;
}
static void toggle_startup(void) {
    LSTATUS result;
    if (auto_enabled()) {
        result = RegDeleteKeyValue(HKEY_CURRENT_USER, runPath, startupValue);
    } else {
        WCHAR path[MAX_PATH], cmd[MAX_PATH + 2];
        DWORD n = GetModuleFileName(NULL, path, MAX_PATH);
        if (!n || n + 2 >= MAX_PATH) {
            show_error(L"程序路径过长，不能设置开机启动。");
            return;
        }
        swprintf(cmd, MAX_PATH + 2, L"\"%ls\"", path);
        result = RegSetKeyValue(HKEY_CURRENT_USER, runPath, startupValue, REG_SZ, cmd,
                                (lstrlen(cmd) + 1) * sizeof(WCHAR));
    }
    if (result != ERROR_SUCCESS)
        show_error(L"无法更改开机自启动，请检查当前用户的系统设置。");
}
static void install_icon(void) {
    if (Shell_NotifyIcon(NIM_ADD, &icon) || Shell_NotifyIcon(NIM_MODIFY, &icon)) {
        KillTimer(mainwin, 2);
    } else
        SetTimer(mainwin, 2, 2500, NULL);
}
static BOOL bind_key(WORD key) {
    if (!LOBYTE(key))
        return FALSE;
    if (registered && activeKey == key)
        return TRUE;
    BYTE flags = HIBYTE(key);
    UINT mods = MOD_NOREPEAT;
    if (flags & HOTKEYF_CONTROL)
        mods |= MOD_CONTROL;
    if (flags & HOTKEYF_SHIFT)
        mods |= MOD_SHIFT;
    if (flags & HOTKEYF_ALT)
        mods |= MOD_ALT;
    int next = registered ? 3 - keyId : keyId;
    if (!RegisterHotKey(mainwin, next, mods, LOBYTE(key)))
        return FALSE;
    if (registered)
        UnregisterHotKey(mainwin, keyId);
    keyId = next;
    registered = TRUE;
    activeKey = key;
    return TRUE;
}
static void settings(void) {
    SendMessage(keyBox, HKM_SETHOTKEY, activeKey, 0);
    ShowWindow(mainwin, SW_SHOWNORMAL);
    SetForegroundWindow(mainwin);
    SetFocus(keyBox);
}
static void tray_menu(void) {
    POINT pt;
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    AppendMenu(menu, MF_STRING, 1, L"开始截图");
    AppendMenu(menu, MF_STRING, 2, L"3 秒后截图");
    AppendMenu(menu, MF_SEPARATOR, 0, NULL);
    AppendMenu(menu, MF_STRING, 3, registered ? L"设置截图快捷键…" : L"设置截图快捷键…（当前不可用）");
    AppendMenu(menu, MF_STRING | (auto_enabled() ? MF_CHECKED : MF_UNCHECKED), 4, L"开机自启动");
    AppendMenu(menu, MF_SEPARATOR, 0, NULL);
    AppendMenu(menu, MF_STRING, 5, L"退出 PinShot");
    SetForegroundWindow(mainwin);
    UINT choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x,
                                 pt.y, 0, mainwin, NULL);
    DestroyMenu(menu);
    PostMessage(mainwin, WM_NULL, 0, 0);
    if (choice)
        PostMessage(mainwin, WM_COMMAND, choice, 0);
}
static void schedule_capture(UINT delay) {
    if (overlay || pending)
        return;
    if (IsWindowVisible(mainwin)) {
        ShowWindow(mainwin, SW_HIDE);
        delay = max(delay, 120);
    }
    if (!delay) {
        capture();
        return;
    }
    pending = SetTimer(mainwin, 1, delay, NULL) != 0;
    if (!pending)
        show_error(L"无法启动截图。");
}
static HWND widget(PCWSTR type, PCWSTR title, int id, int x, int y, int width, int height, DWORD extra) {
    HWND win = CreateWindow(type, title, WS_CHILD | WS_VISIBLE | extra, x, y, width, height, mainwin,
                            (HMENU)(INT_PTR)id, instance, NULL);
    SendMessage(win, WM_SETFONT, (WPARAM)font, TRUE);
    return win;
}
static LRESULT CALLBACK main_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (shellRestart && m == shellRestart) {
        install_icon();
        return 0;
    }
    switch (m) {
    case WM_CREATE: {
        mainwin = h;
        font = CreateFont(-17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                          L"Microsoft YaHei UI");
        widget(L"STATIC", L"点击输入框，按下新的截图组合键", 0, 18, 18, 354, 25, 0);
        keyBox = widget(HOTKEY_CLASS, L"", 10, 18, 50, 354, 34, WS_TABSTOP);
        widget(L"BUTTON", L"恢复默认", 11, 18, 103, 110, 36, WS_TABSTOP);
        widget(L"BUTTON", L"取消", 12, 162, 103, 94, 36, WS_TABSTOP);
        widget(L"BUTTON", L"保存", 13, 266, 103, 106, 36, WS_TABSTOP | BS_DEFPUSHBUTTON);
        DWORD value = 0, size = sizeof value;
        if (RegGetValue(HKEY_CURRENT_USER, prefPath, L"HotKey", RRF_RT_REG_DWORD, NULL, &value, &size) !=
                ERROR_SUCCESS ||
            !LOBYTE(value))
            value = DEFAULT_KEY;
        activeKey = (WORD)value;
        bind_key(activeKey);
        shellRestart = RegisterWindowMessage(L"TaskbarCreated");
        icon.cbSize = sizeof icon;
        icon.hWnd = h;
        icon.uID = 1;
        icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        icon.uCallbackMessage = TRAY_EVENT;
        icon.hIcon =
            (HICON)LoadImage(instance, MAKEINTRESOURCE(101), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                             GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
        if (!icon.hIcon)
            icon.hIcon = LoadIcon(NULL, IDI_APPLICATION);
        lstrcpy(icon.szTip, L"PinShot 2.4.0  ·  左键截图，右键设置或退出");
        install_icon();
        if (!registered)
            PostMessage(h, SHOW_SETTINGS, 1, 0);
        return 0;
    }
    case SHOW_SETTINGS:
        if (!overlay) {
            settings();
            if (w)
                MessageBox(h, L"截图快捷键被占用或不可用，请更换组合键。仍可单击托盘图标截图。", L"PinShot",
                           MB_ICONWARNING);
        }
        return 0;
    case TRAY_EVENT:
        if (l == WM_LBUTTONUP)
            schedule_capture(180);
        else if (l == WM_RBUTTONUP)
            tray_menu();
        return 0;
    case OCR_DONE:
        deliver((Job *)l);
        return 0;
    case WM_HOTKEY:
        if (registered && w == (WPARAM)keyId && !IsWindowVisible(h))
            schedule_capture(0);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case 1:
            schedule_capture(180);
            break;
        case 2:
            schedule_capture(3000);
            break;
        case 3:
            settings();
            break;
        case 4:
            toggle_startup();
            break;
        case 5:
            if ((!pins && !reader) || MessageBox(h, L"退出将关闭所有贴图和识字窗口。确定退出？", L"PinShot",
                                                 MB_YESNO | MB_DEFBUTTON2 | MB_TOPMOST) == IDYES)
                DestroyWindow(h);
            break;
        case 11:
            SendMessage(keyBox, HKM_SETHOTKEY, DEFAULT_KEY, 0);
            SetFocus(keyBox);
            break;
        case 12:
            ShowWindow(h, SW_HIDE);
            break;
        case 13: {
            WORD key = (WORD)SendMessage(keyBox, HKM_GETHOTKEY, 0, 0);
            if (!(HIBYTE(key) & (HOTKEYF_CONTROL | HOTKEYF_SHIFT | HOTKEYF_ALT)) || !LOBYTE(key)) {
                MessageBox(h, L"请选择包含 Ctrl、Alt 或 Shift 的组合键。", L"PinShot", MB_ICONINFORMATION);
                break;
            }
            if (!bind_key(key)) {
                MessageBox(h, L"该快捷键已被占用或不可用，请换一个。原设置未更改。", L"PinShot",
                           MB_ICONWARNING);
                break;
            }
            DWORD value = key;
            if (RegSetKeyValue(HKEY_CURRENT_USER, prefPath, L"HotKey", REG_DWORD, &value, sizeof value) !=
                ERROR_SUCCESS)
                MessageBox(h, L"快捷键已生效，但无法保存到下次启动。", L"PinShot", MB_ICONWARNING);
            ShowWindow(h, SW_HIDE);
            break;
        }
        }
        return 0;
    case WM_TIMER:
        if (w == 2)
            install_icon();
        else if (w == 1 && pending) {
            KillTimer(h, 1);
            pending = FALSE;
            if (!overlay)
                capture();
        }
        return 0;
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        return 0;
    case WM_DESTROY:
        Shell_NotifyIcon(NIM_DELETE, &icon);
        DestroyIcon(icon.hIcon);
        if (registered)
            UnregisterHotKey(h, keyId);
        DeleteObject(font);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h, m, w, l);
}
