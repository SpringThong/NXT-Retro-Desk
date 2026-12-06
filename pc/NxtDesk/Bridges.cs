// SPDX-License-Identifier: GPL-3.0-only
// NXT Retro Desk — PC companion: Windows volume, media session, notifications (incl. iPhone via Phone Link) and power.
// Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông).
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text.Json.Nodes;
using System.Xml.Linq;
using Microsoft.Data.Sqlite;
using NAudio.CoreAudioApi;
using Windows.Media.Control;

namespace NxtDesk;

static class AudioControl
{
    static MMDevice Dev {get {using var en=new MMDeviceEnumerator();return en.GetDefaultAudioEndpoint(DataFlow.Render,Role.Multimedia);}}
    public static (int vol, bool mute) State() { try { using var d = Dev; return ((int)Math.Round(d.AudioEndpointVolume.MasterVolumeLevelScalar * 100), d.AudioEndpointVolume.Mute); } catch { return (0, false); } }
    public static void SetVolume(int v) { using var enumerator=new MMDeviceEnumerator();using var d=enumerator.GetDefaultAudioEndpoint(DataFlow.Render,Role.Multimedia);d.AudioEndpointVolume.Mute=false;d.AudioEndpointVolume.MasterVolumeLevelScalar=Math.Clamp(v,0,100)/100f;}
    public static void SetMute(bool m) { try { Dev.AudioEndpointVolume.Mute = m; } catch { } }
}

sealed class MediaBridge
{
    GlobalSystemMediaTransportControlsSessionManager? mgr;string selected="";long pinnedUntil;
    long mediaSeq;
    string artTrack="", artId=""; byte[]? artBytes;
    public string ArtId=>artId; public byte[]? ArtBytes=>artBytes;
    public bool Playing { get; private set; }
    async Task<GlobalSystemMediaTransportControlsSession?> Session() { mgr ??= await GlobalSystemMediaTransportControlsSessionManager.RequestAsync(); var all=mgr.GetSessions();var prior=all.FirstOrDefault(s=>s.SourceAppUserModelId==selected);var session=Environment.TickCount64<pinnedUntil&&prior!=null?prior:all.FirstOrDefault(s=>s.GetPlaybackInfo().PlaybackStatus==GlobalSystemMediaTransportControlsSessionPlaybackStatus.Playing)??prior??mgr.GetCurrentSession();if(session!=null)selected=session.SourceAppUserModelId;return session; }
    public async Task<JsonObject?> SnapshotAsync()
    {
        long seq=Interlocked.Increment(ref mediaSeq);
        try
        {
            var s = await Session(); if (s == null) { Playing = false; return new JsonObject { ["t"] = "media",["media_seq"]=seq,["vol"]=AudioControl.State().vol, ["title"] = "", ["state"] = 0 }; }
            var p = await s.TryGetMediaPropertiesAsync();
            var track=$"{s.SourceAppUserModelId}|{p.Title}|{p.Artist}|{p.AlbumTitle}";
            if(track!=artTrack || (artBytes==null && p.Thumbnail!=null)) { artTrack=track;artBytes=await MediaAssets.CoverAsync(p.Thumbnail);artId=artBytes is {Length:>0}?MediaAssets.Id(artBytes):""; }
            var info = s.GetPlaybackInfo(); var tl = s.GetTimelineProperties();
            Playing = info.PlaybackStatus == GlobalSystemMediaTransportControlsSessionPlaybackStatus.Playing;
            var pos = tl.Position + (Playing ? DateTimeOffset.Now - tl.LastUpdatedTime : TimeSpan.Zero);
            return new JsonObject
            {
                ["t"] = "media",["media_seq"]=seq, ["art"] = artId, ["title"] = p.Title, ["artist"] = p.Artist, ["album"] = p.AlbumTitle,
                ["state"] = Playing ? 1 : 2, ["pos"] = (long)Math.Max(0, pos.TotalMilliseconds), ["dur"] = (long)(tl.EndTime - tl.StartTime).TotalMilliseconds, ["vol"] = AudioControl.State().vol,
                ["seek"] = info.Controls.IsPlaybackPositionEnabled,
            };
        }
        catch { return null; }
    }
    public async Task<bool> ControlAsync(string op)
    {
        pinnedUntil=Environment.TickCount64+4000;
        try
        {
            var s = await Session();
            if(s!=null){bool accepted=op switch {"next"=>await s.TrySkipNextAsync(),"prev"=>await s.TrySkipPreviousAsync(),"pause"=>await s.TryPauseAsync(),"play"=>await s.TryPlayAsync(),_=>await s.TryTogglePlayPauseAsync()};if(accepted)return true;}
        }
        catch { }
        byte vk = op == "next" ? (byte)0xB0 : op == "prev" ? (byte)0xB1 : (byte)0xB3;   /* media keys as a fallback */
        keybd_event(vk, 0, 0, UIntPtr.Zero); keybd_event(vk, 0, 2, UIntPtr.Zero);return false; /* key delivered; playback is confirmed by the next snapshot */
    }
    /* 1.9: seek to an absolute position (ms from the start of the track). */
    public async Task<bool> SeekAsync(long targetMs)
    {
        pinnedUntil=Environment.TickCount64+4000;
        try
        {
            var s = await Session(); if (s == null || !s.GetPlaybackInfo().Controls.IsPlaybackPositionEnabled) return false;
            var tl = s.GetTimelineProperties();
            var target = tl.StartTime + TimeSpan.FromMilliseconds(Math.Max(0, targetMs));
            if (tl.EndTime > tl.StartTime && target > tl.EndTime) target = tl.EndTime;
            return await s.TryChangePlaybackPositionAsync(target.Ticks);
        }
        catch { return false; }
    }
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
}

