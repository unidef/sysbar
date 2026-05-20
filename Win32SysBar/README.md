# Win32SysBar

A pure Win32 Visual C++ program that shows running programs in a vertical bar.

## Screenshot

![SysBar loading screen](assets/screenshot.png)

## Open In Visual Studio

1. Open [Win32SysBar.sln](Win32SysBar.sln) in Visual Studio 2022.
2. Set configuration to `Debug` (or `Release`) and platform to `Win32` or `x64`.
3. Press `F5` to build and run.

## Build (Developer Command Prompt for VS)

```bat
cd /d c:\Users\jmaha\Developer\sysbar\Win32SysBar
cl /EHsc /DUNICODE /D_UNICODE /std:c++17 main.cpp /link user32.lib gdi32.lib shell32.lib d3d11.lib dxgi.lib d2d1.lib dwrite.lib ole32.lib windowscodecs.lib
```

## Run

```bat
main.exe
```

## Environment Configuration

- `SYSBAR_GRID_ROWS` and `SYSBAR_GRID_COLS`: override the default 3x4 grid.
- `SYSBAR_ICON_SIZE`: icon size in pixels. Default is `32`.
- `SYSBAR_ICON_TEXTURE`: icon texture pattern. Supported values: `stripes`, `grid`, `dots`.
- `SYSBAR_TILE_COLOR`: tile base color as `R,G,B` or `#RRGGBB`.
- `SYSBAR_SELECTED_TILE_COLOR`: pressed tile color as `R,G,B` or `#RRGGBB`.
- `SYSBAR_TEXTURE_COLOR`: primary texture color as `R,G,B` or `#RRGGBB`.
- `SYSBAR_TEXTURE_ACCENT_COLOR`: secondary texture color as `R,G,B` or `#RRGGBB`.
- `SYSBAR_ICON_ONLY`: set to `1`, `true`, `yes`, or `on` to hide tile text and show icons only.

## Notes

- The app renders through a Direct3D 11 swap chain. Direct2D/DirectWrite are layered on that Direct3D surface for shapes and text.
- `explorer.exe` is shown as `File Explorer`.
- `edge.exe` and `msedge.exe` are shown as `Internet Explorer`.
- The app creates a narrow, top-most vertical window on the left side of the screen.
- It refreshes the process list every 2 seconds.
- Process names are deduplicated and sorted alphabetically.
- The Start Menu's `Programs` item opens the submenu on click instead of hover.
- The app uses a custom generated icon for the title bar and taskbar button.
