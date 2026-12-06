// SPDX-License-Identifier: GPL-3.0-only
// NXT Retro Desk — PC companion v1.0: tray icon, settings, pairing window.
// Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông).
using System.Text.Json;

namespace NxtDesk;

public sealed class Config
{
    public string BrickIp { get; set; } = "";
    public string Token { get; set; } = "";
    public string BrickName { get; set; } = "";
    public bool ForwardPcNotifications { get; set; } = true;
    public static string Dir => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "NXT Desk");
    static string FilePath => Path.Combine(Dir, "config.json");
    public static Config Load() { try { return JsonSerializer.Deserialize<Config>(File.ReadAllText(FilePath)) ?? new(); } catch { return new(); } }
    public void Save() { Directory.CreateDirectory(Dir); File.WriteAllText(FilePath, JsonSerializer.Serialize(this, new JsonSerializerOptions { WriteIndented = true })); }
}

static class Program
{
    [STAThread]
    static void Main()
    {
        using var single = new Mutex(true, "NXT-Retro-Desk-PC", out bool first);
        if (!first) return;
        ApplicationConfiguration.Initialize();
        System.Windows.Forms.Application.Run(new TrayApp());
    }
}

sealed class TrayApp : ApplicationContext
{
    readonly NotifyIcon tray;
    readonly Config cfg = Config.Load();
    readonly Link link;
    readonly ToolStripMenuItem status = new("Chưa kết nối Brick") { Enabled = false };
    readonly System.Windows.Forms.Timer ui = new() { Interval = 1000 };

    public TrayApp()
    {
        link = new Link(cfg);
        var menu = new ContextMenuStrip();
        menu.Items.Add(status);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("CPU / FPS game và biểu đồ…",null,(_,_)=>new MonitorForm(link).Show());
        menu.Items.Add("Ghép đôi với Brick…", null, (_, _) => new PairForm(link, cfg).Show());
        var fw = new ToolStripMenuItem("Gửi thông báo của PC sang Brick") { Checked = cfg.ForwardPcNotifications, CheckOnClick = true };
        fw.CheckedChanged += (_, _) => { cfg.ForwardPcNotifications = fw.Checked; cfg.Save(); };
        menu.Items.Add(fw);
        var auto = new ToolStripMenuItem("Chạy cùng Windows") { Checked = Autostart, CheckOnClick = true };
        auto.CheckedChanged += (_, _) => Autostart = auto.Checked;
        menu.Items.Add(auto);
        menu.Items.Add("Mở thư mục cấu hình", null, (_, _) => { Directory.CreateDirectory(Config.Dir); System.Diagnostics.Process.Start("explorer.exe", Config.Dir); });
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("Hướng dẫn sử dụng", null, (_,_) => OpenPage("https://github.com/SpringThong/NXT-Retro-Desk#huong-dan"));
        menu.Items.Add("Kiểm tra bản mới / Cập nhật", null, (_,_) => OpenPage("https://github.com/SpringThong/NXT-Retro-Desk/releases/latest"));
        menu.Items.Add("Thông tin / Donate", null, (_,_) => new AboutForm().Show());
        menu.Items.Add("Thoát", null, (_, _) => { link.Dispose(); tray!.Visible = false; System.Windows.Forms.Application.Exit(); });
        tray = new NotifyIcon { Icon = DeskBrand.Icon, Text = "NXT Desk 2.0", Visible = true, ContextMenuStrip = menu };
        tray.DoubleClick += (_, _) => new MonitorForm(link).Show();
        ui.Tick += (_, _) => { status.Text = link.StatusText; tray.Text = ("NXT Desk · " + link.StatusText)[..Math.Min(63, ("NXT Desk · " + link.StatusText).Length)]; };
        ui.Start();
        link.Start();
        if (string.IsNullOrEmpty(cfg.Token)) new PairForm(link, cfg).Show();
    }

    static void OpenPage(string url) { try { System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(url) { UseShellExecute=true }); } catch { } }

    static bool Autostart
    {
        get => File.Exists(Path.Combine(Config.Dir, "autostart.on"));
        set
        {
            // the app needs admin rights, so autostart goes through a scheduled task with highest privileges
            var exe = Environment.ProcessPath ?? "";
            var args = value ? $"/Create /F /RL HIGHEST /SC ONLOGON /TN \"NXT Desk\" /TR \"\\\"{exe}\\\"\"" : "/Delete /F /TN \"NXT Desk\"";
            try { System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo("schtasks.exe", args) { CreateNoWindow = true, UseShellExecute = false })?.WaitForExit(5000); } catch { }
            Directory.CreateDirectory(Config.Dir); var mark = Path.Combine(Config.Dir, "autostart.on");
            if (value) File.WriteAllText(mark, "1"); else File.Delete(mark);
        }
    }
}

sealed class PairForm : Form
{
    readonly ListBox list = new() { Dock = DockStyle.Fill, Font = new Font("Segoe UI", 11) };
    readonly TextBox ip = new() { PlaceholderText = "hoặc nhập IP của Brick, ví dụ 192.168.1.23", Dock = DockStyle.Top, Font = new Font("Segoe UI", 11) };
    readonly TextBox code = new() { PlaceholderText = "Mã 6 số trên Brick (MENU → Ghép đôi)", Dock = DockStyle.Top, Font = new Font("Segoe UI", 14), MaxLength = 7 };
    readonly Label info = new() { Dock = DockStyle.Bottom, Height = 28, Font = new Font("Segoe UI", 10) };
    readonly System.Windows.Forms.Timer t = new() { Interval = 1000 };

    public PairForm(Link link, Config cfg)
    {
        Text = "Ghép đôi NXT Desk 2.0 với Brick"; Icon=DeskBrand.Icon; Width = 520; Height = 420; StartPosition = FormStartPosition.CenterScreen; Font = new Font("Segoe UI", 10);
        var btn = new Button { Text = "Ghép đôi", Dock = DockStyle.Bottom, Height = 44, Font = new Font("Segoe UI", 12, FontStyle.Bold) };
        var head = new Label { Text = "Brick đang phát trên mạng Wi-Fi này:", Dock = DockStyle.Top, Height = 26 };
        Controls.Add(list); Controls.Add(ip); Controls.Add(head); Controls.Add(code); Controls.Add(info); Controls.Add(btn);
        list.SelectedIndexChanged += (_, _) => { if (list.SelectedItem is string s) ip.Text = s.Split(' ')[0]; };
        t.Tick += (_, _) =>
        {
            var items = link.Discovered.Select(d => $"{d.Key}  ·  {d.Value}").ToArray();
            if (!items.SequenceEqual(list.Items.Cast<string>())) { list.Items.Clear(); list.Items.AddRange(items); }
            info.Text = link.StatusText;
        };
        t.Start();
        btn.Click += async (_, _) =>
        {
            var c = new string(code.Text.Where(char.IsDigit).ToArray());
            if (ip.Text.Trim().Length == 0 || c.Length != 6) { info.Text = "Chọn Brick (hoặc nhập IP) và nhập đủ 6 số."; return; }
            btn.Enabled = false; info.Text = "Đang ghép đôi…";
            var ok = await link.PairAsync(ip.Text.Trim(), c);
            btn.Enabled = true;
            info.Text = ok ? "Đã ghép đôi. Có thể đóng cửa sổ này." : "Không ghép đôi được: kiểm tra mã, IP và cùng mạng Wi-Fi.";
            if (ok) { await Task.Delay(1200); Close(); }
        };
        FormClosed += (_, _) => t.Dispose();
    }
}
