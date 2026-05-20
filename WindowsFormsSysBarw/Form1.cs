namespace WindowsFormsSysBar;

public partial class Form1 : Form
{
    private const int DefaultRows = 6;
    private const int DefaultCols = 2;
    private const int MinRows = 1;
    private const int MaxRows = 20;
    private const int MinCols = 1;
    private const int MaxCols = 8;
    private const int RefreshIntervalMs = 2000;
    private const int ButtonHorizontalPadding = 12;
    private const int ButtonVerticalPadding = 10;
    private const int GridGap = 8;

    private readonly System.Windows.Forms.Timer refreshTimer;
    private readonly List<ProgramEntry> programEntries = new();
    private bool resourcesDisposed;

    public Form1()
    {
        InitializeComponent();

        rowsUpDown.Value = DefaultRows;
        colsUpDown.Value = DefaultCols;

        refreshTimer = new System.Windows.Forms.Timer()
        {
            Interval = RefreshIntervalMs
        };
        refreshTimer.Tick += (_, _) => RefreshPrograms();

        Resize += (_, _) => RebuildGrid();
        Load += (_, _) =>
        {
            RefreshPrograms();
            refreshTimer.Start();
        };
    }

    private void RefreshButton_Click(object? sender, EventArgs e)
    {
        RefreshPrograms();
    }

    private void RowsUpDown_ValueChanged(object? sender, EventArgs e)
    {
        RebuildGrid();
    }

    private void ColsUpDown_ValueChanged(object? sender, EventArgs e)
    {
        RebuildGrid();
    }

    private void RefreshPrograms()
    {
        programEntries.Clear();
        programEntries.AddRange(EnumeratePrograms());
        RebuildGrid();
    }

