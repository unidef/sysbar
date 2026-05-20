# WindowsFormsSysBar

Windows Forms version of SysBar using .NET.

## What This Version Adds

- Uses Windows Forms instead of WinUI 3/XAML.
- Resizable desktop window.
- Configurable grid (`Rows x Columns`) from the toolbar.
- Running programs shown as buttons.
- Click a button to bring the program window to front.

## Run

1. Open a terminal in this folder.
2. Run `dotnet run`.

## Notes

- Program discovery uses top-level visible windows rather than background processes.
- Button labels use the process executable name, with the window title shown when available.
