namespace WindowsFormsSysBar;

partial class Form1
{
    private System.ComponentModel.IContainer components = null;
    private TableLayoutPanel rootLayout;
    private FlowLayoutPanel toolbarPanel;
    private Label rowsLabel;
    private NumericUpDown rowsUpDown;
    private Label colsLabel;
    private NumericUpDown colsUpDown;
    private Button refreshButton;
    private Panel gridHostPanel;
    private TableLayoutPanel programsTable;

    protected override void Dispose(bool disposing)
    {
        if (disposing && (components != null))
        {
            components.Dispose();
        }
        base.Dispose(disposing);
    }

    #region Windows Form Designer generated code

    private void InitializeComponent()
    {
        components = new System.ComponentModel.Container();
        rootLayout = new TableLayoutPanel();
        toolbarPanel = new FlowLayoutPanel();
        rowsLabel = new Label();
        rowsUpDown = new NumericUpDown();
        colsLabel = new Label();
        colsUpDown = new NumericUpDown();
        refreshButton = new Button();
        gridHostPanel = new Panel();
        programsTable = new TableLayoutPanel();
        toolbarPanel.SuspendLayout();
        ((System.ComponentModel.ISupportInitialize)rowsUpDown).BeginInit();
        ((System.ComponentModel.ISupportInitialize)colsUpDown).BeginInit();
        gridHostPanel.SuspendLayout();
        rootLayout.SuspendLayout();
        SuspendLayout();
        
        rootLayout.ColumnCount = 1;
        rootLayout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
        rootLayout.Controls.Add(toolbarPanel, 0, 0);
        rootLayout.Controls.Add(gridHostPanel, 0, 1);
        rootLayout.Dock = DockStyle.Fill;
        rootLayout.RowCount = 2;
        rootLayout.RowStyles.Add(new RowStyle());
        rootLayout.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
        rootLayout.Padding = new Padding(12);
        rootLayout.BackColor = Color.FromArgb(245, 247, 250);
        
        toolbarPanel.AutoSize = true;
        toolbarPanel.AutoSizeMode = AutoSizeMode.GrowAndShrink;
        toolbarPanel.Controls.Add(rowsLabel);
        toolbarPanel.Controls.Add(rowsUpDown);
        toolbarPanel.Controls.Add(colsLabel);
        toolbarPanel.Controls.Add(colsUpDown);
        toolbarPanel.Controls.Add(refreshButton);
        toolbarPanel.Dock = DockStyle.Fill;
        toolbarPanel.Margin = new Padding(0, 0, 0, 12);
        toolbarPanel.WrapContents = false;
        toolbarPanel.Padding = new Padding(0);
        
        rowsLabel.AutoSize = true;
        rowsLabel.Margin = new Padding(0, 8, 8, 0);
        rowsLabel.Text = "Rows";
        
        rowsUpDown.Location = new Point(0, 0);
        rowsUpDown.Margin = new Padding(0, 4, 16, 0);
        rowsUpDown.Maximum = new decimal(new int[] { 20, 0, 0, 0 });
        rowsUpDown.Minimum = new decimal(new int[] { 1, 0, 0, 0 });
        rowsUpDown.Size = new Size(72, 31);
        rowsUpDown.Value = new decimal(new int[] { 6, 0, 0, 0 });
        rowsUpDown.ValueChanged += RowsUpDown_ValueChanged;
        
        colsLabel.AutoSize = true;
        colsLabel.Margin = new Padding(0, 8, 8, 0);
        colsLabel.Text = "Columns";
        
        colsUpDown.Location = new Point(0, 0);
        colsUpDown.Margin = new Padding(0, 4, 16, 0);
        colsUpDown.Maximum = new decimal(new int[] { 8, 0, 0, 0 });
        colsUpDown.Minimum = new decimal(new int[] { 1, 0, 0, 0 });
        colsUpDown.Size = new Size(72, 31);
        colsUpDown.Value = new decimal(new int[] { 2, 0, 0, 0 });
        colsUpDown.ValueChanged += ColsUpDown_ValueChanged;
        
        refreshButton.AutoSize = true;
        refreshButton.AutoSizeMode = AutoSizeMode.GrowAndShrink;
        refreshButton.Margin = new Padding(0, 0, 0, 0);
        refreshButton.Padding = new Padding(14, 6, 14, 6);
        refreshButton.Text = "Refresh";
        refreshButton.UseVisualStyleBackColor = true;
        refreshButton.Click += RefreshButton_Click;
        
        gridHostPanel.AutoScroll = true;
        gridHostPanel.Controls.Add(programsTable);
        gridHostPanel.Dock = DockStyle.Fill;
        gridHostPanel.Padding = new Padding(0);
        
        programsTable.AutoSize = true;
        programsTable.AutoSizeMode = AutoSizeMode.GrowAndShrink;
        programsTable.ColumnCount = 1;
        programsTable.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
        programsTable.Dock = DockStyle.Top;
        programsTable.GrowStyle = TableLayoutPanelGrowStyle.FixedSize;
        programsTable.Margin = new Padding(0);
        programsTable.RowCount = 1;
        programsTable.RowStyles.Add(new RowStyle(SizeType.Absolute, 88F));
        
        AutoScaleDimensions = new SizeF(10F, 25F);
        AutoScaleMode = AutoScaleMode.Font;
        BackColor = Color.FromArgb(245, 247, 250);
        ClientSize = new Size(960, 640);
        Controls.Add(rootLayout);
        MinimumSize = new Size(540, 420);
        StartPosition = FormStartPosition.CenterScreen;
        Text = "Windows Forms SysBar";
        toolbarPanel.ResumeLayout(false);
        toolbarPanel.PerformLayout();
        ((System.ComponentModel.ISupportInitialize)rowsUpDown).EndInit();
        ((System.ComponentModel.ISupportInitialize)colsUpDown).EndInit();
        gridHostPanel.ResumeLayout(false);
        gridHostPanel.PerformLayout();
        rootLayout.ResumeLayout(false);
        rootLayout.PerformLayout();
        ResumeLayout(false);
    }

    #endregion
}
