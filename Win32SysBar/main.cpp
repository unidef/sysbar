#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winver.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <commdlg.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "Version.lib")
#pragma comment(lib, "D3d11.lib")
#pragma comment(lib, "Dxgi.lib")
#pragma comment(lib, "D2d1.lib")
#pragma comment(lib, "Dwrite.lib")
#pragma comment(lib, "Comdlg32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Winmm.lib")
#pragma comment(lib, "Windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace
{
    constexpr UINT_PTR kRefreshTimerId = 1;
    constexpr UINT_PTR kAnimationTimerId = 2;
    constexpr UINT_PTR kStatsTimerId = 3;
    constexpr UINT_PTR kLoadingTimerId = 4;
    constexpr UINT kRefreshMs = 2000;
    constexpr UINT kAnimationMs = 16;
    constexpr UINT kStatsMs = 1000;
    constexpr UINT kLoadingMs = 180;
    constexpr int kHeaderHeight = 42;
    constexpr int kFooterHeight = 34;
    constexpr int kMargin = 8;
    constexpr int kGridGap = 8;
    constexpr int kDefaultGridRows = 3;
    constexpr int kDefaultGridCols = 4;
    constexpr int kMinGridRows = 1;
    constexpr int kMaxGridRows = 20;
    constexpr int kMinGridCols = 1;
    constexpr int kMaxGridCols = 8;
    constexpr int kTargetTileSize = 88;
    constexpr int kMinTileSize = 72;
    constexpr int kCloseButtonSize = 18;
    constexpr int kStartButtonWidth = 76;
    constexpr int kStartMenuWidth = 210;
    constexpr int kProgramsSubmenuWidth = 280;
    constexpr int kProgramScrollbarWidth = 10;
    constexpr int kProgramScrollbarThumbMinHeight = 24;
    constexpr int kStartMenuMaxHeight = 430;
    constexpr int kStartMenuItemHeight = 24;
    constexpr int kTitlebarMenuButtonWidth = 24;
    constexpr int kTitlebarMenuButtonHeight = 20;
    constexpr int kDefaultIconSize = 32;
    constexpr int kMinIconSize = 16;
    constexpr int kMaxIconSize = 128;
    constexpr UINT kMenuToggleIconOnly = 1001;
    constexpr UINT kMenuResetIcons = 1002;
    constexpr UINT kMenuResetColors = 1003;
    constexpr UINT kMenuIconSizeBase = 2000;
    constexpr UINT kMenuColorBase = 3000;
    constexpr UINT kMenuColorBackground = kMenuColorBase + 1;
    constexpr UINT kMenuColorHeader = kMenuColorBase + 2;
    constexpr UINT kMenuColorTile = kMenuColorBase + 3;
    constexpr UINT kMenuColorSelectedTile = kMenuColorBase + 4;
    constexpr UINT kMenuColorBorder = kMenuColorBase + 5;
    constexpr UINT kMenuColorText = kMenuColorBase + 6;
    constexpr UINT kMenuColorSecondaryText = kMenuColorBase + 7;
    constexpr UINT kMenuColorTexture = kMenuColorBase + 8;
    constexpr UINT kMenuColorTextureAccent = kMenuColorBase + 9;
    constexpr UINT kMenuThemeBase = 4000;
    constexpr UINT kMenuThemeClassic = kMenuThemeBase + 1;
    constexpr UINT kMenuThemeMidnight = kMenuThemeBase + 2;
    constexpr UINT kMenuThemeForest = kMenuThemeBase + 3;
    constexpr UINT kMenuThemeSunset = kMenuThemeBase + 4;
    constexpr UINT kMenuThemeOcean = kMenuThemeBase + 5;

    enum class TexturePattern
    {
        Stripes,
        Grid,
        Dots,
    };

    struct StyleConfig
    {
        COLORREF backgroundColor = RGB(15, 21, 32);
        COLORREF headerColor = RGB(24, 54, 74);
        COLORREF tileColor = RGB(24, 43, 58);
        COLORREF selectedTileColor = RGB(35, 69, 92);
        COLORREF borderColor = RGB(70, 108, 138);
        COLORREF textColor = RGB(232, 240, 248);
        COLORREF secondaryTextColor = RGB(178, 198, 218);
        COLORREF textureColor = RGB(76, 168, 223);
        COLORREF textureAccentColor = RGB(127, 211, 255);
        int iconSize = kDefaultIconSize;
        TexturePattern iconTexture = TexturePattern::Stripes;
        bool iconOnly = false;
    };

    struct ThemePreset
    {
        UINT id;
        wchar_t const* name;
        COLORREF backgroundColor;
        COLORREF headerColor;
        COLORREF tileColor;
        COLORREF selectedTileColor;
        COLORREF borderColor;
        COLORREF textColor;
        COLORREF secondaryTextColor;
        COLORREF textureColor;
        COLORREF textureAccentColor;
        TexturePattern iconTexture;
    };

    struct ProgramEntry
    {
        HWND window = nullptr;
        std::wstring title;
        std::wstring exeName;
        HICON icon = nullptr;
        ComPtr<ID2D1Bitmap1> iconBitmap;
        DWORD processId = 0;
    };

    struct EnumContext
    {
        std::vector<ProgramEntry> items;
        std::set<DWORD> seenPids;
    };

    struct RippleEffect
    {
        int tileIndex = -1;
        POINT origin{};
        DWORD startTick = 0;
    };

    struct SystemStats
    {
        double cpuPercent = 0.0;
        DWORD memoryLoad = 0;
    };

    struct StartMenuEntry
    {
        std::wstring title;
        std::wstring path;
        HICON icon = nullptr;
        ComPtr<ID2D1Bitmap1> iconBitmap;
    };

    HWND g_mainWindow = nullptr;
    HICON g_bigIcon = nullptr;
    HICON g_smallIcon = nullptr;
    int g_gridRows = kDefaultGridRows;
    int g_gridCols = kDefaultGridCols;
    StyleConfig g_style{};
    std::vector<ProgramEntry> g_programs;
    std::vector<RECT> g_tileRects;
    std::vector<RECT> g_closeRects;
    std::vector<int> g_visibleProgramIndices;
    std::vector<RippleEffect> g_ripples;
    SystemStats g_stats{};
    std::wstring g_windowsVersion;
    FILETIME g_prevIdleTime{};
    FILETIME g_prevKernelTime{};
    FILETIME g_prevUserTime{};
    bool g_hasCpuSample = false;
    int g_hotIndex = -1;
    int g_hotCloseIndex = -1;
    int g_pressedIndex = -1;
    int g_pressedCloseIndex = -1;
    bool g_menuVisible = false;
    int g_menuProgramIndex = -1;
    bool g_menuStopHot = false;
    RECT g_menuRect{};
    RECT g_menuStopRect{};
    bool g_startMenuVisible = false;
    bool g_programsSubmenuVisible = false;
    int g_startMenuScroll = 0;
    int g_hotStartMenuIndex = -1;
    bool g_loadingVisible = false;
    int g_loadingStage = 0;
    int g_loadingProgress = 0;
    std::wstring g_loadingMessage;
    std::vector<StartMenuEntry> g_startMenuEntries;
    std::vector<RECT> g_startMenuItemRects;
    RECT g_startButtonRect{};
    RECT g_startMenuRect{};
    RECT g_startProgramsRect{};
    RECT g_startSettingsRect{};
    RECT g_startRunRect{};
    RECT g_programsSubmenuRect{};
    RECT g_titlebarMenuRect{};
    RECT g_programScrollTrackRect{};
    RECT g_programScrollThumbRect{};
    int g_programScrollRow = 0;
    int g_programTotalRows = 0;
    int g_programVisibleRows = 0;
    int g_programScrollMaxRows = 0;
    bool g_trackingMouse = false;
    COLORREF g_customColors[16]{};
    const StyleConfig g_defaultStyle{};
    const ThemePreset g_themePresets[] =
    {
        { kMenuThemeClassic, L"Classic", RGB(15, 21, 32), RGB(24, 54, 74), RGB(24, 43, 58), RGB(35, 69, 92), RGB(70, 108, 138), RGB(232, 240, 248), RGB(178, 198, 218), RGB(76, 168, 223), RGB(127, 211, 255), TexturePattern::Stripes },
        { kMenuThemeMidnight, L"Midnight", RGB(10, 14, 22), RGB(18, 29, 44), RGB(21, 33, 51), RGB(31, 51, 76), RGB(75, 107, 150), RGB(239, 244, 252), RGB(164, 183, 216), RGB(66, 136, 218), RGB(111, 178, 255), TexturePattern::Grid },
        { kMenuThemeForest, L"Forest", RGB(14, 24, 17), RGB(22, 45, 28), RGB(24, 56, 35), RGB(34, 83, 49), RGB(74, 124, 86), RGB(234, 245, 233), RGB(187, 211, 190), RGB(76, 175, 103), RGB(126, 220, 141), TexturePattern::Dots },
        { kMenuThemeSunset, L"Sunset", RGB(30, 17, 24), RGB(72, 38, 41), RGB(84, 42, 46), RGB(125, 63, 54), RGB(160, 95, 78), RGB(255, 240, 231), RGB(244, 196, 179), RGB(234, 124, 86), RGB(255, 180, 122), TexturePattern::Stripes },
        { kMenuThemeOcean, L"Ocean", RGB(10, 20, 30), RGB(16, 46, 67), RGB(18, 55, 82), RGB(29, 97, 123), RGB(59, 130, 160), RGB(235, 247, 251), RGB(186, 226, 238), RGB(46, 173, 216), RGB(106, 219, 241), TexturePattern::Grid },
    };
    ComPtr<ID3D11Device> g_d3dDevice;
    ComPtr<ID3D11DeviceContext> g_d3dContext;
    ComPtr<IDXGISwapChain1> g_swapChain;
    ComPtr<ID2D1Factory1> g_d2dFactory;
    ComPtr<ID2D1Device> g_d2dDevice;
    ComPtr<ID2D1DeviceContext> g_d2dContext;
    ComPtr<ID2D1Bitmap1> g_d2dTargetBitmap;
    ComPtr<IDWriteFactory> g_dwriteFactory;
    ComPtr<IDWriteTextFormat> g_headerFormat;
    ComPtr<IDWriteTextFormat> g_titleFormat;
    ComPtr<IDWriteTextFormat> g_subtitleFormat;
    ComPtr<IWICImagingFactory> g_wicFactory;

    void RefreshPrograms(HWND hwnd);
    void LayoutControls(HWND hwnd);
    void UpdateTitlebarMenuRect(RECT const& client);
    int GetTargetTileSize();
    void ScrollPrograms(HWND hwnd, int directionRows);
    void ResetIconSettings(HWND hwnd);
    void ResetColorSettings(HWND hwnd);
    void ApplyTheme(HWND hwnd, ThemePreset const& preset);
    std::wstring TrimCopy(std::wstring value);

    int GridTop()
    {
        return kHeaderHeight + kMargin + 30;
    }

    int FooterTop(RECT const& client)
    {
        return max(GridTop(), client.bottom - kFooterHeight - kMargin);
    }

    RECT FooterRect(RECT const& client)
    {
        return RECT{ kMargin, FooterTop(client), client.right - kMargin, client.bottom - kMargin };
    }

    SIZE GridClientSize(int rows, int cols, int tileSize)
    {
        rows = max(1, rows);
        cols = max(1, cols);

        SIZE size{};
        size.cx = (kMargin * 2) + (cols * tileSize) + ((cols - 1) * kGridGap);
        size.cy = GridTop() + (rows * tileSize) + ((rows - 1) * kGridGap) + kFooterHeight + (kMargin * 2);
        return size;
    }

    ULONGLONG FileTimeToUInt64(FILETIME const& value)
    {
        ULARGE_INTEGER integer{};
        integer.LowPart = value.dwLowDateTime;
        integer.HighPart = value.dwHighDateTime;
        return integer.QuadPart;
    }

    SIZE WindowSizeForClient(SIZE clientSize, DWORD style, DWORD exStyle)
    {
        RECT rect{ 0, 0, clientSize.cx, clientSize.cy };
        AdjustWindowRectEx(&rect, style, FALSE, exStyle);

        SIZE size{};
        size.cx = rect.right - rect.left;
        size.cy = rect.bottom - rect.top;
        return size;
    }

    D2D1_RECT_F ToRectF(RECT const& rect)
    {
        return D2D1::RectF(
            static_cast<FLOAT>(rect.left),
            static_cast<FLOAT>(rect.top),
            static_cast<FLOAT>(rect.right),
            static_cast<FLOAT>(rect.bottom));
    }

    D2D1_COLOR_F ToColorF(COLORREF color, FLOAT alpha = 1.0f)
    {
        return D2D1::ColorF(
            static_cast<FLOAT>(GetRValue(color)) / 255.0f,
            static_cast<FLOAT>(GetGValue(color)) / 255.0f,
            static_cast<FLOAT>(GetBValue(color)) / 255.0f,
            alpha);
    }

    void UpdateSystemStats()
    {
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof(memory);
        if (GlobalMemoryStatusEx(&memory))
        {
            g_stats.memoryLoad = memory.dwMemoryLoad;
        }

        FILETIME idleTime{};
        FILETIME kernelTime{};
        FILETIME userTime{};
        if (!GetSystemTimes(&idleTime, &kernelTime, &userTime))
        {
            return;
        }

        if (g_hasCpuSample)
        {
            ULONGLONG idleDelta = FileTimeToUInt64(idleTime) - FileTimeToUInt64(g_prevIdleTime);
            ULONGLONG kernelDelta = FileTimeToUInt64(kernelTime) - FileTimeToUInt64(g_prevKernelTime);
            ULONGLONG userDelta = FileTimeToUInt64(userTime) - FileTimeToUInt64(g_prevUserTime);
            ULONGLONG totalDelta = kernelDelta + userDelta;

            if (totalDelta > 0)
            {
                double busy = static_cast<double>(totalDelta - min(idleDelta, totalDelta));
                g_stats.cpuPercent = (busy * 100.0) / static_cast<double>(totalDelta);
            }
        }

        g_prevIdleTime = idleTime;
        g_prevKernelTime = kernelTime;
        g_prevUserTime = userTime;
        g_hasCpuSample = true;
    }

    DWORD ReadRegistryDword(HKEY root, wchar_t const* path, wchar_t const* name, DWORD fallback)
    {
        DWORD value = fallback;
        DWORD valueSize = sizeof(value);
        if (RegGetValueW(root, path, name, RRF_RT_REG_DWORD, nullptr, &value, &valueSize) == ERROR_SUCCESS)
        {
            return value;
        }

        return fallback;
    }

    std::wstring ReadRegistryString(HKEY root, wchar_t const* path, wchar_t const* name)
    {
        wchar_t value[128]{};
        DWORD valueSize = sizeof(value);
        if (RegGetValueW(root, path, name, RRF_RT_REG_SZ, nullptr, value, &valueSize) == ERROR_SUCCESS)
        {
            return TrimCopy(value);
        }

        return {};
    }

    void LoadWindowsVersionInfo()
    {
        using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);

        DWORD major = 0;
        DWORD minor = 0;
        DWORD build = 0;
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        auto rtlGetVersion = ntdll ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
        if (rtlGetVersion)
        {
            RTL_OSVERSIONINFOW version{};
            version.dwOSVersionInfoSize = sizeof(version);
            if (rtlGetVersion(&version) == 0)
            {
                major = version.dwMajorVersion;
                minor = version.dwMinorVersion;
                build = version.dwBuildNumber;
            }
        }

        wchar_t const* currentVersionKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
        if (build == 0)
        {
            std::wstring buildString = ReadRegistryString(HKEY_LOCAL_MACHINE, currentVersionKey, L"CurrentBuildNumber");
            if (!buildString.empty())
            {
                build = static_cast<DWORD>(_wtoi(buildString.c_str()));
            }
        }

        DWORD revision = ReadRegistryDword(HKEY_LOCAL_MACHINE, currentVersionKey, L"UBR", 0);
        std::wstring displayVersion = ReadRegistryString(HKEY_LOCAL_MACHINE, currentVersionKey, L"DisplayVersion");

        if (major == 0)
        {
            major = 10;
        }

        g_windowsVersion = L"Windows " + std::to_wstring(major) + L"." + std::to_wstring(minor) +
            L"." + std::to_wstring(build) + L"." + std::to_wstring(revision);
        if (!displayVersion.empty())
        {
            g_windowsVersion += L" " + displayVersion;
        }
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

    std::wstring ReadStringEnvVar(wchar_t const* name)
    {
        wchar_t buffer[64]{};
        DWORD read = GetEnvironmentVariableW(name, buffer, static_cast<DWORD>(std::size(buffer)));
        if (read == 0 || read >= std::size(buffer))
        {
            return {};
        }

        return std::wstring(buffer, read);
    }

    bool ReadBoolEnvVar(wchar_t const* name, bool fallback)
    {
        std::wstring value = ReadStringEnvVar(name);
        std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch)
        {
            return static_cast<wchar_t>(towlower(ch));
        });
        if (value.empty())
        {
            return fallback;
        }

        if (value == L"1" || value == L"true" || value == L"yes" || value == L"on")
        {
            return true;
        }

        if (value == L"0" || value == L"false" || value == L"no" || value == L"off")
        {
            return false;
        }

        return fallback;
    }

    std::wstring TrimCopy(std::wstring value)
    {
        auto first = std::find_if_not(value.begin(), value.end(), [](wchar_t ch)
        {
            return iswspace(ch) != 0;
        });
        auto last = std::find_if_not(value.rbegin(), value.rend(), [](wchar_t ch)
        {
            return iswspace(ch) != 0;
        }).base();

        if (first >= last)
        {
            return {};
        }

        return std::wstring(first, last);
    }

    std::wstring ToLowerCopy(std::wstring value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch)
        {
            return static_cast<wchar_t>(towlower(ch));
        });
        return value;
    }

    COLORREF ReadColorEnvVar(wchar_t const* name, COLORREF fallback)
    {
        std::wstring value = ReadStringEnvVar(name);
        if (value.empty())
        {
            return fallback;
        }

        if (value.size() == 7 && value[0] == L'#')
        {
            unsigned int rgb = 0;
            if (swscanf_s(value.c_str(), L"#%x", &rgb) == 1)
            {
                return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
            }
        }

        int red = 0;
        int green = 0;
        int blue = 0;
        if (swscanf_s(value.c_str(), L"%d,%d,%d", &red, &green, &blue) == 3)
        {
            red = (std::max)(0, (std::min)(255, red));
            green = (std::max)(0, (std::min)(255, green));
            blue = (std::max)(0, (std::min)(255, blue));
            return RGB(red, green, blue);
        }

        return fallback;
    }

    TexturePattern ParseTexturePattern(std::wstring const& value)
    {
        std::wstring lower = ToLowerCopy(value);
        if (lower == L"grid")
        {
            return TexturePattern::Grid;
        }
        if (lower == L"dots")
        {
            return TexturePattern::Dots;
        }
        return TexturePattern::Stripes;
    }

    void LoadGridConfiguration()
    {
        g_gridRows = ReadPositiveEnvVar(L"SYSBAR_GRID_ROWS", kDefaultGridRows);
        g_gridCols = ReadPositiveEnvVar(L"SYSBAR_GRID_COLS", kDefaultGridCols);

        g_gridRows = min(kMaxGridRows, max(kMinGridRows, g_gridRows));
        g_gridCols = min(kMaxGridCols, max(kMinGridCols, g_gridCols));
    }

    void LoadStyleConfiguration()
    {
        g_style.tileColor = ReadColorEnvVar(L"SYSBAR_TILE_COLOR", g_style.tileColor);
        g_style.selectedTileColor = ReadColorEnvVar(L"SYSBAR_SELECTED_TILE_COLOR", g_style.selectedTileColor);
        g_style.textureColor = ReadColorEnvVar(L"SYSBAR_TEXTURE_COLOR", g_style.textureColor);
        g_style.textureAccentColor = ReadColorEnvVar(L"SYSBAR_TEXTURE_ACCENT_COLOR", g_style.textureAccentColor);
        g_style.iconSize = (std::max)(kMinIconSize, (std::min)(kMaxIconSize, ReadPositiveEnvVar(L"SYSBAR_ICON_SIZE", kDefaultIconSize)));
        g_style.iconOnly = ReadBoolEnvVar(L"SYSBAR_ICON_ONLY", g_style.iconOnly);

        std::wstring textureName = ReadStringEnvVar(L"SYSBAR_ICON_TEXTURE");
        if (!textureName.empty())
        {
            g_style.iconTexture = ParseTexturePattern(textureName);
        }
    }

    int GetTargetTileSize()
    {
        return max(kMinTileSize, g_style.iconSize + 40);
    }

    void ResetIconSettings(HWND hwnd)
    {
        g_style.iconOnly = false;
        g_style.iconSize = kDefaultIconSize;
        g_style.iconTexture = g_defaultStyle.iconTexture;
        RefreshPrograms(hwnd);
        LayoutControls(hwnd);
    }

    void ResetColorSettings(HWND hwnd)
    {
        g_style.backgroundColor = g_defaultStyle.backgroundColor;
        g_style.headerColor = g_defaultStyle.headerColor;
        g_style.tileColor = g_defaultStyle.tileColor;
        g_style.selectedTileColor = g_defaultStyle.selectedTileColor;
        g_style.borderColor = g_defaultStyle.borderColor;
        g_style.textColor = g_defaultStyle.textColor;
        g_style.secondaryTextColor = g_defaultStyle.secondaryTextColor;
        g_style.textureColor = g_defaultStyle.textureColor;
        g_style.textureAccentColor = g_defaultStyle.textureAccentColor;
        g_style.iconTexture = g_defaultStyle.iconTexture;
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void ApplyTheme(HWND hwnd, ThemePreset const& preset)
    {
        g_style.backgroundColor = preset.backgroundColor;
        g_style.headerColor = preset.headerColor;
        g_style.tileColor = preset.tileColor;
        g_style.selectedTileColor = preset.selectedTileColor;
        g_style.borderColor = preset.borderColor;
        g_style.textColor = preset.textColor;
        g_style.secondaryTextColor = preset.secondaryTextColor;
        g_style.textureColor = preset.textureColor;
        g_style.textureAccentColor = preset.textureAccentColor;
        g_style.iconTexture = preset.iconTexture;
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void UpdateTitlebarMenuRect(RECT const& client)
    {
        int right = max(kMargin + kTitlebarMenuButtonWidth, client.right - kMargin);
        int top = kMargin + 6;
        g_titlebarMenuRect = RECT{
            right - kTitlebarMenuButtonWidth,
            top,
            right,
            top + kTitlebarMenuButtonHeight
        };
    }

    std::wstring GetFileNameFromPath(std::wstring const& path)
    {
        const size_t pos = path.find_last_of(L"\\/");
        return (pos == std::wstring::npos) ? path : path.substr(pos + 1);
    }

    std::wstring GetFileStem(std::wstring value)
    {
        size_t dot = value.find_last_of(L'.');
        if (dot != std::wstring::npos)
        {
            value.resize(dot);
        }

        std::replace(value.begin(), value.end(), L'_', L' ');
        std::replace(value.begin(), value.end(), L'-', L' ');
        return TrimCopy(value);
    }

    std::wstring GetShortcutDisplayName(std::wstring const& path)
    {
        std::wstring name = GetFileNameFromPath(path);
        std::wstring lower = ToLowerCopy(name);
        if (lower.size() > 4 && lower.substr(lower.size() - 4) == L".lnk")
        {
            name.resize(name.size() - 4);
        }

        return TrimCopy(name);
    }

    HICON GetShellIcon(std::wstring const& path)
    {
        SHFILEINFOW sfi{};
        if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON))
        {
            return sfi.hIcon;
        }

        return nullptr;
    }

    void ClearStartMenuEntries()
    {
        for (auto& entry : g_startMenuEntries)
        {
            if (entry.icon)
            {
                DestroyIcon(entry.icon);
                entry.icon = nullptr;
            }
            entry.iconBitmap.Reset();
        }

        g_startMenuEntries.clear();
        g_startMenuItemRects.clear();
    }

    std::wstring QueryVersionString(std::wstring const& imagePath, wchar_t const* key)
    {
        if (imagePath.empty())
        {
            return {};
        }

        DWORD handle = 0;
        DWORD size = GetFileVersionInfoSizeW(imagePath.c_str(), &handle);
        if (size == 0)
        {
            return {};
        }

        std::vector<BYTE> data(size);
        if (!GetFileVersionInfoW(imagePath.c_str(), 0, size, data.data()))
        {
            return {};
        }

        struct Translation
        {
            WORD language;
            WORD codePage;
        };

        Translation* translations = nullptr;
        UINT translationBytes = 0;
        std::vector<Translation> candidates;
        if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&translations), &translationBytes) && translations)
        {
            UINT count = translationBytes / sizeof(Translation);
            for (UINT i = 0; i < count; ++i)
            {
                candidates.push_back(translations[i]);
            }
        }

        candidates.push_back(Translation{ 0x0409, 0x04B0 });
        candidates.push_back(Translation{ 0x0409, 0x04E4 });

        for (Translation const& translation : candidates)
        {
            wchar_t query[128]{};
            swprintf_s(
                query,
                L"\\StringFileInfo\\%04x%04x\\%s",
                translation.language,
                translation.codePage,
                key);

            wchar_t* value = nullptr;
            UINT valueChars = 0;
            if (VerQueryValueW(data.data(), query, reinterpret_cast<void**>(&value), &valueChars) && value && valueChars > 0)
            {
                std::wstring result = TrimCopy(value);
                if (!result.empty())
                {
                    return result;
                }
            }
        }

        return {};
    }

    std::wstring GetFriendlyProgramName(std::wstring const& exeName)
    {
        std::wstring lower = ToLowerCopy(exeName);
        if (lower == L"explorer.exe")
        {
            return L"File Explorer";
        }
        if (lower == L"edge.exe" || lower == L"msedge.exe")
        {
            return L"Internet Explorer";
        }
        return exeName;
    }

    std::wstring GetProgramDisplayName(std::wstring const& imagePath, std::wstring const& exeName)
    {
        std::wstring fileDescription = QueryVersionString(imagePath, L"FileDescription");
        if (!fileDescription.empty())
        {
            return fileDescription;
        }

        std::wstring productName = QueryVersionString(imagePath, L"ProductName");
        if (!productName.empty())
        {
            return productName;
        }

        std::wstring friendlyName = GetFriendlyProgramName(exeName);
        if (friendlyName != exeName)
        {
            return friendlyName;
        }

        std::wstring stem = GetFileStem(exeName);
        return stem.empty() ? exeName : stem;
    }

    std::wstring GetProgramSubtitle(std::wstring const& imagePath, std::wstring const& displayName)
    {
        std::wstring productName = QueryVersionString(imagePath, L"ProductName");
        if (!productName.empty() && productName != displayName)
        {
            return productName;
        }

        std::wstring companyName = QueryVersionString(imagePath, L"CompanyName");
        if (!companyName.empty())
        {
            return companyName;
        }

        return displayName;
    }

    void AddStartMenuShortcutsFromFolder(std::wstring const& folder)
    {
        if (folder.empty())
        {
            return;
        }

        std::wstring search = folder + L"\\*";
        WIN32_FIND_DATAW data{};
        HANDLE find = FindFirstFileW(search.c_str(), &data);
        if (find == INVALID_HANDLE_VALUE)
        {
            return;
        }

        do
        {
            if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
            {
                continue;
            }

            std::wstring child = folder + L"\\" + data.cFileName;
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                AddStartMenuShortcutsFromFolder(child);
                continue;
            }

            std::wstring lower = ToLowerCopy(data.cFileName);
            bool supportedEntry =
                (lower.size() > 4 && lower.substr(lower.size() - 4) == L".lnk") ||
                (lower.size() > 4 && lower.substr(lower.size() - 4) == L".exe") ||
                (lower.size() > 4 && lower.substr(lower.size() - 4) == L".url") ||
                (lower.size() > 10 && lower.substr(lower.size() - 10) == L".appref-ms");
            if (supportedEntry)
            {
                std::wstring title = GetShortcutDisplayName(child);
                if (!title.empty())
                {
                    StartMenuEntry entry{};
                    entry.title = title;
                    entry.path = child;
                    entry.icon = GetShellIcon(child);
                    g_startMenuEntries.push_back(std::move(entry));
                }
            }
        } while (FindNextFileW(find, &data));

        FindClose(find);
    }

    void LoadStartMenuEntries()
    {
        ClearStartMenuEntries();

        KNOWNFOLDERID folders[] = { FOLDERID_Programs, FOLDERID_CommonPrograms };
        for (KNOWNFOLDERID const& folderId : folders)
        {
            PWSTR folderPath = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(folderId, 0, nullptr, &folderPath)) && folderPath)
            {
                AddStartMenuShortcutsFromFolder(folderPath);
                CoTaskMemFree(folderPath);
            }
        }

        std::sort(g_startMenuEntries.begin(), g_startMenuEntries.end(), [](StartMenuEntry const& a, StartMenuEntry const& b)
        {
            return ToLowerCopy(a.title) < ToLowerCopy(b.title);
        });

        auto duplicate = std::unique(g_startMenuEntries.begin(), g_startMenuEntries.end(), [](StartMenuEntry const& a, StartMenuEntry const& b)
        {
            return ToLowerCopy(a.title) == ToLowerCopy(b.title);
        });
        for (auto it = duplicate; it != g_startMenuEntries.end(); ++it)
        {
            if (it->icon)
            {
                DestroyIcon(it->icon);
                it->icon = nullptr;
            }
            it->iconBitmap.Reset();
        }
        g_startMenuEntries.erase(duplicate, g_startMenuEntries.end());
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

    HICON ResizeIcon(HICON source, int size)
    {
        if (!source)
        {
            return nullptr;
        }

        HICON resized = static_cast<HICON>(CopyImage(source, IMAGE_ICON, size, size, LR_COPYFROMRESOURCE));
        return resized ? resized : CopyIcon(source);
    }

    HICON GetProgramIcon(std::wstring const& imagePath)
    {
        if (!imagePath.empty())
        {
            SHFILEINFOW sfi{};
            UINT flags = SHGFI_ICON | ((g_style.iconSize <= 16) ? SHGFI_SMALLICON : SHGFI_LARGEICON);
            if (SHGetFileInfoW(imagePath.c_str(), 0, &sfi, sizeof(sfi), flags))
            {
                HICON icon = ResizeIcon(sfi.hIcon, g_style.iconSize);
                DestroyIcon(sfi.hIcon);
                return icon;
            }
        }

        if (g_smallIcon)
        {
            return ResizeIcon(g_smallIcon, g_style.iconSize);
        }

        return nullptr;
    }

    HICON CreateBarIcon(int size)
    {
        const int bytesPerPixel = 4;
        const int stride = size * bytesPerPixel;
        std::vector<unsigned char> pixels(static_cast<size_t>(stride) * static_cast<size_t>(size), 0);

        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const int index = (y * stride) + (x * bytesPerPixel);

                const float fx = static_cast<float>(x) / static_cast<float>(max(1, size - 1));
                const float fy = static_cast<float>(y) / static_cast<float>(max(1, size - 1));
                const int center = size / 2;
                const int dx = x - center;
                const int dy = y - center;
                const int dist2 = (dx * dx) + (dy * dy);

                unsigned char red = 14;
                unsigned char green = 43;
                unsigned char blue = 86;
                unsigned char alpha = 255;

                unsigned char skyBlue = static_cast<unsigned char>(58 + (fx * 28.0f) + (fy * 10.0f));
                unsigned char midBlue = static_cast<unsigned char>(110 + (fx * 60.0f) + (fy * 18.0f));
                unsigned char lightBlue = static_cast<unsigned char>(176 + (fx * 44.0f));

                if (dist2 < ((size * size) / 4))
                {
                    red = skyBlue / 3;
                    green = static_cast<unsigned char>(min(255, static_cast<int>(midBlue) + (dist2 % 19)));
                    blue = static_cast<unsigned char>(min(255, static_cast<int>(lightBlue) + ((x + y) % 11)));
                }

                if ((x + y) % 9 == 0 || (x - y) % 11 == 0)
                {
                    red = static_cast<unsigned char>(min(255, static_cast<int>(red) + 12));
                    green = static_cast<unsigned char>(min(255, static_cast<int>(green) + 18));
                    blue = static_cast<unsigned char>(min(255, static_cast<int>(blue) + 22));
                }

                const bool frameEdge = (x <= 1 || y <= 1 || x >= size - 2 || y >= size - 2);
                const bool diagonalStroke = abs((x * 2) - (y * 3)) < (size / 6);
                const bool crossStroke = abs((x * 3) + (y * 2) - (size * 2)) < (size / 5);

                if (frameEdge)
                {
                    red = 22;
                    green = 60;
                    blue = 126;
                }

                if (diagonalStroke)
                {
                    red = 42;
                    green = 140;
                    blue = 255;
                }

                if (crossStroke)
                {
                    red = 83;
                    green = 180;
                    blue = 255;
                }

                pixels[index + 0] = blue;
                pixels[index + 1] = green;
                pixels[index + 2] = red;
                pixels[index + 3] = alpha;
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

    void DiscardDeviceResources()
    {
        for (auto& item : g_programs)
        {
            item.iconBitmap.Reset();
        }

        if (g_d2dContext)
        {
            g_d2dContext->SetTarget(nullptr);
        }
        g_d2dTargetBitmap.Reset();
        g_swapChain.Reset();
        g_d2dContext.Reset();
        g_d2dDevice.Reset();
        g_d3dContext.Reset();
        g_d3dDevice.Reset();
    }

    HRESULT CreateDeviceResources()
    {
        HRESULT hr = S_OK;

        if (!g_d2dFactory)
        {
            D2D1_FACTORY_OPTIONS options{};
            hr = D2D1CreateFactory(
                D2D1_FACTORY_TYPE_SINGLE_THREADED,
                __uuidof(ID2D1Factory1),
                &options,
                reinterpret_cast<void**>(g_d2dFactory.GetAddressOf()));
            if (FAILED(hr))
            {
                return hr;
            }
        }

        if (!g_d3dDevice)
        {
            UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
            D3D_FEATURE_LEVEL levels[] =
            {
                D3D_FEATURE_LEVEL_11_1,
                D3D_FEATURE_LEVEL_11_0,
                D3D_FEATURE_LEVEL_10_1,
                D3D_FEATURE_LEVEL_10_0,
            };
            D3D_FEATURE_LEVEL createdLevel{};
            hr = D3D11CreateDevice(
                nullptr,
                D3D_DRIVER_TYPE_HARDWARE,
                nullptr,
                flags,
                levels,
                static_cast<UINT>(std::size(levels)),
                D3D11_SDK_VERSION,
                g_d3dDevice.GetAddressOf(),
                &createdLevel,
                g_d3dContext.GetAddressOf());
            if (FAILED(hr))
            {
                hr = D3D11CreateDevice(
                    nullptr,
                    D3D_DRIVER_TYPE_WARP,
                    nullptr,
                    flags,
                    levels,
                    static_cast<UINT>(std::size(levels)),
                    D3D11_SDK_VERSION,
                    g_d3dDevice.GetAddressOf(),
                    &createdLevel,
                    g_d3dContext.GetAddressOf());
            }
            if (FAILED(hr))
            {
                return hr;
            }

            ComPtr<IDXGIDevice> dxgiDevice;
            hr = g_d3dDevice.As(&dxgiDevice);
            if (FAILED(hr))
            {
                return hr;
            }

            hr = g_d2dFactory->CreateDevice(dxgiDevice.Get(), g_d2dDevice.GetAddressOf());
            if (FAILED(hr))
            {
                return hr;
            }

            hr = g_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, g_d2dContext.GetAddressOf());
            if (FAILED(hr))
            {
                return hr;
            }
        }

        if (!g_dwriteFactory)
        {
            hr = DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED,
                __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(g_dwriteFactory.GetAddressOf()));
            if (FAILED(hr))
            {
                return hr;
            }
        }

        if (!g_headerFormat)
        {
            hr = g_dwriteFactory->CreateTextFormat(
                L"Segoe UI Semibold",
                nullptr,
                DWRITE_FONT_WEIGHT_SEMI_BOLD,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                18.0f,
                L"en-us",
                g_headerFormat.GetAddressOf());
            if (FAILED(hr))
            {
                return hr;
            }
        }

        if (!g_titleFormat)
        {
            hr = g_dwriteFactory->CreateTextFormat(
                L"Segoe UI Semibold",
                nullptr,
                DWRITE_FONT_WEIGHT_SEMI_BOLD,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                14.0f,
                L"en-us",
                g_titleFormat.GetAddressOf());
            if (FAILED(hr))
            {
                return hr;
            }
            g_titleFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        }

        if (!g_subtitleFormat)
        {
            hr = g_dwriteFactory->CreateTextFormat(
                L"Segoe UI",
                nullptr,
                DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                12.0f,
                L"en-us",
                g_subtitleFormat.GetAddressOf());
            if (FAILED(hr))
            {
                return hr;
            }
            g_subtitleFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        }

        if (!g_wicFactory)
        {
            hr = CoCreateInstance(
                CLSID_WICImagingFactory,
                nullptr,
                CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(g_wicFactory.GetAddressOf()));
            if (FAILED(hr))
            {
                return hr;
            }
        }

        return hr;
    }

    HRESULT CreateWindowSizeResources(HWND hwnd)
    {
        HRESULT hr = CreateDeviceResources();
        if (FAILED(hr))
        {
            return hr;
        }

        RECT client{};
        GetClientRect(hwnd, &client);
        UINT width = static_cast<UINT>(max(1, client.right - client.left));
        UINT height = static_cast<UINT>(max(1, client.bottom - client.top));

        if (g_d2dContext)
        {
            g_d2dContext->SetTarget(nullptr);
        }
        g_d2dTargetBitmap.Reset();
        for (auto& item : g_programs)
        {
            item.iconBitmap.Reset();
        }

        if (!g_swapChain)
        {
            ComPtr<IDXGIDevice1> dxgiDevice;
            hr = g_d3dDevice.As(&dxgiDevice);
            if (FAILED(hr))
            {
                return hr;
            }

            ComPtr<IDXGIAdapter> adapter;
            hr = dxgiDevice->GetAdapter(adapter.GetAddressOf());
            if (FAILED(hr))
            {
                return hr;
            }

            ComPtr<IDXGIFactory2> factory;
            hr = adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
            if (FAILED(hr))
            {
                return hr;
            }

            DXGI_SWAP_CHAIN_DESC1 desc{};
            desc.Width = width;
            desc.Height = height;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount = 2;
            desc.Scaling = DXGI_SCALING_STRETCH;
            desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;

            hr = factory->CreateSwapChainForHwnd(
                g_d3dDevice.Get(),
                hwnd,
                &desc,
                nullptr,
                nullptr,
                g_swapChain.GetAddressOf());
            if (FAILED(hr))
            {
                desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
                desc.BufferCount = 1;
                hr = factory->CreateSwapChainForHwnd(
                    g_d3dDevice.Get(),
                    hwnd,
                    &desc,
                    nullptr,
                    nullptr,
                    g_swapChain.GetAddressOf());
            }
            if (FAILED(hr))
            {
                return hr;
            }

            factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        }
        else
        {
            hr = g_swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
            if (FAILED(hr))
            {
                return hr;
            }
        }

        ComPtr<IDXGISurface> backBuffer;
        hr = g_swapChain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
        if (FAILED(hr))
        {
            return hr;
        }

        D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
            96.0f,
            96.0f);

        hr = g_d2dContext->CreateBitmapFromDxgiSurface(backBuffer.Get(), &props, g_d2dTargetBitmap.GetAddressOf());
        if (FAILED(hr))
        {
            return hr;
        }

        g_d2dContext->SetTarget(g_d2dTargetBitmap.Get());
        return S_OK;
    }

    HRESULT EnsureDirectXResources(HWND hwnd)
    {
        if (FAILED(CreateDeviceResources()))
        {
            return E_FAIL;
        }

        if (!g_swapChain || !g_d2dTargetBitmap)
        {
            return CreateWindowSizeResources(hwnd);
        }

        return S_OK;
    }

    bool UpdateRippleEffects(HWND hwnd)
    {
        DWORD now = GetTickCount();
        size_t oldSize = g_ripples.size();
        g_ripples.erase(
            std::remove_if(g_ripples.begin(), g_ripples.end(), [now](RippleEffect const& ripple)
            {
                return now - ripple.startTick >= 520;
            }),
            g_ripples.end());

        if (!g_ripples.empty() || g_hotIndex != -1 || g_hotCloseIndex != -1 || g_menuVisible)
        {
            InvalidateRect(hwnd, nullptr, FALSE);
            return true;
        }

        return oldSize != 0;
    }

    void UpdateAnimationTimer(HWND hwnd)
    {
        if (!g_ripples.empty() || g_hotIndex != -1 || g_hotCloseIndex != -1 || g_menuVisible)
        {
            SetTimer(hwnd, kAnimationTimerId, kAnimationMs, nullptr);
        }
        else
        {
            KillTimer(hwnd, kAnimationTimerId);
        }
    }

    void AddRipple(HWND hwnd, int tileIndex, POINT origin)
    {
        if (tileIndex < 0)
        {
            return;
        }

        g_ripples.push_back(RippleEffect{ tileIndex, origin, GetTickCount() });
        UpdateAnimationTimer(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void DrawTexturePattern(
        ID2D1RenderTarget* renderTarget,
        D2D1_RECT_F const& rect,
        TexturePattern pattern,
        ID2D1SolidColorBrush* primaryBrush,
        ID2D1SolidColorBrush* accentBrush)
    {
        switch (pattern)
        {
        case TexturePattern::Grid:
            for (FLOAT x = rect.left; x <= rect.right; x += 7.0f)
            {
                renderTarget->DrawLine(D2D1::Point2F(x, rect.top), D2D1::Point2F(x, rect.bottom), primaryBrush, 1.0f);
            }
            for (FLOAT y = rect.top; y <= rect.bottom; y += 7.0f)
            {
                renderTarget->DrawLine(D2D1::Point2F(rect.left, y), D2D1::Point2F(rect.right, y), accentBrush, 1.0f);
            }
            break;

        case TexturePattern::Dots:
            for (FLOAT y = rect.top + 3.0f; y < rect.bottom; y += 8.0f)
            {
                for (FLOAT x = rect.left + 3.0f; x < rect.right; x += 8.0f)
                {
                    renderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), 1.4f, 1.4f), ((static_cast<int>(x + y) / 8) % 2 == 0) ? primaryBrush : accentBrush);
                }
            }
            break;

        case TexturePattern::Stripes:
        default:
            for (FLOAT x = rect.left - (rect.bottom - rect.top); x < rect.right; x += 8.0f)
            {
                renderTarget->DrawLine(D2D1::Point2F(x, rect.bottom), D2D1::Point2F(x + (rect.bottom - rect.top), rect.top), primaryBrush, 1.5f);
            }
            for (FLOAT x = rect.left - (rect.bottom - rect.top) + 4.0f; x < rect.right; x += 16.0f)
            {
                renderTarget->DrawLine(D2D1::Point2F(x, rect.bottom), D2D1::Point2F(x + (rect.bottom - rect.top), rect.top), accentBrush, 1.0f);
            }
            break;
        }
    }

    ID2D1Bitmap1* GetIconBitmap(ProgramEntry& item)
    {
        if (!item.icon || item.iconBitmap || !g_wicFactory || !g_d2dContext)
        {
            return item.iconBitmap.Get();
        }

        ComPtr<IWICBitmap> wicBitmap;
        HRESULT hr = g_wicFactory->CreateBitmapFromHICON(item.icon, wicBitmap.GetAddressOf());
        if (FAILED(hr))
        {
            return nullptr;
        }

        ComPtr<IWICFormatConverter> converter;
        hr = g_wicFactory->CreateFormatConverter(converter.GetAddressOf());
        if (FAILED(hr))
        {
            return nullptr;
        }

        hr = converter->Initialize(
            wicBitmap.Get(),
            GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeMedianCut);
        if (FAILED(hr))
        {
            return nullptr;
        }

        g_d2dContext->CreateBitmapFromWicBitmap(converter.Get(), item.iconBitmap.GetAddressOf());
        return item.iconBitmap.Get();
    }

    ID2D1Bitmap1* GetStartMenuIconBitmap(StartMenuEntry& item)
    {
        if (!item.icon || item.iconBitmap || !g_wicFactory || !g_d2dContext)
        {
            return item.iconBitmap.Get();
        }

        ComPtr<IWICBitmap> wicBitmap;
        HRESULT hr = g_wicFactory->CreateBitmapFromHICON(item.icon, wicBitmap.GetAddressOf());
        if (FAILED(hr))
        {
            return nullptr;
        }

        ComPtr<IWICFormatConverter> converter;
        hr = g_wicFactory->CreateFormatConverter(converter.GetAddressOf());
        if (FAILED(hr))
        {
            return nullptr;
        }

        hr = converter->Initialize(
            wicBitmap.Get(),
            GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeMedianCut);
        if (FAILED(hr))
        {
            return nullptr;
        }

        g_d2dContext->CreateBitmapFromWicBitmap(converter.Get(), item.iconBitmap.GetAddressOf());
        return item.iconBitmap.Get();
    }

    void DrawTileContents(RECT const& rect, RECT const& closeRect, ProgramEntry& item, bool selected, bool hot, bool closeHot, bool closePressed)
    {
        if (!g_d2dContext)
        {
            return;
        }

        ComPtr<ID2D1SolidColorBrush> tileBrush;
        ComPtr<ID2D1SolidColorBrush> borderBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        ComPtr<ID2D1SolidColorBrush> secondaryTextBrush;
        ComPtr<ID2D1SolidColorBrush> textureBrush;
        ComPtr<ID2D1SolidColorBrush> textureAccentBrush;
        ComPtr<ID2D1SolidColorBrush> panelBrush;
        ComPtr<ID2D1SolidColorBrush> closeBrush;
        ComPtr<ID2D1SolidColorBrush> closeTextBrush;
        ComPtr<ID2D1SolidColorBrush> glowBrush;
        ComPtr<ID2D1SolidColorBrush> sheenBrush;
        ComPtr<ID2D1SolidColorBrush> sparkleBrush;

        g_d2dContext->CreateSolidColorBrush(ToColorF(selected ? g_style.selectedTileColor : g_style.tileColor), tileBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor), borderBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.secondaryTextColor), secondaryTextBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, hot ? 0.34f : 0.26f), textureBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, hot ? 0.24f : 0.18f), textureAccentBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.10f), panelBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(closePressed ? g_style.selectedTileColor : g_style.backgroundColor, closeHot ? 0.82f : 0.56f), closeBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor, closeHot ? 1.0f : 0.82f), closeTextBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, hot ? 0.22f : 0.08f), glowBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor, hot ? 0.16f : 0.07f), sheenBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, hot ? 0.62f : 0.28f), sparkleBrush.GetAddressOf());

        D2D1_RECT_F tileRect = ToRectF(rect);
        D2D1_ROUNDED_RECT roundedTile{ tileRect, 10.0f, 10.0f };
        if (hot)
        {
            D2D1_RECT_F glowRect = D2D1::RectF(tileRect.left - 3.0f, tileRect.top - 3.0f, tileRect.right + 3.0f, tileRect.bottom + 3.0f);
            g_d2dContext->DrawRoundedRectangle(D2D1_ROUNDED_RECT{ glowRect, 13.0f, 13.0f }, glowBrush.Get(), 4.0f);
        }
        g_d2dContext->FillRoundedRectangle(roundedTile, tileBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), tileRect, TexturePattern::Stripes, textureBrush.Get(), textureAccentBrush.Get());

        DWORD tick = GetTickCount();
        FLOAT tileWidth = tileRect.right - tileRect.left;
        FLOAT tileHeight = tileRect.bottom - tileRect.top;
        FLOAT phase = static_cast<FLOAT>((tick / 14) % 180) / 180.0f;
        FLOAT sheenX = hot
            ? (tileRect.left - tileHeight + ((tileWidth + tileHeight) * phase))
            : (tileRect.left + (tileWidth * 0.12f));
        g_d2dContext->DrawLine(
            D2D1::Point2F(sheenX, tileRect.bottom),
            D2D1::Point2F(sheenX + tileHeight, tileRect.top),
            sheenBrush.Get(),
            hot ? 5.0f : 2.4f);

        int sparkleSeed = static_cast<int>((rect.left * 17) + (rect.top * 11) + (tick / 120));
        for (int i = 0; i < (hot ? 3 : 1); ++i)
        {
            FLOAT x = tileRect.left + 12.0f + static_cast<FLOAT>((sparkleSeed + (i * 29)) % max(1, static_cast<int>(tileWidth - 24.0f)));
            FLOAT y = tileRect.top + 14.0f + static_cast<FLOAT>(((sparkleSeed / 3) + (i * 23)) % max(1, static_cast<int>(tileHeight - 28.0f)));
            FLOAT radius = hot ? 1.7f : 1.1f;
            g_d2dContext->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), radius, radius), sparkleBrush.Get());
        }

        g_d2dContext->DrawRoundedRectangle(roundedTile, borderBrush.Get(), hot ? 2.0f : 1.0f);

        const bool compactTile = g_style.iconOnly || tileWidth < 130.0f;
        FLOAT panelSide = compactTile
            ? (std::min)(static_cast<FLOAT>(g_style.iconSize + 8), (std::min)(tileWidth - 18.0f, tileHeight - 50.0f))
            : static_cast<FLOAT>(g_style.iconSize + 18);
        if (g_style.iconOnly)
        {
            panelSide = (std::max)(static_cast<FLOAT>(g_style.iconSize + 12), (std::min)(tileWidth - 18.0f, tileHeight - 18.0f));
        }
        panelSide = (std::max)(24.0f, panelSide);

        D2D1_RECT_F iconPanel{};
        if (compactTile)
        {
            const FLOAT panelLeft = tileRect.left + ((tileWidth - panelSide) * 0.5f);
            iconPanel = D2D1::RectF(panelLeft, tileRect.top + 8.0f, panelLeft + panelSide, tileRect.top + 8.0f + panelSide);
        }
        else
        {
            iconPanel = D2D1::RectF(
                tileRect.left + 12.0f,
                tileRect.top + ((tileHeight - panelSide) * 0.5f),
                tileRect.left + 12.0f + panelSide,
                tileRect.top + ((tileHeight - panelSide) * 0.5f) + panelSide);
        }
        D2D1_ROUNDED_RECT roundedPanel{ iconPanel, 8.0f, 8.0f };
        g_d2dContext->FillRoundedRectangle(roundedPanel, panelBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), iconPanel, g_style.iconTexture, textureBrush.Get(), textureAccentBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedPanel, borderBrush.Get(), 1.0f);

        ID2D1Bitmap1* iconBitmap = GetIconBitmap(item);
        if (iconBitmap)
        {
            const FLOAT iconSize = (std::min)(static_cast<FLOAT>(g_style.iconSize), panelSide - 8.0f);
            FLOAT iconLeft = iconPanel.left + ((panelSide - iconSize) * 0.5f);
            FLOAT iconTop = iconPanel.top + ((panelSide - iconSize) * 0.5f);
            D2D1_RECT_F iconRect = D2D1::RectF(
                iconLeft,
                iconTop,
                iconLeft + iconSize,
                iconTop + iconSize);
            g_d2dContext->DrawBitmap(iconBitmap, iconRect);
        }

        if (compactTile)
        {
            const FLOAT textTop = iconPanel.bottom + 4.0f;
            D2D1_RECT_F titleRect = D2D1::RectF(tileRect.left + 7.0f, textTop, tileRect.right - 7.0f, textTop + 16.0f);
            D2D1_RECT_F subtitleRect = D2D1::RectF(tileRect.left + 7.0f, textTop + 16.0f, tileRect.right - 7.0f, tileRect.bottom - 5.0f);
            if (!g_style.iconOnly && titleRect.bottom > titleRect.top && titleRect.right > titleRect.left)
            {
                g_d2dContext->DrawText(item.title.c_str(), static_cast<UINT32>(item.title.size()), g_subtitleFormat.Get(), titleRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
            if (!g_style.iconOnly && subtitleRect.bottom > subtitleRect.top && subtitleRect.right > subtitleRect.left)
            {
                g_d2dContext->DrawText(item.exeName.c_str(), static_cast<UINT32>(item.exeName.size()), g_subtitleFormat.Get(), subtitleRect, secondaryTextBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
        }
        else
        {
            D2D1_RECT_F titleRect = D2D1::RectF(iconPanel.right + 12.0f, tileRect.top + 10.0f, tileRect.right - 10.0f, tileRect.top + 40.0f);
            D2D1_RECT_F subtitleRect = D2D1::RectF(iconPanel.right + 12.0f, tileRect.top + 40.0f, tileRect.right - 10.0f, tileRect.bottom - 10.0f);
            if (titleRect.right > titleRect.left)
            {
                g_d2dContext->DrawText(item.title.c_str(), static_cast<UINT32>(item.title.size()), g_titleFormat.Get(), titleRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
            if (subtitleRect.bottom > subtitleRect.top && subtitleRect.right > subtitleRect.left)
            {
                g_d2dContext->DrawText(item.exeName.c_str(), static_cast<UINT32>(item.exeName.size()), g_subtitleFormat.Get(), subtitleRect, secondaryTextBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
        }

        D2D1_RECT_F closeButtonRect = ToRectF(closeRect);
        D2D1_ROUNDED_RECT closeButton{ closeButtonRect, 5.0f, 5.0f };
        g_d2dContext->FillRoundedRectangle(closeButton, closeBrush.Get());
        g_d2dContext->DrawRoundedRectangle(closeButton, borderBrush.Get(), closeHot ? 1.4f : 1.0f);
        g_d2dContext->DrawLine(
            D2D1::Point2F(closeButtonRect.left + 5.0f, closeButtonRect.top + 5.0f),
            D2D1::Point2F(closeButtonRect.right - 5.0f, closeButtonRect.bottom - 5.0f),
            closeTextBrush.Get(),
            1.7f);
        g_d2dContext->DrawLine(
            D2D1::Point2F(closeButtonRect.right - 5.0f, closeButtonRect.top + 5.0f),
            D2D1::Point2F(closeButtonRect.left + 5.0f, closeButtonRect.bottom - 5.0f),
            closeTextBrush.Get(),
            1.7f);
    }

    void DrawRipples()
    {
        if (!g_d2dContext || g_ripples.empty())
        {
            return;
        }

        DWORD now = GetTickCount();
        for (RippleEffect const& ripple : g_ripples)
        {
            if (ripple.tileIndex < 0 || ripple.tileIndex >= static_cast<int>(g_tileRects.size()))
            {
                continue;
            }

            RECT const& tileRect = g_tileRects[static_cast<size_t>(ripple.tileIndex)];
            FLOAT tileWidth = static_cast<FLOAT>(tileRect.right - tileRect.left);
            FLOAT tileHeight = static_cast<FLOAT>(tileRect.bottom - tileRect.top);
            FLOAT age = static_cast<FLOAT>(now - ripple.startTick) / 520.0f;
            if (age < 0.0f || age > 1.0f)
            {
                continue;
            }

            FLOAT radius = (std::max)(tileWidth, tileHeight) * (0.18f + (age * 0.95f));
            FLOAT alpha = 0.30f * (1.0f - age);
            ComPtr<ID2D1SolidColorBrush> rippleBrush;
            g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, alpha), rippleBrush.GetAddressOf());
            g_d2dContext->FillEllipse(
                D2D1::Ellipse(D2D1::Point2F(static_cast<FLOAT>(ripple.origin.x), static_cast<FLOAT>(ripple.origin.y)), radius, radius),
                rippleBrush.Get());
        }
    }

    void UpdateStartButtonRect(RECT const& client)
    {
        RECT footer = FooterRect(client);
        int availableWidth = max(0, footer.right - footer.left - 12);
        int buttonWidth = min(kStartButtonWidth, availableWidth);
        g_startButtonRect = RECT{
            footer.left + 6,
            footer.top + 5,
            footer.left + 6 + buttonWidth,
            footer.bottom - 5
        };
    }

    void UpdateStartMenuLayout(HWND hwnd)
    {
        RECT client{};
        GetClientRect(hwnd, &client);
        UpdateStartButtonRect(client);

        int availableHeight = max(130, client.bottom - (kMargin * 2));
        int menuHeight = min(150, availableHeight);
        int menuWidth = min(kStartMenuWidth, max(120, client.right - (kMargin * 2)));
        int left = max(kMargin, g_startButtonRect.left);
        int top = max(kMargin, g_startButtonRect.top - menuHeight - 5);
        if (top + menuHeight > client.bottom - kMargin)
        {
            top = max(kMargin, client.bottom - kMargin - menuHeight);
        }

        if (left + menuWidth > client.right - kMargin)
        {
            left = max(kMargin, client.right - kMargin - menuWidth);
        }

        g_startMenuRect = RECT{ left, top, left + menuWidth, top + menuHeight };
        g_startProgramsRect = RECT{ g_startMenuRect.left + 8, g_startMenuRect.top + 40, g_startMenuRect.right - 8, g_startMenuRect.top + 66 };
        g_startSettingsRect = RECT{ g_startMenuRect.left + 8, g_startMenuRect.top + 70, g_startMenuRect.right - 8, g_startMenuRect.top + 96 };
        g_startRunRect = RECT{ g_startMenuRect.left + 8, g_startMenuRect.top + 100, g_startMenuRect.right - 8, g_startMenuRect.top + 126 };

        int submenuHeight = min(kStartMenuMaxHeight, availableHeight);
        int submenuWidth = min(kProgramsSubmenuWidth, max(120, client.right - (kMargin * 2)));
        int submenuLeft = g_startMenuRect.right + 6;
        if (submenuLeft + submenuWidth > client.right - kMargin)
        {
            submenuLeft = g_startMenuRect.left - 6 - submenuWidth;
        }
        submenuLeft = min(max(kMargin, submenuLeft), max(kMargin, client.right - kMargin - submenuWidth));
        int submenuTop = min(g_startProgramsRect.top, max(kMargin, client.bottom - kMargin - submenuHeight));
        submenuTop = max(kMargin, submenuTop);
        g_programsSubmenuRect = RECT{ submenuLeft, submenuTop, submenuLeft + submenuWidth, submenuTop + submenuHeight };

        int listTop = g_programsSubmenuRect.top + 38;
        int listBottom = g_programsSubmenuRect.bottom - 8;
        int visibleCount = max(0, (listBottom - listTop) / kStartMenuItemHeight);
        int maxScroll = max(0, static_cast<int>(g_startMenuEntries.size()) - visibleCount);
        g_startMenuScroll = min(max(0, g_startMenuScroll), maxScroll);

        g_startMenuItemRects.clear();
        if (g_programsSubmenuVisible)
        {
            for (int i = 0; i < visibleCount && (g_startMenuScroll + i) < static_cast<int>(g_startMenuEntries.size()); ++i)
            {
                int y = listTop + (i * kStartMenuItemHeight);
                g_startMenuItemRects.push_back(RECT{ g_programsSubmenuRect.left + 8, y, g_programsSubmenuRect.right - 8, y + kStartMenuItemHeight });
            }
        }
    }

    int HitTestStartMenuProgram(POINT point)
    {
        if (!g_programsSubmenuVisible)
        {
            return -1;
        }

        for (size_t i = 0; i < g_startMenuItemRects.size(); ++i)
        {
            if (PtInRect(&g_startMenuItemRects[i], point))
            {
                return g_startMenuScroll + static_cast<int>(i);
            }
        }

        return -1;
    }

    void DrawStartButton()
    {
        if (g_startButtonRect.right <= g_startButtonRect.left || !g_d2dContext)
        {
            return;
        }

        ComPtr<ID2D1SolidColorBrush> buttonBrush;
        ComPtr<ID2D1SolidColorBrush> borderBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_startMenuVisible ? g_style.selectedTileColor : g_style.tileColor, 0.95f), buttonBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor), borderBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());

        D2D1_RECT_F rect = ToRectF(g_startButtonRect);
        D2D1_ROUNDED_RECT rounded{ rect, 6.0f, 6.0f };
        g_d2dContext->FillRoundedRectangle(rounded, buttonBrush.Get());
        g_d2dContext->DrawRoundedRectangle(rounded, borderBrush.Get(), 1.0f);

        std::wstring label = L"Start";
        D2D1_RECT_F textRect = D2D1::RectF(rect.left + 12.0f, rect.top + 4.0f, rect.right - 8.0f, rect.bottom - 3.0f);
        if (rect.right - rect.left > 42.0f)
        {
            g_d2dContext->DrawText(label.c_str(), static_cast<UINT32>(label.size()), g_subtitleFormat.Get(), textRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    void DrawStartMenu()
    {
        if (!g_startMenuVisible || !g_d2dContext)
        {
            return;
        }

        ComPtr<ID2D1SolidColorBrush> menuBrush;
        ComPtr<ID2D1SolidColorBrush> itemBrush;
        ComPtr<ID2D1SolidColorBrush> hotBrush;
        ComPtr<ID2D1SolidColorBrush> borderBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        ComPtr<ID2D1SolidColorBrush> secondaryTextBrush;
        ComPtr<ID2D1SolidColorBrush> textureBrush;
        ComPtr<ID2D1SolidColorBrush> textureAccentBrush;
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.backgroundColor, 0.98f), menuBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.tileColor, 0.86f), itemBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.selectedTileColor, 0.96f), hotBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor), borderBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.secondaryTextColor), secondaryTextBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.17f), textureBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, 0.13f), textureAccentBrush.GetAddressOf());

        D2D1_RECT_F menu = ToRectF(g_startMenuRect);
        D2D1_ROUNDED_RECT roundedMenu{ menu, 8.0f, 8.0f };
        g_d2dContext->FillRoundedRectangle(roundedMenu, menuBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), menu, TexturePattern::Grid, textureBrush.Get(), textureAccentBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedMenu, borderBrush.Get(), 1.0f);

        std::wstring title = L"Start Menu";
        D2D1_RECT_F titleRect = D2D1::RectF(menu.left + 12.0f, menu.top + 10.0f, menu.right - 12.0f, menu.top + 34.0f);
        g_d2dContext->DrawText(title.c_str(), static_cast<UINT32>(title.size()), g_headerFormat.Get(), titleRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);

        D2D1_RECT_F programs = ToRectF(g_startProgramsRect);
        g_d2dContext->FillRoundedRectangle(D2D1_ROUNDED_RECT{ programs, 5.0f, 5.0f }, (g_hotStartMenuIndex == -4 || g_programsSubmenuVisible) ? hotBrush.Get() : itemBrush.Get());
        std::wstring programsLabel = L"Programs";
        g_d2dContext->DrawText(programsLabel.c_str(), static_cast<UINT32>(programsLabel.size()), g_subtitleFormat.Get(), D2D1::RectF(programs.left + 10.0f, programs.top + 6.0f, programs.right - 24.0f, programs.bottom - 4.0f), textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        g_d2dContext->DrawLine(D2D1::Point2F(programs.right - 16.0f, programs.top + 8.0f), D2D1::Point2F(programs.right - 9.0f, programs.top + 13.0f), textBrush.Get(), 1.4f);
        g_d2dContext->DrawLine(D2D1::Point2F(programs.right - 9.0f, programs.top + 13.0f), D2D1::Point2F(programs.right - 16.0f, programs.top + 18.0f), textBrush.Get(), 1.4f);

        D2D1_RECT_F settings = ToRectF(g_startSettingsRect);
        g_d2dContext->FillRoundedRectangle(D2D1_ROUNDED_RECT{ settings, 5.0f, 5.0f }, (g_hotStartMenuIndex == -2) ? hotBrush.Get() : itemBrush.Get());
        std::wstring settingsLabel = L"Settings";
        g_d2dContext->DrawText(settingsLabel.c_str(), static_cast<UINT32>(settingsLabel.size()), g_subtitleFormat.Get(), D2D1::RectF(settings.left + 10.0f, settings.top + 6.0f, settings.right - 8.0f, settings.bottom - 4.0f), textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);

        D2D1_RECT_F run = ToRectF(g_startRunRect);
        g_d2dContext->FillRoundedRectangle(D2D1_ROUNDED_RECT{ run, 5.0f, 5.0f }, (g_hotStartMenuIndex == -3) ? hotBrush.Get() : itemBrush.Get());
        std::wstring runLabel = L"Run...";
        g_d2dContext->DrawText(runLabel.c_str(), static_cast<UINT32>(runLabel.size()), g_subtitleFormat.Get(), D2D1::RectF(run.left + 10.0f, run.top + 6.0f, run.right - 8.0f, run.bottom - 4.0f), textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);

        if (!g_programsSubmenuVisible)
        {
            return;
        }

        D2D1_RECT_F submenu = ToRectF(g_programsSubmenuRect);
        D2D1_ROUNDED_RECT roundedSubmenu{ submenu, 8.0f, 8.0f };
        g_d2dContext->FillRoundedRectangle(roundedSubmenu, menuBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), submenu, TexturePattern::Stripes, textureBrush.Get(), textureAccentBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedSubmenu, borderBrush.Get(), 1.0f);

        std::wstring submenuTitle = L"Programs";
        D2D1_RECT_F submenuTitleRect = D2D1::RectF(submenu.left + 12.0f, submenu.top + 10.0f, submenu.right - 12.0f, submenu.top + 32.0f);
        g_d2dContext->DrawText(submenuTitle.c_str(), static_cast<UINT32>(submenuTitle.size()), g_titleFormat.Get(), submenuTitleRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);

        for (size_t i = 0; i < g_startMenuItemRects.size(); ++i)
        {
            int entryIndex = g_startMenuScroll + static_cast<int>(i);
            if (entryIndex < 0 || entryIndex >= static_cast<int>(g_startMenuEntries.size()))
            {
                continue;
            }

            D2D1_RECT_F item = ToRectF(g_startMenuItemRects[i]);
            ID2D1SolidColorBrush* fillBrush = (g_hotStartMenuIndex == entryIndex) ? hotBrush.Get() : itemBrush.Get();
            g_d2dContext->FillRoundedRectangle(D2D1_ROUNDED_RECT{ item, 4.0f, 4.0f }, fillBrush);
            StartMenuEntry& entry = g_startMenuEntries[static_cast<size_t>(entryIndex)];
            ID2D1Bitmap1* iconBitmap = GetStartMenuIconBitmap(entry);
            FLOAT textLeft = item.left + 9.0f;
            if (iconBitmap)
            {
                D2D1_RECT_F iconRect = D2D1::RectF(item.left + 6.0f, item.top + 4.0f, item.left + 22.0f, item.top + 20.0f);
                g_d2dContext->DrawBitmap(iconBitmap, iconRect);
                textLeft = item.left + 28.0f;
            }

            D2D1_RECT_F text = D2D1::RectF(textLeft, item.top + 5.0f, item.right - 8.0f, item.bottom - 3.0f);
            std::wstring const& label = entry.title;
            g_d2dContext->DrawText(label.c_str(), static_cast<UINT32>(label.size()), g_subtitleFormat.Get(), text, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }

        if (g_startMenuEntries.empty())
        {
            std::wstring empty = L"No Start Menu shortcuts found";
            D2D1_RECT_F emptyRect = D2D1::RectF(submenu.left + 12.0f, submenu.top + 42.0f, submenu.right - 12.0f, submenu.top + 66.0f);
            g_d2dContext->DrawText(empty.c_str(), static_cast<UINT32>(empty.size()), g_subtitleFormat.Get(), emptyRect, secondaryTextBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    void DrawSystemStats(RECT const& client)
    {
        RECT footerRect = FooterRect(client);
        if (footerRect.right <= footerRect.left || footerRect.bottom <= footerRect.top)
        {
            return;
        }
        UpdateStartButtonRect(client);

        ComPtr<ID2D1SolidColorBrush> footerBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        ComPtr<ID2D1SolidColorBrush> textureBrush;
        ComPtr<ID2D1SolidColorBrush> textureAccentBrush;
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.headerColor, 0.88f), footerBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.14f), textureBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, 0.10f), textureAccentBrush.GetAddressOf());

        D2D1_RECT_F footer = ToRectF(footerRect);
        D2D1_ROUNDED_RECT roundedFooter{ footer, 8.0f, 8.0f };
        g_d2dContext->FillRoundedRectangle(roundedFooter, footerBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), footer, TexturePattern::Grid, textureBrush.Get(), textureAccentBrush.Get());
        DrawStartButton();

        std::wstring stats = L"CPU " + std::to_wstring(static_cast<int>(g_stats.cpuPercent + 0.5)) +
            L"%   RAM " + std::to_wstring(g_stats.memoryLoad) + L"%";
        if (g_startButtonRect.right + 24 < footerRect.right)
        {
            D2D1_RECT_F textRect = D2D1::RectF(static_cast<FLOAT>(g_startButtonRect.right + 10), footer.top + 7.0f, footer.right - 10.0f, footer.bottom - 6.0f);
            g_d2dContext->DrawText(stats.c_str(), static_cast<UINT32>(stats.size()), g_subtitleFormat.Get(), textRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    void DrawProgramScrollbar()
    {
        if (!g_d2dContext || g_programScrollMaxRows <= 0 || g_programScrollTrackRect.right <= g_programScrollTrackRect.left)
        {
            return;
        }

        ComPtr<ID2D1SolidColorBrush> trackBrush;
        ComPtr<ID2D1SolidColorBrush> thumbBrush;
        ComPtr<ID2D1SolidColorBrush> borderBrush;
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.tileColor, 0.55f), trackBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.80f), thumbBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor, 0.92f), borderBrush.GetAddressOf());

        D2D1_RECT_F track = ToRectF(g_programScrollTrackRect);
        D2D1_ROUNDED_RECT roundedTrack{ track, 4.0f, 4.0f };
        g_d2dContext->FillRoundedRectangle(roundedTrack, trackBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedTrack, borderBrush.Get(), 1.0f);

        D2D1_RECT_F thumb = ToRectF(g_programScrollThumbRect);
        D2D1_ROUNDED_RECT roundedThumb{ thumb, 4.0f, 4.0f };
        g_d2dContext->FillRoundedRectangle(roundedThumb, thumbBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedThumb, borderBrush.Get(), 1.0f);
    }

    void DrawContextMenu()
    {
        if (!g_menuVisible || g_menuProgramIndex < 0 || g_menuProgramIndex >= static_cast<int>(g_programs.size()))
        {
            return;
        }

        ComPtr<ID2D1SolidColorBrush> menuBrush;
        ComPtr<ID2D1SolidColorBrush> itemBrush;
        ComPtr<ID2D1SolidColorBrush> borderBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        ComPtr<ID2D1SolidColorBrush> textureBrush;
        ComPtr<ID2D1SolidColorBrush> textureAccentBrush;
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.backgroundColor, 0.96f), menuBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_menuStopHot ? g_style.selectedTileColor : g_style.tileColor, 0.88f), itemBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor), borderBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.20f), textureBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, 0.14f), textureAccentBrush.GetAddressOf());

        D2D1_RECT_F menu = ToRectF(g_menuRect);
        D2D1_ROUNDED_RECT roundedMenu{ menu, 7.0f, 7.0f };
        g_d2dContext->FillRoundedRectangle(roundedMenu, menuBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), menu, TexturePattern::Stripes, textureBrush.Get(), textureAccentBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedMenu, borderBrush.Get(), 1.0f);

        D2D1_RECT_F stop = ToRectF(g_menuStopRect);
        D2D1_ROUNDED_RECT roundedStop{ stop, 5.0f, 5.0f };
        g_d2dContext->FillRoundedRectangle(roundedStop, itemBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedStop, borderBrush.Get(), 1.0f);

        std::wstring label = L"Stop program";
        D2D1_RECT_F textRect = D2D1::RectF(stop.left + 10.0f, stop.top + 7.0f, stop.right - 10.0f, stop.bottom - 6.0f);
        g_d2dContext->DrawText(label.c_str(), static_cast<UINT32>(label.size()), g_subtitleFormat.Get(), textRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }

    void DrawLoadingScreen(RECT const& client)
    {
        if (!g_d2dContext)
        {
            return;
        }

        ComPtr<ID2D1SolidColorBrush> backgroundBrush;
        ComPtr<ID2D1SolidColorBrush> panelBrush;
        ComPtr<ID2D1SolidColorBrush> borderBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        ComPtr<ID2D1SolidColorBrush> secondaryTextBrush;
        ComPtr<ID2D1SolidColorBrush> barBrush;
        ComPtr<ID2D1SolidColorBrush> barFillBrush;

        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.backgroundColor), backgroundBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.tileColor, 0.96f), panelBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor), borderBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.secondaryTextColor), secondaryTextBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.22f), barBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, 0.92f), barFillBrush.GetAddressOf());

        D2D1_RECT_F clientRect = ToRectF(client);
        g_d2dContext->FillRectangle(clientRect, backgroundBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), clientRect, TexturePattern::Stripes, barBrush.Get(), barFillBrush.Get());

        FLOAT panelWidth = min(420.0f, max(260.0f, static_cast<FLOAT>(client.right - client.left) - 32.0f));
        FLOAT panelHeight = 162.0f;
        FLOAT panelLeft = clientRect.left + ((clientRect.right - clientRect.left) - panelWidth) * 0.5f;
        FLOAT panelTop = clientRect.top + ((clientRect.bottom - clientRect.top) - panelHeight) * 0.5f;
        D2D1_RECT_F panelRect = D2D1::RectF(panelLeft, panelTop, panelLeft + panelWidth, panelTop + panelHeight);
        D2D1_ROUNDED_RECT roundedPanel{ panelRect, 14.0f, 14.0f };
        g_d2dContext->FillRoundedRectangle(roundedPanel, panelBrush.Get());
        g_d2dContext->DrawRoundedRectangle(roundedPanel, borderBrush.Get(), 1.4f);

        std::wstring title = L"Loading SysBar";
        D2D1_RECT_F titleRect = D2D1::RectF(panelRect.left + 18.0f, panelRect.top + 18.0f, panelRect.right - 18.0f, panelRect.top + 46.0f);
        g_d2dContext->DrawText(title.c_str(), static_cast<UINT32>(title.size()), g_headerFormat.Get(), titleRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);

        std::wstring message = g_loadingMessage.empty() ? L"Preparing the interface..." : g_loadingMessage;
        D2D1_RECT_F messageRect = D2D1::RectF(panelRect.left + 18.0f, panelRect.top + 52.0f, panelRect.right - 18.0f, panelRect.top + 82.0f);
        g_d2dContext->DrawText(message.c_str(), static_cast<UINT32>(message.size()), g_subtitleFormat.Get(), messageRect, secondaryTextBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);

        FLOAT barLeft = panelRect.left + 18.0f;
        FLOAT barTop = panelRect.top + 98.0f;
        FLOAT barWidth = panelRect.right - panelRect.left - 36.0f;
        FLOAT barHeight = 16.0f;
        D2D1_RECT_F barRect = D2D1::RectF(barLeft, barTop, barLeft + barWidth, barTop + barHeight);
        D2D1_ROUNDED_RECT roundedBar{ barRect, 8.0f, 8.0f };
        g_d2dContext->FillRoundedRectangle(roundedBar, barBrush.Get());

        FLOAT fillWidth = barWidth * (static_cast<FLOAT>(max(0, min(100, g_loadingProgress))) / 100.0f);
        if (fillWidth > 0.0f)
        {
            D2D1_RECT_F fillRect = D2D1::RectF(barLeft, barTop, barLeft + fillWidth, barTop + barHeight);
            g_d2dContext->FillRoundedRectangle(D2D1_ROUNDED_RECT{ fillRect, 8.0f, 8.0f }, barFillBrush.Get());
        }

        std::wstring percent = std::to_wstring(max(0, min(100, g_loadingProgress))) + L"%";
        D2D1_RECT_F percentRect = D2D1::RectF(panelRect.left + 18.0f, panelRect.top + 118.0f, panelRect.right - 18.0f, panelRect.top + 146.0f);
        g_d2dContext->DrawText(percent.c_str(), static_cast<UINT32>(percent.size()), g_subtitleFormat.Get(), percentRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }

    void DrawWindowChrome(RECT const& client)
    {
        ComPtr<ID2D1SolidColorBrush> backgroundBrush;
        ComPtr<ID2D1SolidColorBrush> headerBrush;
        ComPtr<ID2D1SolidColorBrush> textBrush;
        ComPtr<ID2D1SolidColorBrush> textureBrush;
        ComPtr<ID2D1SolidColorBrush> textureAccentBrush;

        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.backgroundColor), backgroundBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.headerColor), headerBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), textBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureColor, 0.10f), textureBrush.GetAddressOf());
        g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textureAccentColor, 0.07f), textureAccentBrush.GetAddressOf());

        D2D1_RECT_F clientRect = ToRectF(client);
        g_d2dContext->FillRectangle(clientRect, backgroundBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), clientRect, TexturePattern::Stripes, textureBrush.Get(), textureAccentBrush.Get());

        RECT headerRect{ kMargin, kMargin, client.right - kMargin, kHeaderHeight };
        D2D1_RECT_F header = ToRectF(headerRect);
        D2D1_ROUNDED_RECT roundedHeader{ header, 10.0f, 10.0f };
        g_d2dContext->FillRoundedRectangle(roundedHeader, headerBrush.Get());
        DrawTexturePattern(g_d2dContext.Get(), header, TexturePattern::Grid, textureBrush.Get(), textureAccentBrush.Get());

        UpdateTitlebarMenuRect(client);
        if (g_titlebarMenuRect.right > g_titlebarMenuRect.left)
        {
            ComPtr<ID2D1SolidColorBrush> menuBrush;
            ComPtr<ID2D1SolidColorBrush> menuBorderBrush;
            ComPtr<ID2D1SolidColorBrush> menuGlyphBrush;
            g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.tileColor, 0.88f), menuBrush.GetAddressOf());
            g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.borderColor), menuBorderBrush.GetAddressOf());
            g_d2dContext->CreateSolidColorBrush(ToColorF(g_style.textColor), menuGlyphBrush.GetAddressOf());

            D2D1_RECT_F menuRect = ToRectF(g_titlebarMenuRect);
            D2D1_ROUNDED_RECT roundedMenu{ menuRect, 5.0f, 5.0f };
            g_d2dContext->FillRoundedRectangle(roundedMenu, menuBrush.Get());
            g_d2dContext->DrawRoundedRectangle(roundedMenu, menuBorderBrush.Get(), 1.0f);

            FLOAT centerX = (menuRect.left + menuRect.right) * 0.5f;
            FLOAT centerY = (menuRect.top + menuRect.bottom) * 0.5f;
            D2D1_ELLIPSE ring = D2D1::Ellipse(D2D1::Point2F(centerX, centerY), 5.5f, 5.5f);
            g_d2dContext->DrawEllipse(ring, menuGlyphBrush.Get(), 1.2f);

            for (int i = 0; i < 6; ++i)
            {
                FLOAT angle = static_cast<FLOAT>(i) * 1.04719755f;
                FLOAT innerRadius = 4.8f;
                FLOAT outerRadius = 7.2f;
                FLOAT innerX = centerX + cosf(angle) * innerRadius;
                FLOAT innerY = centerY + sinf(angle) * innerRadius;
                FLOAT outerX = centerX + cosf(angle) * outerRadius;
                FLOAT outerY = centerY + sinf(angle) * outerRadius;
                g_d2dContext->DrawLine(D2D1::Point2F(innerX, innerY), D2D1::Point2F(outerX, outerY), menuGlyphBrush.Get(), 1.1f);
            }
        }

        std::wstring title = L"Running Programs  (" + std::to_wstring(g_gridRows) + L"x" + std::to_wstring(g_gridCols) + L")";
        FLOAT titleRight = static_cast<FLOAT>(max(static_cast<LONG>(header.left + 120.0f), g_titlebarMenuRect.left - 4));
        D2D1_RECT_F titleRect = D2D1::RectF(header.left + 8.0f, header.top + 7.0f, titleRight, header.bottom - 7.0f);
        g_d2dContext->DrawText(title.c_str(), static_cast<UINT32>(title.size()), g_headerFormat.Get(), titleRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }

    bool PickStyleColor(HWND hwnd, COLORREF& color)
    {
        CHOOSECOLORW chooseColor{};
        chooseColor.lStructSize = sizeof(chooseColor);
        chooseColor.hwndOwner = hwnd;
        chooseColor.rgbResult = color;
        chooseColor.lpCustColors = g_customColors;
        chooseColor.Flags = CC_FULLOPEN | CC_RGBINIT;

        if (ChooseColorW(&chooseColor))
        {
            color = chooseColor.rgbResult;
            return true;
        }

        return false;
    }

    void BuildTitlebarMenu(HMENU menu)
    {
        AppendMenuW(menu, MF_STRING | (g_style.iconOnly ? MF_CHECKED : MF_UNCHECKED), kMenuToggleIconOnly, L"Icon Only");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

        HMENU resetMenu = CreatePopupMenu();
        AppendMenuW(resetMenu, MF_STRING, kMenuResetIcons, L"Reset Icons");
        AppendMenuW(resetMenu, MF_STRING, kMenuResetColors, L"Reset Colors");
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(resetMenu), L"Reset");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

        HMENU themeMenu = CreatePopupMenu();
        for (ThemePreset const& preset : g_themePresets)
        {
            AppendMenuW(themeMenu, MF_STRING, preset.id, preset.name);
        }
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(themeMenu), L"Themes");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

        HMENU colorMenu = CreatePopupMenu();
        AppendMenuW(colorMenu, MF_STRING, kMenuColorBackground, L"Background");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorHeader, L"Header");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorTile, L"Tile");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorSelectedTile, L"Selected Tile");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorBorder, L"Border");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorText, L"Text");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorSecondaryText, L"Secondary Text");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorTexture, L"Texture");
        AppendMenuW(colorMenu, MF_STRING, kMenuColorTextureAccent, L"Texture Accent");

        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(colorMenu), L"Colors");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

        HMENU sizeMenu = CreatePopupMenu();
        for (int size = kMinIconSize; size <= kMaxIconSize; size += 16)
        {
            UINT flags = MF_STRING;
            if (size == g_style.iconSize)
            {
                flags |= MF_CHECKED;
            }
            std::wstring label = std::to_wstring(size) + L"x" + std::to_wstring(size);
            AppendMenuW(sizeMenu, flags, kMenuIconSizeBase + static_cast<UINT>(size), label.c_str());
        }

        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sizeMenu), L"Icon Size");
    }

    void ShowTitlebarMenu(HWND hwnd)
    {
        HMENU menu = CreatePopupMenu();
        if (!menu)
        {
            return;
        }

        BuildTitlebarMenu(menu);
        SetForegroundWindow(hwnd);
        POINT anchor{ g_titlebarMenuRect.left, g_titlebarMenuRect.bottom };
        ClientToScreen(hwnd, &anchor);
        int selection = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTBUTTON, anchor.x, anchor.y, 0, hwnd, nullptr);
        DestroyMenu(menu);
        PostMessageW(hwnd, WM_NULL, 0, 0);

        if (selection == static_cast<int>(kMenuToggleIconOnly))
        {
            g_style.iconOnly = !g_style.iconOnly;
            LayoutControls(hwnd);
            return;
        }

        if (selection == static_cast<int>(kMenuResetIcons))
        {
            ResetIconSettings(hwnd);
            return;
        }

        if (selection == static_cast<int>(kMenuResetColors))
        {
            ResetColorSettings(hwnd);
            return;
        }

        for (ThemePreset const& preset : g_themePresets)
        {
            if (selection == static_cast<int>(preset.id))
            {
                ApplyTheme(hwnd, preset);
                return;
            }
        }

        auto pickAndRefresh = [&](COLORREF& target)
        {
            if (PickStyleColor(hwnd, target))
            {
                InvalidateRect(hwnd, nullptr, FALSE);
                RefreshPrograms(hwnd);
            }
        };

        switch (selection)
        {
        case static_cast<int>(kMenuColorBackground):
            pickAndRefresh(g_style.backgroundColor);
            return;
        case static_cast<int>(kMenuColorHeader):
            pickAndRefresh(g_style.headerColor);
            return;
        case static_cast<int>(kMenuColorTile):
            pickAndRefresh(g_style.tileColor);
            return;
        case static_cast<int>(kMenuColorSelectedTile):
            pickAndRefresh(g_style.selectedTileColor);
            return;
        case static_cast<int>(kMenuColorBorder):
            pickAndRefresh(g_style.borderColor);
            return;
        case static_cast<int>(kMenuColorText):
            pickAndRefresh(g_style.textColor);
            return;
        case static_cast<int>(kMenuColorSecondaryText):
            pickAndRefresh(g_style.secondaryTextColor);
            return;
        case static_cast<int>(kMenuColorTexture):
            pickAndRefresh(g_style.textureColor);
            return;
        case static_cast<int>(kMenuColorTextureAccent):
            pickAndRefresh(g_style.textureAccentColor);
            return;
        default:
            break;
        }

        if (selection >= static_cast<int>(kMenuIconSizeBase + kMinIconSize) && selection <= static_cast<int>(kMenuIconSizeBase + kMaxIconSize))
        {
            int newSize = selection - static_cast<int>(kMenuIconSizeBase);
            if (newSize >= kMinIconSize && newSize <= kMaxIconSize)
            {
                g_style.iconSize = newSize;
                InvalidateRect(hwnd, nullptr, FALSE);
                RefreshPrograms(hwnd);
                LayoutControls(hwnd);
            }
        }
    }

    void Render(HWND hwnd)
    {
        if (FAILED(EnsureDirectXResources(hwnd)) || !g_d2dContext || !g_swapChain)
        {
            return;
        }

        RECT client{};
        GetClientRect(hwnd, &client);

        g_d2dContext->BeginDraw();
        g_d2dContext->Clear(ToColorF(g_style.backgroundColor));
        if (g_loadingVisible)
        {
            DrawLoadingScreen(client);
            HRESULT loadingHr = g_d2dContext->EndDraw();
            if (loadingHr == D2DERR_RECREATE_TARGET)
            {
                DiscardDeviceResources();
                return;
            }

            HRESULT loadingPresentHr = g_swapChain->Present(1, 0);
            if (loadingPresentHr == DXGI_ERROR_DEVICE_REMOVED || loadingPresentHr == DXGI_ERROR_DEVICE_RESET)
            {
                DiscardDeviceResources();
            }
            return;
        }

        DrawWindowChrome(client);

        for (size_t i = 0; i < g_tileRects.size() && i < g_closeRects.size() && i < g_visibleProgramIndices.size(); ++i)
        {
            int programIndex = g_visibleProgramIndices[i];
            if (programIndex < 0 || programIndex >= static_cast<int>(g_programs.size()))
            {
                continue;
            }
            DrawTileContents(
                g_tileRects[i],
                g_closeRects[i],
                g_programs[static_cast<size_t>(programIndex)],
                g_pressedIndex == programIndex,
                g_hotIndex == programIndex,
                g_hotCloseIndex == programIndex,
                g_pressedCloseIndex == programIndex);
        }
        DrawRipples();
        DrawProgramScrollbar();
        DrawSystemStats(client);
        DrawStartMenu();
        DrawContextMenu();

        HRESULT hr = g_d2dContext->EndDraw();
        if (hr == D2DERR_RECREATE_TARGET)
        {
            DiscardDeviceResources();
            return;
        }

        hr = g_swapChain->Present(1, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        {
            DiscardDeviceResources();
        }
    }

    void AutoAdjustGridForSize(HWND hwnd)
    {
        RECT client{};
        GetClientRect(hwnd, &client);

        int gridTop = GridTop();
        int availableWidth = (client.right - client.left) - (kMargin * 2);
        int availableHeight = FooterTop(client) - gridTop - kMargin;
        if (availableWidth <= 0 || availableHeight <= 0)
        {
            return;
        }

        int oldRows = g_gridRows;
        int oldCols = g_gridCols;

        int targetTileSize = GetTargetTileSize();
        int autoCols = (availableWidth + kGridGap) / (targetTileSize + kGridGap);
        int autoRows = (availableHeight + kGridGap) / (targetTileSize + kGridGap);

        g_gridCols = min(kMaxGridCols, max(kMinGridCols, autoCols));
        g_gridRows = min(kMaxGridRows, max(kMinGridRows, autoRows));

        if (g_gridRows != oldRows || g_gridCols != oldCols)
        {
            RefreshPrograms(hwnd);
        }
    }

    BOOL CALLBACK EnumWindowsForPrograms(HWND hwnd, LPARAM lParam)
    {
        auto* ctx = reinterpret_cast<EnumContext*>(lParam);
        if (!ctx)
        {
            return TRUE;
        }

        if (!IsWindowVisible(hwnd) || hwnd == g_mainWindow)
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
        std::wstring displayName = GetProgramDisplayName(imagePath, exeName);

        ProgramEntry entry;
        entry.window = hwnd;
        entry.processId = pid;
        entry.title = displayName;
        entry.exeName = GetProgramSubtitle(imagePath, displayName);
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
            if (item.icon)
            {
                DestroyIcon(item.icon);
                item.icon = nullptr;
            }
            item.iconBitmap.Reset();
        }

        g_programs.clear();
        g_tileRects.clear();
        g_closeRects.clear();
        g_visibleProgramIndices.clear();
        g_ripples.clear();
    }

    void LayoutProgramTiles(HWND hwnd)
    {
        RECT client{};
        GetClientRect(hwnd, &client);
        g_tileRects.clear();
        g_closeRects.clear();
        g_visibleProgramIndices.clear();
        g_programScrollTrackRect = RECT{};
        g_programScrollThumbRect = RECT{};
        g_programTotalRows = 0;
        g_programVisibleRows = 0;
        g_programScrollMaxRows = 0;

        int gridTop = GridTop();
        int availableWidth = (client.right - client.left) - (kMargin * 2);
        int availableHeight = FooterTop(client) - gridTop - kMargin;
        if (availableWidth <= 0 || availableHeight <= 0)
        {
            return;
        }

        int count = static_cast<int>(g_programs.size());
        if (count <= 0)
        {
            return;
        }

        int cols = min(max(1, g_gridCols), count);
        int totalRows = (count + cols - 1) / cols;
        int visibleRows = min(max(1, g_gridRows), totalRows);
        bool needsScrollbar = totalRows > visibleRows;
        int contentWidth = availableWidth - (needsScrollbar ? (kProgramScrollbarWidth + kGridGap) : 0);
        int cellWidth = (contentWidth - (kGridGap * (cols - 1))) / cols;
        int cellHeight = (availableHeight - (kGridGap * (visibleRows - 1))) / visibleRows;
        int tileSide = max(1, min(cellWidth, cellHeight));
        int startX = kMargin;
        int startY = gridTop;
        int maxScrollRows = max(0, totalRows - visibleRows);
        g_programScrollRow = min(max(0, g_programScrollRow), maxScrollRows);
        g_programTotalRows = totalRows;
        g_programVisibleRows = visibleRows;
        g_programScrollMaxRows = maxScrollRows;

        if (needsScrollbar)
        {
            int trackLeft = client.right - kMargin - kProgramScrollbarWidth;
            int trackTop = startY;
            int trackBottom = min(FooterTop(client) - kMargin, startY + (visibleRows * tileSide) + ((visibleRows - 1) * kGridGap));
            g_programScrollTrackRect = RECT{ trackLeft, trackTop, trackLeft + kProgramScrollbarWidth, trackBottom };

            int trackHeight = max(1, g_programScrollTrackRect.bottom - g_programScrollTrackRect.top);
            int thumbHeight = max(kProgramScrollbarThumbMinHeight, (trackHeight * visibleRows) / max(1, totalRows));
            thumbHeight = min(trackHeight, thumbHeight);
            int thumbTravel = max(0, trackHeight - thumbHeight);
            int thumbTop = g_programScrollTrackRect.top;
            if (maxScrollRows > 0)
            {
                thumbTop += (thumbTravel * g_programScrollRow) / maxScrollRows;
            }
            g_programScrollThumbRect = RECT{ g_programScrollTrackRect.left, thumbTop, g_programScrollTrackRect.right, thumbTop + thumbHeight };
        }

        int startIndex = g_programScrollRow * cols;
        int visibleCount = min(count - startIndex, visibleRows * cols);
        g_tileRects.resize(static_cast<size_t>(visibleCount));
        g_closeRects.resize(static_cast<size_t>(visibleCount));
        g_visibleProgramIndices.resize(static_cast<size_t>(visibleCount));

        for (int i = 0; i < visibleCount; ++i)
        {
            int programIndex = startIndex + i;
            int row = i / cols;
            int col = i % cols;
            int x = startX + (col * (tileSide + kGridGap));
            int y = startY + (row * (tileSide + kGridGap));
            g_tileRects[static_cast<size_t>(i)] = RECT{ x, y, x + tileSide, y + tileSide };
            g_closeRects[static_cast<size_t>(i)] = RECT{
                x + tileSide - kCloseButtonSize - 5,
                y + 5,
                x + tileSide - 5,
                y + 5 + kCloseButtonSize
            };
            g_visibleProgramIndices[static_cast<size_t>(i)] = programIndex;
        }
    }

    int HitTestCloseButton(POINT point)
    {
        for (size_t i = 0; i < g_closeRects.size(); ++i)
        {
            if (PtInRect(&g_closeRects[i], point))
            {
                return (i < g_visibleProgramIndices.size()) ? g_visibleProgramIndices[i] : -1;
            }
        }

        return -1;
    }

    int HitTestTile(POINT point)
    {
        for (size_t i = 0; i < g_tileRects.size(); ++i)
        {
            if (PtInRect(&g_tileRects[i], point))
            {
                return (i < g_visibleProgramIndices.size()) ? g_visibleProgramIndices[i] : -1;
            }
        }

        return -1;
    }

    void ForceTerminateProgram(size_t index)
    {
        if (index >= g_programs.size())
        {
            return;
        }

        DWORD pid = g_programs[index].processId;
        if (pid == 0)
        {
            return;
        }

        HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (hProcess)
        {
            TerminateProcess(hProcess, 1);
            CloseHandle(hProcess);
            PlaySoundW(L"SystemHand", nullptr, SND_ALIAS | SND_ASYNC);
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

    void CloseProgramWindow(HWND target)
    {
        if (IsWindow(target))
        {
            PostMessageW(target, WM_CLOSE, 0, 0);
        }
    }

    void HideContextMenu(HWND hwnd)
    {
        if (g_menuVisible)
        {
            g_menuVisible = false;
            g_menuProgramIndex = -1;
            g_menuStopHot = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateAnimationTimer(hwnd);
        }
    }

    void ShowContextMenu(HWND hwnd, int programIndex, POINT point)
    {
        if (programIndex < 0 || programIndex >= static_cast<int>(g_programs.size()))
        {
            HideContextMenu(hwnd);
            return;
        }

        RECT client{};
        GetClientRect(hwnd, &client);
        constexpr int menuWidth = 148;
        constexpr int menuHeight = 46;
        int left = min(max(kMargin, point.x), max(kMargin, client.right - menuWidth - kMargin));
        int top = min(max(kMargin, point.y), max(kMargin, client.bottom - menuHeight - kMargin));

        g_menuVisible = true;
        g_menuProgramIndex = programIndex;
        g_menuRect = RECT{ left, top, left + menuWidth, top + menuHeight };
        g_menuStopRect = RECT{ left + 6, top + 6, left + menuWidth - 6, top + menuHeight - 6 };
        g_menuStopHot = PtInRect(&g_menuStopRect, point) != FALSE;
        InvalidateRect(hwnd, nullptr, FALSE);
        UpdateAnimationTimer(hwnd);
    }

    void HideStartMenu(HWND hwnd)
    {
        if (g_startMenuVisible)
        {
            g_startMenuVisible = false;
            g_programsSubmenuVisible = false;
            g_hotStartMenuIndex = -1;
            g_startMenuItemRects.clear();
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateAnimationTimer(hwnd);
        }
    }

    void ShowStartMenu(HWND hwnd)
    {
        HideContextMenu(hwnd);
        if (g_startMenuEntries.empty())
        {
            LoadStartMenuEntries();
        }

        g_startMenuVisible = true;
        g_programsSubmenuVisible = false;
        g_hotStartMenuIndex = -1;
        UpdateStartMenuLayout(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        UpdateAnimationTimer(hwnd);
    }

    void ToggleStartMenu(HWND hwnd)
    {
        if (g_startMenuVisible)
        {
            HideStartMenu(hwnd);
        }
        else
        {
            ShowStartMenu(hwnd);
        }
    }

    void LaunchStartMenuEntry(HWND hwnd, int index)
    {
        if (index < 0 || index >= static_cast<int>(g_startMenuEntries.size()))
        {
            return;
        }

        PlaySoundW(L"SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC);
        ShellExecuteW(hwnd, L"open", g_startMenuEntries[static_cast<size_t>(index)].path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        HideStartMenu(hwnd);
    }

    void LaunchSettings(HWND hwnd)
    {
        PlaySoundW(L"SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC);
        ShellExecuteW(hwnd, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
        HideStartMenu(hwnd);
    }

    void LaunchRunDialog(HWND hwnd)
    {
        PlaySoundW(L"SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC);
        ShellExecuteW(hwnd, L"open", L"rundll32.exe", L"shell32.dll,#61", nullptr, SW_SHOWNORMAL);
        HideStartMenu(hwnd);
    }

    void RefreshPrograms(HWND hwnd)
    {
        ClearPrograms();
        g_programs = GetRunningPrograms();

        g_hotIndex = -1;
        g_hotCloseIndex = -1;
        g_pressedIndex = -1;
        g_pressedCloseIndex = -1;
        g_menuVisible = false;
        g_menuProgramIndex = -1;
        g_menuStopHot = false;
        g_startMenuVisible = false;
        g_programsSubmenuVisible = false;
        g_hotStartMenuIndex = -1;
        g_programScrollRow = 0;
        LayoutProgramTiles(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void BeginLoadingSequence(HWND hwnd)
    {
        g_loadingVisible = true;
        g_loadingStage = 0;
        g_loadingProgress = 0;
        g_loadingMessage = L"Preparing window resources...";
        InvalidateRect(hwnd, nullptr, FALSE);
        UpdateWindow(hwnd);
        SetTimer(hwnd, kLoadingTimerId, kLoadingMs, nullptr);
    }

    void AdvanceLoadingSequence(HWND hwnd)
    {
        switch (g_loadingStage)
        {
        case 0:
            g_loadingProgress = 25;
            g_loadingMessage = L"Preparing interface...";
            break;

        case 1:
            LoadStartMenuEntries();
            g_loadingProgress = 50;
            g_loadingMessage = L"Collecting Start Menu entries...";
            break;

        case 2:
            UpdateSystemStats();
            g_loadingProgress = 75;
            g_loadingMessage = L"Sampling system stats...";
            break;

        case 3:
            RefreshPrograms(hwnd);
            LayoutControls(hwnd);
            g_loadingProgress = 100;
            g_loadingMessage = L"Finishing up...";
            break;

        default:
            g_loadingVisible = false;
            g_loadingProgress = 100;
            g_loadingMessage.clear();
            KillTimer(hwnd, kLoadingTimerId);
            SetTimer(hwnd, kRefreshTimerId, kRefreshMs, nullptr);
            SetTimer(hwnd, kStatsTimerId, kStatsMs, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }

        ++g_loadingStage;
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void LayoutControls(HWND hwnd)
    {
        AutoAdjustGridForSize(hwnd);
        LayoutProgramTiles(hwnd);
        RECT client{};
        GetClientRect(hwnd, &client);
        UpdateStartButtonRect(client);
        UpdateTitlebarMenuRect(client);
        if (g_startMenuVisible)
        {
            UpdateStartMenuLayout(hwnd);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void ScrollStartMenu(HWND hwnd, int direction)
    {
        if (!g_startMenuVisible || !g_programsSubmenuVisible || direction == 0)
        {
            return;
        }

        int previousScroll = g_startMenuScroll;
        g_startMenuScroll = max(0, g_startMenuScroll + direction);
        if (g_startMenuScroll != previousScroll)
        {
            UpdateStartMenuLayout(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    }

    void ScrollPrograms(HWND hwnd, int directionRows)
    {
        if (directionRows == 0 || g_programScrollMaxRows <= 0)
        {
            return;
        }

        int previousRow = g_programScrollRow;
        g_programScrollRow = min(max(0, g_programScrollRow + directionRows), g_programScrollMaxRows);
        if (g_programScrollRow != previousRow)
        {
            LayoutProgramTiles(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateAnimationTimer(hwnd);
        }
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        g_mainWindow = hwnd;
        LoadGridConfiguration();
        LoadStyleConfiguration();
        BeginLoadingSequence(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_GETMINMAXINFO:
    {
        auto* minMaxInfo = reinterpret_cast<MINMAXINFO*>(lParam);
        if (minMaxInfo)
        {
            DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
            DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
            SIZE minClient = GridClientSize(kMinGridRows, kMinGridCols, kMinTileSize);
            SIZE minWindow = WindowSizeForClient(minClient, style, exStyle);
            minMaxInfo->ptMinTrackSize.x = minWindow.cx;
            minMaxInfo->ptMinTrackSize.y = minWindow.cy;
        }
        return 0;
    }

    case WM_SIZE:
        HideContextMenu(hwnd);
        if (g_swapChain)
        {
            CreateWindowSizeResources(hwnd);
        }
        LayoutControls(hwnd);
        return 0;

    case WM_TIMER:
        if (wParam == kLoadingTimerId)
        {
            if (g_loadingVisible)
            {
                AdvanceLoadingSequence(hwnd);
            }
            return 0;
        }

        if (wParam == kRefreshTimerId)
        {
            // Do not refresh while any menu is open — RefreshPrograms resets
            // all menu state, which would close the start menu mid-interaction.
            if (!g_menuVisible && !g_startMenuVisible)
            {
                RefreshPrograms(hwnd);
            }
        }
        else if (wParam == kAnimationTimerId)
        {
            if (!UpdateRippleEffects(hwnd))
            {
                KillTimer(hwnd, kAnimationTimerId);
            }
            else
            {
                UpdateAnimationTimer(hwnd);
            }
        }
        else if (wParam == kStatsTimerId)
        {
            UpdateSystemStats();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_MOUSEMOVE:
        if (g_loadingVisible)
        {
            return 0;
        }

    {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (g_startMenuVisible)
        {
            int hotStartIndex = -1;
            if (PtInRect(&g_startProgramsRect, point))
            {
                hotStartIndex = -4;
            }
            else if (PtInRect(&g_startSettingsRect, point))
            {
                hotStartIndex = -2;
            }
            else if (PtInRect(&g_startRunRect, point))
            {
                hotStartIndex = -3;
            }
            else if (g_programsSubmenuVisible && PtInRect(&g_programsSubmenuRect, point))
            {
                hotStartIndex = HitTestStartMenuProgram(point);
            }

            if (hotStartIndex != g_hotStartMenuIndex)
            {
                g_hotStartMenuIndex = hotStartIndex;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }

        bool menuStopHot = g_menuVisible && PtInRect(&g_menuStopRect, point);
        if (menuStopHot != g_menuStopHot)
        {
            g_menuStopHot = menuStopHot;
            InvalidateRect(hwnd, nullptr, FALSE);
        }

        // Only hit-test tiles when no overlay menu is open, so tiles do not
        // glow through the menu and the animation timer does not run behind it.
        int hotCloseIndex = (!g_startMenuVisible && !g_menuVisible) ? HitTestCloseButton(point) : -1;
        int hotIndex = (!g_startMenuVisible && !g_menuVisible)
            ? ((hotCloseIndex == -1) ? HitTestTile(point) : hotCloseIndex)
            : -1;
        if (hotIndex != g_hotIndex || hotCloseIndex != g_hotCloseIndex)
        {
            g_hotIndex = hotIndex;
            g_hotCloseIndex = hotCloseIndex;
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateAnimationTimer(hwnd);
        }

        if (!g_trackingMouse)
        {
            TRACKMOUSEEVENT track{};
            track.cbSize = sizeof(track);
            track.dwFlags = TME_LEAVE;
            track.hwndTrack = hwnd;
            if (TrackMouseEvent(&track))
            {
                g_trackingMouse = true;
            }
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_trackingMouse = false;
        if (g_hotIndex != -1 || g_hotCloseIndex != -1 || g_menuStopHot)
        {
            g_hotIndex = -1;
            g_hotCloseIndex = -1;
            g_menuStopHot = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateAnimationTimer(hwnd);
        }
        return 0;

    case WM_LBUTTONDOWN:
        if (g_loadingVisible)
        {
            return 0;
        }

    {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (PtInRect(&g_titlebarMenuRect, point))
        {
            ShowTitlebarMenu(hwnd);
            return 0;
        }
        if (PtInRect(&g_startButtonRect, point))
        {
            ToggleStartMenu(hwnd);
            return 0;
        }

        if (g_startMenuVisible)
        {
            if (PtInRect(&g_startProgramsRect, point))
            {
                g_programsSubmenuVisible = !g_programsSubmenuVisible;
                UpdateStartMenuLayout(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (PtInRect(&g_startSettingsRect, point))
            {
                LaunchSettings(hwnd);
                return 0;
            }
            if (PtInRect(&g_startRunRect, point))
            {
                LaunchRunDialog(hwnd);
                return 0;
            }

            int startProgramIndex = HitTestStartMenuProgram(point);
            if (startProgramIndex != -1)
            {
                LaunchStartMenuEntry(hwnd, startProgramIndex);
                return 0;
            }

            HideStartMenu(hwnd);
            return 0;
        }

        if (g_menuVisible)
        {
            if (PtInRect(&g_menuStopRect, point) && g_menuProgramIndex >= 0 && g_menuProgramIndex < static_cast<int>(g_programs.size()))
            {
                PlaySoundW(L"SystemHand", nullptr, SND_ALIAS | SND_ASYNC);
                CloseProgramWindow(g_programs[static_cast<size_t>(g_menuProgramIndex)].window);
                HideContextMenu(hwnd);
                RefreshPrograms(hwnd);
                return 0;
            }

            HideContextMenu(hwnd);
            return 0;
        }

        g_pressedCloseIndex = HitTestCloseButton(point);
        g_pressedIndex = (g_pressedCloseIndex == -1) ? HitTestTile(point) : g_pressedCloseIndex;
        if (g_pressedIndex != -1 || g_pressedCloseIndex != -1)
        {
            if (g_pressedCloseIndex == -1)
            {
                AddRipple(hwnd, g_pressedIndex, point);
            }
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_RBUTTONUP:
        if (g_loadingVisible)
        {
            return 0;
        }

    {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        HideStartMenu(hwnd);
        int closeIndex = HitTestCloseButton(point);
        int tileIndex = (closeIndex == -1) ? HitTestTile(point) : closeIndex;
        if (tileIndex != -1 && tileIndex < static_cast<int>(g_programs.size()))
        {
            ShowContextMenu(hwnd, tileIndex, point);
        }
        else
        {
            HideContextMenu(hwnd);
        }
        return 0;
    }

    case WM_MOUSEWHEEL:
        if (g_loadingVisible)
        {
            return 0;
        }

    {
        POINT screenPoint{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        POINT clientPoint = screenPoint;
        ScreenToClient(hwnd, &clientPoint);

        if (g_startMenuVisible && g_programsSubmenuVisible)
        {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (PtInRect(&g_programsSubmenuRect, clientPoint))
            {
                int direction = (delta > 0) ? -3 : 3;
                ScrollStartMenu(hwnd, direction);
                return 0;
            }
        }

        if (!g_menuVisible && !g_startMenuVisible && g_programScrollMaxRows > 0)
        {
            RECT client{};
            GetClientRect(hwnd, &client);
            RECT programArea{ kMargin, GridTop(), client.right - kMargin, FooterTop(client) };
            if (PtInRect(&programArea, clientPoint))
            {
                int steps = GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
                if (steps != 0)
                {
                    ScrollPrograms(hwnd, -steps);
                    return 0;
                }
            }
        }
        break;
    }

    case WM_LBUTTONUP:
        if (g_loadingVisible)
        {
            return 0;
        }

    {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int releasedCloseIndex = HitTestCloseButton(point);
        int releasedIndex = HitTestTile(point);
        int pressedIndex = g_pressedIndex;
        int pressedCloseIndex = g_pressedCloseIndex;
        if (GetCapture() == hwnd)
        {
            ReleaseCapture();
        }
        g_pressedIndex = -1;
        g_pressedCloseIndex = -1;
        InvalidateRect(hwnd, nullptr, FALSE);

        if (pressedCloseIndex != -1 && pressedCloseIndex == releasedCloseIndex && releasedCloseIndex < static_cast<int>(g_programs.size()))
        {
            CloseProgramWindow(g_programs[static_cast<size_t>(releasedCloseIndex)].window);
            RefreshPrograms(hwnd);
            return 0;
        }

        if (pressedCloseIndex == -1 && pressedIndex != -1 && pressedIndex == releasedIndex && releasedIndex < static_cast<int>(g_programs.size()))
        {
            PlaySoundW(L"SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC);
            ActivateProgramWindow(g_programs[static_cast<size_t>(releasedIndex)].window);
        }
        return 0;
    }

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT)
        {
            SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW((g_hotIndex != -1 || g_hotCloseIndex != -1) ? 32649 : 32512)));
            return TRUE;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);

    case WM_PAINT:
    {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd, &ps);
        Render(hwnd);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, kRefreshTimerId);
        KillTimer(hwnd, kAnimationTimerId);
        KillTimer(hwnd, kStatsTimerId);
        ClearPrograms();
        DiscardDeviceResources();
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow)
{
    HRESULT coInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    const wchar_t kClassName[] = L"Win32SysBarClass";
    g_bigIcon = CreateBarIcon(32);
    g_smallIcon = CreateBarIcon(16);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kClassName;
    wc.hIcon = g_bigIcon;
    wc.hIconSm = g_smallIcon;

    if (!RegisterClassExW(&wc))
    {
        if (SUCCEEDED(coInit))
        {
            CoUninitialize();
        }
        return 1;
    }

    DWORD windowStyle = WS_OVERLAPPEDWINDOW | WS_THICKFRAME | WS_MAXIMIZEBOX;
    DWORD windowExStyle = WS_EX_TOPMOST;
    SIZE defaultClient = GridClientSize(kDefaultGridRows, kDefaultGridCols, max(kMinTileSize, kDefaultIconSize + 48));
    SIZE defaultWindow = WindowSizeForClient(defaultClient, windowStyle, windowExStyle);

    HWND hwnd = CreateWindowExW(
        windowExStyle,
        kClassName,
        L"System Bar - Running Programs",
        windowStyle,
        0,
        0,
        defaultWindow.cx,
        defaultWindow.cy,
        nullptr,
        nullptr,
        hInstance,
        nullptr);

    if (!hwnd)
    {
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
        if (SUCCEEDED(coInit))
        {
            CoUninitialize();
        }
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
    ClearStartMenuEntries();
    if (SUCCEEDED(coInit))
    {
        CoUninitialize();
    }

    return static_cast<int>(msg.wParam);
}
