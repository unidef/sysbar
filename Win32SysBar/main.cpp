#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib, "Shell32.lib")

namespace
{
    constexpr int kBarWidth = 360;
    constexpr UINT_PTR kRefreshTimerId = 1;
    constexpr UINT kRefreshMs = 2000;
    constexpr int kHeaderHeight = 42;
    constexpr int kMargin = 8;
    constexpr int kGridGap = 8;
    constexpr int kButtonBaseId = 2000;
    constexpr int kDefaultGridRows = 6;
    constexpr int kDefaultGridCols = 2;
    constexpr int kMinGridRows = 1;
    constexpr int kMaxGridRows = 20;
    constexpr int kMinGridCols = 1;
    constexpr int kMaxGridCols = 8;
    constexpr int kTargetButtonWidth = 170;
    constexpr int kTargetButtonHeight = 88;

    HWND g_mainWindow = nullptr;
    HICON g_bigIcon = nullptr;
    HICON g_smallIcon = nullptr;
    int g_gridRows = kDefaultGridRows;
    int g_gridCols = kDefaultGridCols;

    struct ProgramEntry
    {
        HWND window = nullptr;
        std::wstring title;
        std::wstring exeName;
        HICON icon = nullptr;
        HWND button = nullptr;
        int controlId = 0;
    };

    std::vector<ProgramEntry> g_programs;

    void RefreshPrograms(HWND hwnd);