    private void RebuildGrid()
    {
        int rows = (int)rowsUpDown.Value;
        int cols = (int)colsUpDown.Value;
        rows = Math.Clamp(rows, MinRows, MaxRows);
        cols = Math.Clamp(cols, MinCols, MaxCols);

        int capacity = Math.Max(1, rows * cols);
        var visiblePrograms = programEntries.Take(capacity).ToList();

        programsTable.SuspendLayout();
        gridHostPanel.SuspendLayout();

        DisposeProgramButtons();
        programsTable.Controls.Clear();
        programsTable.ColumnStyles.Clear();
        programsTable.RowStyles.Clear();
        programsTable.ColumnCount = cols;
        programsTable.RowCount = rows;

        for (int col = 0; col < cols; col++)
        {
            programsTable.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F / cols));
        }

        for (int row = 0; row < rows; row++)
        {
            programsTable.RowStyles.Add(new RowStyle(SizeType.Absolute, CalculateButtonHeight(rows)));
        }

        programsTable.Padding = new Padding(0);
        programsTable.Margin = new Padding(0);
        programsTable.Width = Math.Max(gridHostPanel.ClientSize.Width - SystemInformation.VerticalScrollBarWidth, 0);

        for (int index = 0; index < visiblePrograms.Count; index++)
        {
            var program = visiblePrograms[index];
            var button = CreateProgramButton(program, cols, rows);
            programsTable.Controls.Add(button, index % cols, index / cols);
        }

        gridHostPanel.ResumeLayout(true);
        programsTable.ResumeLayout(true);
    }

    private Button CreateProgramButton(ProgramEntry program, int cols, int rows)
    {
        var button = new Button
        {
            AutoEllipsis = true,
            Dock = DockStyle.Fill,
            FlatStyle = FlatStyle.System,
            Margin = new Padding(GridGap / 2),
            Padding = new Padding(ButtonHorizontalPadding, ButtonVerticalPadding, ButtonHorizontalPadding, ButtonVerticalPadding),
            Tag = program,
            Text = program.DisplayName,
            TextAlign = ContentAlignment.MiddleCenter,
            UseVisualStyleBackColor = true
        };

        if (program.Icon is not null)
        {
            button.Image = program.Icon.ToBitmap();
            button.ImageAlign = ContentAlignment.TopCenter;
            button.TextImageRelation = TextImageRelation.ImageAboveText;
        }

        if (!string.IsNullOrWhiteSpace(program.WindowTitle) && !string.Equals(program.WindowTitle, program.DisplayName, StringComparison.OrdinalIgnoreCase))
        {
            button.Text = $"{program.DisplayName}{Environment.NewLine}{program.WindowTitle}";
        }

        button.Click += (_, _) => ActivateProgramWindow(program.WindowHandle);
        return button;
    }

    private int CalculateButtonHeight(int rows)
    {
        int availableHeight = Math.Max(220, gridHostPanel.ClientSize.Height);
        int totalGap = GridGap * Math.Max(0, rows - 1);
        int height = (availableHeight - totalGap) / Math.Max(1, rows);
        return Math.Max(72, height);
    }

    private static void ActivateProgramWindow(nint hwnd)
    {
        if (!NativeMethods.IsWindow(hwnd))
        {
            return;
        }

        if (NativeMethods.IsIconic(hwnd))
        {
            NativeMethods.ShowWindow(hwnd, NativeMethods.SW_RESTORE);
        }
        else
        {
            NativeMethods.ShowWindow(hwnd, NativeMethods.SW_SHOW);
        }

        NativeMethods.BringWindowToTop(hwnd);
        NativeMethods.SetForegroundWindow(hwnd);
    }

    private static List<ProgramEntry> EnumeratePrograms()
    {
        var seenProcessIds = new HashSet<uint>();
        var programs = new List<ProgramEntry>();

        NativeMethods.EnumWindows((hwnd, _) =>
        {
            if (!NativeMethods.IsWindowVisible(hwnd))
            {
                return true;
            }

            if (NativeMethods.GetWindow(hwnd, NativeMethods.GW_OWNER) != nint.Zero)
            {
                return true;
            }

            nint exStyle = NativeMethods.GetWindowLongPtr(hwnd, NativeMethods.GWL_EXSTYLE);
            if ((((long)exStyle) & NativeMethods.WS_EX_TOOLWINDOW) != 0)
            {
                return true;
            }

            uint processId;
            NativeMethods.GetWindowThreadProcessId(hwnd, out processId);
            if (processId == 0 || !seenProcessIds.Add(processId))
            {
                return true;
            }

            string windowTitle = GetWindowTitle(hwnd);
            string processPath = GetProcessPath(processId);
            string displayName = string.IsNullOrWhiteSpace(processPath)
                ? "Unknown"
                : Path.GetFileName(processPath);

            Icon? icon = null;
            try
            {
                if (!string.IsNullOrWhiteSpace(processPath) && File.Exists(processPath))
                {
                    icon = Icon.ExtractAssociatedIcon(processPath);
                }
            }
            catch
            {
            }

            programs.Add(new ProgramEntry(hwnd, displayName, windowTitle, icon));
            return true;
        }, nint.Zero);

        programs.Sort((left, right) => string.Compare(left.DisplayName, right.DisplayName, StringComparison.OrdinalIgnoreCase));
        return programs;
    }

    private static string GetWindowTitle(nint hwnd)
    {
        int length = NativeMethods.GetWindowTextLength(hwnd);
        if (length <= 0)
        {
            return string.Empty;
        }

        var builder = new System.Text.StringBuilder(length + 1);
        NativeMethods.GetWindowText(hwnd, builder, builder.Capacity);
        return builder.ToString();
    }

    private static string GetProcessPath(uint processId)
    {
        nint process = NativeMethods.OpenProcess(NativeMethods.PROCESS_QUERY_LIMITED_INFORMATION, false, processId);
        if (process == nint.Zero)
        {
            return string.Empty;
        }

        try
        {
            var builder = new System.Text.StringBuilder(1024);
            uint size = (uint)builder.Capacity;
            return NativeMethods.QueryFullProcessImageName(process, 0, builder, ref size)
                ? builder.ToString(0, (int)size)
                : string.Empty;
        }
        finally
        {
            NativeMethods.CloseHandle(process);
        }
    }

    protected override void OnFormClosed(FormClosedEventArgs e)
    {
        refreshTimer.Stop();
        refreshTimer.Dispose();
        DisposeProgramResources();
        base.OnFormClosed(e);
    }

    private void DisposeProgramButtons()
    {
        foreach (Control control in programsTable.Controls)
        {
            if (control is Button button && button.Image is Image image)
            {
                button.Image = null;
                image.Dispose();
            }

            control.Dispose();
        }
    }

    private void DisposeProgramResources()
    {
        if (resourcesDisposed)
        {
            return;
        }

        DisposeProgramButtons();
        foreach (var program in programEntries)
        {
            program.Icon?.Dispose();
        }

        resourcesDisposed = true;
    }

    private sealed record ProgramEntry(nint WindowHandle, string DisplayName, string WindowTitle, Icon? Icon);

    private static class NativeMethods
    {
        internal const int GWL_EXSTYLE = -20;
        internal const int GW_OWNER = 4;
        internal const int SW_RESTORE = 9;
        internal const int SW_SHOW = 5;
        internal const int WS_EX_TOOLWINDOW = 0x00000080;
        internal const uint PROCESS_QUERY_LIMITED_INFORMATION = 0x1000;

        internal delegate bool EnumWindowsProc(nint hwnd, nint lParam);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, nint lParam);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool IsWindowVisible(nint hWnd);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern nint GetWindow(nint hWnd, uint uCmd);

        [System.Runtime.InteropServices.DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")]
        internal static extern nint GetWindowLongPtr(nint hWnd, int nIndex);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern uint GetWindowThreadProcessId(nint hWnd, out uint processId);

        [System.Runtime.InteropServices.DllImport("user32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
        internal static extern int GetWindowText(nint hWnd, System.Text.StringBuilder lpString, int nMaxCount);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern int GetWindowTextLength(nint hWnd);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool IsWindow(nint hWnd);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool IsIconic(nint hWnd);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool ShowWindow(nint hWnd, int nCmdShow);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool BringWindowToTop(nint hWnd);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        internal static extern bool SetForegroundWindow(nint hWnd);

        [System.Runtime.InteropServices.DllImport("kernel32.dll")]
        internal static extern nint OpenProcess(uint processAccess, bool inheritHandle, uint processId);

        [System.Runtime.InteropServices.DllImport("kernel32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
        internal static extern bool QueryFullProcessImageName(nint hProcess, uint flags, System.Text.StringBuilder exeName, ref uint size);

        [System.Runtime.InteropServices.DllImport("kernel32.dll")]
        internal static extern bool CloseHandle(nint hObject);
    }
}
