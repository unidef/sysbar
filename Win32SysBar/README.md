# Win32SysBar

A pure Win32 Visual C++ program that shows running programs in a vertical bar.

## Open In Visual Studio

1. Open [Win32SysBar.sln](Win32SysBar.sln) in Visual Studio 2022.
2. Set configuration to `Debug` (or `Release`) and platform to `Win32` or `x64`.
3. Press `F5` to build and run.

## Build (Developer Command Prompt for VS)

```bat
cd /d c:\Users\jmaha\Developer\sysbar\Win32SysBar
cl /EHsc /DUNICODE /D_UNICODE /std:c++17 main.cpp /link user32.lib gdi32.lib
```

## Run

```bat
main.exe
```

## Notes

- The app creates a narrow, top-most vertical window on the left side of the screen.
- It refreshes the process list every 2 seconds.
- Process names are deduplicated and sorted alphabetically.
- The app uses a custom generated icon for the title bar and taskbar button.