static class PhoneLink
{
    public static bool Running => Process.GetProcessesByName("PhoneExperienceHost").Length > 0 || Process.GetProcessesByName("YourPhone").Length > 0;
}

/* Reads new toast notifications from the Windows notification database (works for unpackaged apps).
   Phone Link toasts are forwarded as iPhone notifications when the tray option says Phone Link is connected to an iPhone. */
sealed class NotificationBridge : IDisposable
{
    readonly Config cfg; readonly Func<JsonNode, Task> send; readonly Func<byte[],string,Task<string>> asset; readonly Dictionary<string,(byte[]? data,string id)> icons=new(); long lastId = -1; System.Threading.Timer? timer; int polling;
    static string Db => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Microsoft\Windows\Notifications\wpndatabase.db");
    static readonly HashSet<string> Skip = new(StringComparer.OrdinalIgnoreCase) { "NXT Desk", "Windows.SystemToast.SecurityAndMaintenance" };
    public NotificationBridge(Config c, Func<JsonNode, Task> s, Func<byte[],string,Task<string>> a) { cfg = c; send = s; asset=a; }
    public void Start() { timer ??= new System.Threading.Timer(_ => Poll(), null, 500, 2000); }
    void Poll() { if(Interlocked.Exchange(ref polling,1)!=0)return;try { PollCore(); }finally{Volatile.Write(ref polling,0);} }
    void PollCore()
    {
        if (!File.Exists(Db)) return;
        try
        {
            using var con = new SqliteConnection($"Data Source={Db};Mode=ReadOnly;Cache=Shared");
            con.Open();
            using var cmd = con.CreateCommand();
            if (lastId < 0) { cmd.CommandText = "SELECT IFNULL(MAX(Id),0) FROM Notification"; lastId = (long)(cmd.ExecuteScalar() ?? 0L); return; }
            cmd.CommandText = "SELECT n.Id, n.Payload, h.PrimaryId FROM Notification n JOIN NotificationHandler h ON n.HandlerId = h.RecordId WHERE n.Id > $id AND n.Type = 'toast' ORDER BY n.Id";
            cmd.Parameters.AddWithValue("$id", lastId);
            using var r = cmd.ExecuteReader();
            while (r.Read())
            {
                lastId = r.GetInt64(0);
                var xml = r.IsDBNull(1) ? "" : System.Text.Encoding.UTF8.GetString((byte[])r[1]);
                var app = r.IsDBNull(2) ? "" : r.GetString(2);
                if (Skip.Any(s => app.Contains(s, StringComparison.OrdinalIgnoreCase))) continue;
                var texts = new List<string>();
                try { texts = XDocument.Parse(xml).Descendants("text").Select(t => t.Value.Trim()).Where(t => t.Length > 0).ToList(); } catch { }
                if (texts.Count == 0) continue;
                bool phone = app.Contains("YourPhone", StringComparison.OrdinalIgnoreCase) || app.Contains("PhoneExperience", StringComparison.OrdinalIgnoreCase);
                if (phone || !cfg.ForwardPcNotifications) continue;
                string label = Label(app);
                if(!icons.TryGetValue(app,out var logo)) { var data=MediaAssets.AppIcon(app);logo=(data,data is {Length:>0}?MediaAssets.Id(data):"");icons[app]=logo; }
                if(logo.data is {Length:>0}) asset(logo.data,"icon").GetAwaiter().GetResult();
                var j = new JsonObject
                {
                    ["t"] = "notif", ["src"] = "pc", ["id"] = "w" + lastId,
                    ["icon"] = logo.id, ["pkg"] = app, ["app"] = label, ["from"] = texts[0], ["text"] = string.Join(" · ", texts.Skip(1).Take(phone ? 1 : 2)), ["reply"] = false,
                };
                _ = send(j);
            }
        }
        catch { /* database busy: try again next tick */ }
    }
    static string Label(string id)
    {
        var s = id.Split('!')[0].Split('_')[0];
        if (s.Contains('\\')) s = Path.GetFileNameWithoutExtension(s);
        var known = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase) { ["com.squirrel.Discord.Discord"] = "Discord", ["Valve.Steam"] = "Steam", ["Microsoft.Office.OUTLOOK.EXE.15"] = "Outlook", ["Windows.SystemToast.WindowsUpdate"] = "Windows Update", ["Microsoft.WindowsStore"] = "Microsoft Store" };
        foreach (var k in known) if (id.Contains(k.Key, StringComparison.OrdinalIgnoreCase)) return k.Value;
        var last = s.Split('.').Last(); return last.Length > 0 ? last : "Windows";
    }
    public void Dismiss(string id) { /* the Windows database is read-only for us; dismissing on the Brick only hides it there */ }
    public void Dispose() => timer?.Dispose();
}

static class Power
{
    public static void Lock() => LockWorkStation();
    public static void Sleep() => SetSuspendState(false, false, false);
    public static void Restart() => Run("shutdown.exe", "/r /t 0");
    public static void Shutdown() => Run("shutdown.exe", "/s /t 0");
    static void Run(string f, string a) { try { Process.Start(new ProcessStartInfo(f, a) { CreateNoWindow = true, UseShellExecute = false }); } catch { } }
    [DllImport("user32.dll")] static extern bool LockWorkStation();
    [DllImport("powrprof.dll")] static extern bool SetSuspendState(bool hibernate, bool force, bool wakeupEventsDisabled);
}