    HICON CreateBarIcon(int size)
    {
        const int bytesPerPixel = 4;
        const int stride = size * bytesPerPixel;
        std::vector<unsigned char> pixels(static_cast<size_t>(stride) * static_cast<size_t>(size), 0);

        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const bool border = (x == 0 || y == 0 || x == size - 1 || y == size - 1);
                const int index = (y * stride) + (x * bytesPerPixel);

                unsigned char r = 15;
                unsigned char g = 20;
                unsigned char b = 34;
                unsigned char a = 255;

                if (border)
                {
                    r = 58;
                    g = 68;
                    b = 95;
                }

                if (x < (size / 3))
                {
                    r = 42;
                    g = 198;
                    b = 150;
                }

                if (x >= (size / 3) && x < (size / 3) + 2)
                {
                    r = 225;
                    g = 230;
                    b = 242;
                }

                pixels[index + 0] = b;
                pixels[index + 1] = g;
                pixels[index + 2] = r;
                pixels[index + 3] = a;
            }
        }

        HBITMAP colorBitmap = CreateBitmap(size, size, 1, 32, pixels.data());
        if (!colorBitmap)
        {
            return nullptr;
        }

        std::vector<unsigned char> mask(static_cast<size_t>((size + 7) / 8) * static_cast<size_t>(size), 0);
        HBITMAP maskBitmap = CreateBitmap(size, size, 1, 1, mask.data());
        if (!maskBitmap)
        {
            DeleteObject(colorBitmap);
            return nullptr;
        }

        ICONINFO iconInfo{};
        iconInfo.fIcon = TRUE;
        iconInfo.hbmColor = colorBitmap;
        iconInfo.hbmMask = maskBitmap;

        HICON icon = CreateIconIndirect(&iconInfo);

        DeleteObject(colorBitmap);
        DeleteObject(maskBitmap);

        return icon;
    }

    void PaintTexturedRect(HDC hdc, RECT const& rc, COLORREF base, COLORREF stripeA, COLORREF stripeB)
    {
        HBRUSH baseBrush = CreateSolidBrush(base);
        FillRect(hdc, &rc, baseBrush);
        DeleteObject(baseBrush);

        HPEN penA = CreatePen(PS_SOLID, 1, stripeA);
        HPEN penB = CreatePen(PS_SOLID, 1, stripeB);
        HGDIOBJ oldPen = SelectObject(hdc, penA);

        for (int y = rc.top; y < rc.bottom; y += 4)
        {
            SelectObject(hdc, ((y / 4) % 2 == 0) ? penA : penB);
            MoveToEx(hdc, rc.left, y, nullptr);
            LineTo(hdc, rc.right, y);
        }

        SelectObject(hdc, oldPen);
        DeleteObject(penA);
        DeleteObject(penB);
    }

    int ReadPositiveEnvVar(wchar_t const* name, int fallback)
    {
        wchar_t buffer[32]{};
        DWORD read = GetEnvironmentVariableW(name, buffer, static_cast<DWORD>(std::size(buffer)));
        if (read == 0 || read >= std::size(buffer))
        {
            return fallback;
        }

        int value = _wtoi(buffer);
        return (value > 0) ? value : fallback;
    }

    void LoadGridConfiguration()
    {
        g_gridRows = ReadPositiveEnvVar(L"SYSBAR_GRID_ROWS", kDefaultGridRows);
        g_gridCols = ReadPositiveEnvVar(L"SYSBAR_GRID_COLS", kDefaultGridCols);

        g_gridRows = min(kMaxGridRows, max(kMinGridRows, g_gridRows));
        g_gridCols = min(kMaxGridCols, max(kMinGridCols, g_gridCols));
    }

    void AutoAdjustGridForSize(HWND hwnd)
    {
        RECT client{};
        GetClientRect(hwnd, &client);

        int gridTop = kHeaderHeight + kMargin + 30;
        int availableWidth = (client.right - client.left) - (kMargin * 2);
        int availableHeight = (client.bottom - gridTop) - kMargin;
        if (availableWidth <= 0 || availableHeight <= 0)
        {
            return;
        }

        int oldRows = g_gridRows;
        int oldCols = g_gridCols;

        int autoCols = (availableWidth + kGridGap) / (kTargetButtonWidth + kGridGap);
        int autoRows = (availableHeight + kGridGap) / (kTargetButtonHeight + kGridGap);

        g_gridCols = min(kMaxGridCols, max(kMinGridCols, autoCols));
        g_gridRows = min(kMaxGridRows, max(kMinGridRows, autoRows));

        int visibleCount = max(1, static_cast<int>(g_programs.size()));
        while ((g_gridRows * g_gridCols) < visibleCount && (g_gridRows < kMaxGridRows || g_gridCols < kMaxGridCols))
        {
            if (g_gridCols < kMaxGridCols && (g_gridCols <= g_gridRows || g_gridRows == kMaxGridRows))
            {
                ++g_gridCols;
            }
            else if (g_gridRows < kMaxGridRows)
            {
                ++g_gridRows;
            }
            else
            {
                break;
            }
        }

        if (g_gridRows != oldRows || g_gridCols != oldCols)
        {
            RefreshPrograms(hwnd);
        }
    }

    std::wstring GetFileNameFromPath(std::wstring const& path)
    {
        const size_t pos = path.find_last_of(L"\\/");
        return (pos == std::wstring::npos) ? path : path.substr(pos + 1);
    }

    std::wstring GetProcessPath(DWORD pid)
    {
        std::wstring result;
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hProcess)
        {
            return result;
        }

        wchar_t buffer[MAX_PATH * 4]{};
        DWORD size = static_cast<DWORD>(std::size(buffer));
        if (QueryFullProcessImageNameW(hProcess, 0, buffer, &size))
        {
            result.assign(buffer, size);
        }

        CloseHandle(hProcess);
        return result;
    }

    HICON GetProgramIcon(std::wstring const& imagePath)
    {
        if (!imagePath.empty())
        {
            SHFILEINFOW sfi{};
            if (SHGetFileInfoW(imagePath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON))
            {
                return sfi.hIcon;
            }
        }

        if (g_smallIcon)
        {
            return CopyIcon(g_smallIcon);
        }

        return nullptr;
    }

    struct EnumContext
    {
        std::vector<ProgramEntry> items;
        std::set<DWORD> seenPids;
    };

    BOOL CALLBACK EnumWindowsForPrograms(HWND hwnd, LPARAM lParam)
    {
        auto* ctx = reinterpret_cast<EnumContext*>(lParam);
        if (!ctx)
        {
            return TRUE;
        }

        if (!IsWindowVisible(hwnd))
        {
            return TRUE;
        }

        if (hwnd == g_mainWindow)
        {
            return TRUE;
        }

        if (GetWindow(hwnd, GW_OWNER) != nullptr)
        {
            return TRUE;
        }

        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if ((exStyle & WS_EX_TOOLWINDOW) != 0)
        {
            return TRUE;
        }

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == 0 || ctx->seenPids.count(pid) != 0)
        {
            return TRUE;
        }

        ctx->seenPids.insert(pid);

        std::wstring imagePath = GetProcessPath(pid);
        std::wstring exeName = imagePath.empty() ? L"Unknown" : GetFileNameFromPath(imagePath);
        ProgramEntry entry;
        entry.window = hwnd;
        entry.title = exeName;
        entry.exeName = exeName;
        entry.icon = GetProgramIcon(imagePath);
        ctx->items.push_back(std::move(entry));

        return TRUE;
    }

    std::vector<ProgramEntry> GetRunningPrograms()
    {
        EnumContext ctx{};
        EnumWindows(EnumWindowsForPrograms, reinterpret_cast<LPARAM>(&ctx));

        std::sort(ctx.items.begin(), ctx.items.end(), [](ProgramEntry const& a, ProgramEntry const& b)
        {
            if (a.title == b.title)
            {
                return a.exeName < b.exeName;
            }
            return a.title < b.title;
        });

        return std::move(ctx.items);
    }

    void ClearPrograms()
    {
        for (auto& item : g_programs)
        {
            if (item.button)
            {
                DestroyWindow(item.button);
                item.button = nullptr;
            }

            if (item.icon)
            {
                DestroyIcon(item.icon);
                item.icon = nullptr;
            }
        }

        g_programs.clear();
    }

    void LayoutProgramButtons(HWND hwnd)
    {
        RECT client{};
        GetClientRect(hwnd, &client);

        int gridTop = kHeaderHeight + kMargin + 30;
        int availableWidth = (client.right - client.left) - (kMargin * 2);
        int availableHeight = (client.bottom - gridTop) - kMargin;

        if (availableWidth <= 0 || availableHeight <= 0)
        {
            return;
        }

        int cols = (g_gridCols > 0) ? g_gridCols : 1;
        int rows = (g_gridRows > 0) ? g_gridRows : 1;
        int cellWidth = (availableWidth - (kGridGap * (cols - 1))) / cols;
        int cellHeight = (availableHeight - (kGridGap * (rows - 1))) / rows;

        for (size_t i = 0; i < g_programs.size(); ++i)
        {
            if (!g_programs[i].button)
            {
                continue;
            }

            int row = static_cast<int>(i) / cols;
            int col = static_cast<int>(i) % cols;
            int x = kMargin + (col * (cellWidth + kGridGap));
            int y = gridTop + (row * (cellHeight + kGridGap));

            MoveWindow(g_programs[i].button, x, y, max(50, cellWidth), max(44, cellHeight), TRUE);
        }
    }

    void ActivateProgramWindow(HWND target)
    {
        if (!IsWindow(target))
        {
            return;
        }

        if (IsIconic(target))
        {
            ShowWindow(target, SW_RESTORE);
        }
        else
        {
            ShowWindow(target, SW_SHOW);
        }

        BringWindowToTop(target);
        SetForegroundWindow(target);
    }

    std::wstring BuildButtonCaption(ProgramEntry const& item)
    {
        return item.title + L"\n" + item.exeName;
    }

    void RefreshPrograms(HWND hwnd)
    {
        ClearPrograms();
        g_programs = GetRunningPrograms();

        int capacity = max(1, g_gridRows * g_gridCols);
        if (static_cast<int>(g_programs.size()) > capacity)
        {
            for (size_t i = static_cast<size_t>(capacity); i < g_programs.size(); ++i)
            {
                if (g_programs[i].icon)
                {
                    DestroyIcon(g_programs[i].icon);
                    g_programs[i].icon = nullptr;
                }
            }
            g_programs.resize(static_cast<size_t>(capacity));
        }

        for (size_t i = 0; i < g_programs.size(); ++i)
        {
            g_programs[i].controlId = kButtonBaseId + static_cast<int>(i);

            g_programs[i].button = CreateWindowExW(
                0,
                L"BUTTON",
                BuildButtonCaption(g_programs[i]).c_str(),
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                0,
                0,
                0,
                0,
                hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(g_programs[i].controlId)),
                GetModuleHandleW(nullptr),
                nullptr);
        }

        LayoutProgramButtons(hwnd);
        InvalidateRect(hwnd, nullptr, TRUE);
    }

    void LayoutControls(HWND hwnd)
    {
        AutoAdjustGridForSize(hwnd);

        LayoutProgramButtons(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
    {
        g_mainWindow = hwnd;
        LoadGridConfiguration();

        LayoutControls(hwnd);
        RefreshPrograms(hwnd);
        SetTimer(hwnd, kRefreshTimerId, kRefreshMs, nullptr);
        return 0;
    }
    case WM_SIZE:
        LayoutControls(hwnd);
        return 0;

    case WM_TIMER:
        if (wParam == kRefreshTimerId)
        {
            RefreshPrograms(hwnd);
        }
        return 0;

    case WM_DRAWITEM:
    {
        auto* di = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (!di || di->CtlType != ODT_BUTTON)
        {
            return FALSE;
        }

        int id = static_cast<int>(di->CtlID);
        if (id < kButtonBaseId)
        {
            return FALSE;
        }

        size_t index = static_cast<size_t>(id - kButtonBaseId);
        if (index >= g_programs.size())
        {
            return FALSE;
        }

        const bool selected = (di->itemState & ODS_SELECTED) != 0;
        COLORREF bg = selected ? RGB(35, 69, 92) : RGB(24, 43, 58);
        COLORREF stripeA = selected ? RGB(45, 82, 108) : RGB(31, 53, 71);
        COLORREF stripeB = selected ? RGB(39, 73, 98) : RGB(27, 47, 63);
        PaintTexturedRect(di->hDC, di->rcItem, bg, stripeA, stripeB);

        ProgramEntry const& item = g_programs[index];
        if (item.icon)
        {
            int iconY = di->rcItem.top + 8;
            DrawIconEx(di->hDC, di->rcItem.left + 10, iconY, item.icon, 20, 20, 0, nullptr, DI_NORMAL);
        }

        RECT textRect = di->rcItem;
        textRect.left += 38;
        textRect.right -= 8;
        textRect.top += 6;
        textRect.bottom -= 6;
        SetBkMode(di->hDC, TRANSPARENT);
        SetTextColor(di->hDC, RGB(232, 240, 248));
        std::wstring caption = BuildButtonCaption(item);
        DrawTextW(di->hDC, caption.c_str(), -1, &textRect, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);

        if ((di->itemState & ODS_FOCUS) != 0)
        {
            DrawFocusRect(di->hDC, &di->rcItem);
        }

        return TRUE;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
        {
            int id = LOWORD(wParam);

            if (id >= kButtonBaseId)
            {
                size_t index = static_cast<size_t>(id - kButtonBaseId);
                if (index < g_programs.size())
                {
                    ActivateProgramWindow(g_programs[index].window);
                    return 0;
                }
            }
        }
        break;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);

        RECT client{};
        GetClientRect(hwnd, &client);
        PaintTexturedRect(hdc, client, RGB(15, 21, 32), RGB(21, 29, 42), RGB(18, 25, 36));

        RECT header{ kMargin, kMargin, client.right - kMargin, kHeaderHeight };
        PaintTexturedRect(hdc, header, RGB(24, 54, 74), RGB(34, 68, 90), RGB(28, 61, 82));

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(234, 241, 252));
        RECT titleRect = header;
        titleRect.left += 10;
        std::wstring title = L"Running Programs  (" + std::to_wstring(g_gridRows) + L"x" + std::to_wstring(g_gridCols) + L")";
        DrawTextW(hdc, title.c_str(), -1, &titleRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, kRefreshTimerId);
        ClearPrograms();
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow)
{
    const wchar_t kClassName[] = L"Win32SysBarClass";

    g_bigIcon = CreateBarIcon(32);
    g_smallIcon = CreateBarIcon(16);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(static_cast<ULONG_PTR>(32512)));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kClassName;
    wc.hIcon = g_bigIcon;
    wc.hIconSm = g_smallIcon;

    if (!RegisterClassExW(&wc))
    {
        return 1;
    }

    const int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST,
        kClassName,
        L"System Bar - Running Programs",
        WS_OVERLAPPEDWINDOW,
        0,
        0,
        kBarWidth,
        screenHeight,
        nullptr,
        nullptr,
        hInstance,
        nullptr);

    if (!hwnd)
    {
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_bigIcon)
    {
        DestroyIcon(g_bigIcon);
        g_bigIcon = nullptr;
    }

    if (g_smallIcon)
    {
        DestroyIcon(g_smallIcon);
        g_smallIcon = nullptr;
    }

    return static_cast<int>(msg.wParam);
}
