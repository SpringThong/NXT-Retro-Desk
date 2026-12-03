// SPDX-License-Identifier: GPL-3.0-only
// NXT Retro Desk — PC companion: hardware sensors (LibreHardwareMonitor), RAM, disk, network, ping and game FPS (ETW).
// Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông).
using System.Diagnostics;
using System.Management;
using System.Net.NetworkInformation;
using System.Runtime.InteropServices;
using System.Text.Json.Nodes;
using LibreHardwareMonitor.Hardware;

namespace NxtDesk;

public sealed class Sensors : IDisposable
{
    readonly Computer pc = new() { IsCpuEnabled = true, IsGpuEnabled = true, IsMemoryEnabled = true, IsStorageEnabled = true };
    readonly PerformanceCounter? diskRead, diskWrite;
    readonly WindowsCpuClock windowsClock = new();
    double fallbackClock; DateTime fallbackClockAt;
    readonly FpsMeter fps = new();
    readonly AfterburnerReader afterburner=new();
    public IReadOnlyList<AfterburnerReader.Reading> AfterburnerValues{get;private set;}=Array.Empty<AfterburnerReader.Reading>();
    public JsonObject? Latest{get;private set;}
    public bool ReadGameFps{get;private set;}=true;
    public void SetReadFps(bool enabled){ReadGameFps=enabled;fps.SetEnabled(enabled);}
    long lastRx, lastTx; DateTime lastNet = DateTime.UtcNow; double dn, up;
    double ping; DateTime lastPing = DateTime.MinValue;

    public Sensors()
    {
        try { pc.Open(); } catch { }
        try { diskRead = new PerformanceCounter("PhysicalDisk", "Disk Read Bytes/sec", "_Total"); diskWrite = new PerformanceCounter("PhysicalDisk", "Disk Write Bytes/sec", "_Total"); } catch { }
        fps.Start();
    }

    static float? Val(IHardware h, SensorType t, params string[] names)
    {
        foreach (var n in names)
        {
            var s = h.Sensors.FirstOrDefault(x => x.SensorType == t && x.Name.Contains(n, StringComparison.OrdinalIgnoreCase) && x.Value.HasValue);
            if (s != null) return s.Value;
        }
        return h.Sensors.FirstOrDefault(x => x.SensorType == t && x.Value.HasValue)?.Value;
    }

    public JsonObject Snapshot()
    {
        var cpu = new JsonObject(); var gpu = new JsonObject();
        foreach (var h in pc.Hardware)
        {
            try { h.Update(); foreach(var child in h.SubHardware)child.Update(); } catch { continue; }
            if (h.HardwareType == HardwareType.Cpu)
            {
                cpu["name"] = h.Name.Replace("(R)", "").Replace("(TM)", "").Trim();
                cpu["desc"] = $"{Environment.ProcessorCount} luồng";
                cpu["load"] = Math.Round(Val(h, SensorType.Load, "CPU Total") ?? 0);
                var temperature=h.Sensors.FirstOrDefault(x=>x.SensorType==SensorType.Temperature&&x.Value.HasValue&&(x.Name.Equals("CPU Package",StringComparison.OrdinalIgnoreCase)||x.Name.Contains("Tctl",StringComparison.OrdinalIgnoreCase)||x.Name.Equals("Core Average",StringComparison.OrdinalIgnoreCase)));
                cpu["temp"]=temperature?.Value is {} temp && temp>0&&temp<150?Math.Round(temp):null;cpu["temp_source"]=temperature==null?"Không có CPU Package sensor · cần Afterburner CPU.dll":"LibreHardwareMonitor / "+temperature.Name;
                var clocks = h.Sensors.Where(s => s.SensorType == SensorType.Clock && (s.Name.Contains("Core",StringComparison.OrdinalIgnoreCase)||s.Name.Contains("CPU",StringComparison.OrdinalIgnoreCase)) && !s.Name.Contains("Bus",StringComparison.OrdinalIgnoreCase) && s.Value > 100).Select(s => s.Value!.Value).ToList();
                double aggregate=windowsClock.ReadMHz();
                cpu["clk"] = Math.Round((aggregate>0?aggregate:clocks.Count>0?clocks.Average():CpuClockFallback()) / 1000.0, 2);
                cpu["clk_source"] = aggregate>0?windowsClock.Source:"fallback average";
                cpu["pw"] = Math.Round(Val(h, SensorType.Power, "Package", "CPU Package") ?? 0);
                var th = new JsonArray();
                foreach (var s in h.Sensors.Where(s => s.SensorType == SensorType.Load && s.Name.StartsWith("CPU Core #")).OrderBy(s => s.Index)) th.Add(Math.Round(s.Value ?? 0));
                cpu["th"] = th;
            }
            else if (h.HardwareType is HardwareType.GpuNvidia or HardwareType.GpuAmd or HardwareType.GpuIntel)
            {
                bool discrete = h.HardwareType != HardwareType.GpuIntel;
                if (gpu.ContainsKey("name") && (!discrete || gpu["igpu"] == null)) continue;   // keep the first discrete GPU
                gpu.Clear();
                if (!discrete) gpu["igpu"] = true;
                gpu["name"] = h.Name.Replace("NVIDIA ", "").Replace("AMD ", "");
                var vt = Val(h, SensorType.SmallData, "GPU Memory Total", "D3D Dedicated Memory Total") ?? 0;
                var vu = Val(h, SensorType.SmallData, "GPU Memory Used", "D3D Dedicated Memory Used") ?? 0;
                var temp = Val(h, SensorType.Temperature, "GPU Core", "Core") ?? 0;
                gpu["desc"] = vt > 0 ? $"{Math.Round(vt / 1024)} GB VRAM" : "";
                gpu["load"] = Math.Round(Val(h, SensorType.Load, "GPU Core", "D3D 3D") ?? 0);
                gpu["temp"] = Math.Round(temp);
                gpu["hot"] = Math.Round(Val(h, SensorType.Temperature, "Hot Spot", "Junction") ?? temp);
                gpu["clk"] = Math.Round((Val(h, SensorType.Clock, "GPU Core", "Core") ?? 0) / 1000.0, 2);
                gpu["pw"] = Math.Round(Val(h, SensorType.Power, "GPU Package", "GPU Power", "Total") ?? 0);
                gpu["fan"] = Math.Round(Val(h, SensorType.Control, "GPU Fan", "Fan") ?? 0);
                gpu["rpm"] = Math.Round(Val(h, SensorType.Fan, "GPU Fan", "Fan") ?? 0);
                gpu["vram"] = Math.Round(vu / 1024.0, 1); gpu["vram_t"] = Math.Round(vt / 1024.0);
            }
        }
        gpu.Remove("igpu");
        if(!cpu.ContainsKey("clk")){cpu["clk"]=Math.Round(CpuClockFallback()/1000.0,2);cpu["name"]=Environment.GetEnvironmentVariable("PROCESSOR_IDENTIFIER")??"CPU";cpu["desc"]=$"{Environment.ProcessorCount} luồng";}
        var mem = new MEMORYSTATUSEX(); GlobalMemoryStatusEx(mem);
        var j = new JsonObject
        {
            ["t"] = "pc", ["cpu"] = cpu, ["gpu"] = gpu,
            ["ram"] = Math.Round((mem.ullTotalPhys - mem.ullAvailPhys) / 1073741824.0, 1), ["ram_t"] = Math.Round(mem.ullTotalPhys / 1073741824.0),
            ["ssd"] = new JsonObject { ["rd"] = Math.Round((diskRead?.NextValue() ?? 0) / 1048576.0), ["wr"] = Math.Round((diskWrite?.NextValue() ?? 0) / 1048576.0) },
            ["net"] = Net(), ["fps_status"]=fps.Status,
        };
        AfterburnerValues=afterburner.Read();
        var at=AfterburnerReader.Find(AfterburnerValues,"CPU temperature","CPU package temperature","CPU package");
        if(at!=null&&at.Value>0&&at.Value<150){cpu["temp"]=Math.Round(at.Value);cpu["temp_source"]="MSI Afterburner / "+at.Name;}
        var clock=AfterburnerReader.Find(AfterburnerValues,"CPU clock","CPU effective clock");
        if(clock!=null&&clock.Value>0){cpu["clk"]=Math.Round(clock.Unit.Equals("GHz",StringComparison.OrdinalIgnoreCase)?clock.Value:clock.Value/1000.0,2);cpu["clk_source"]="MSI Afterburner / "+clock.Name;}
        if(!cpu.ContainsKey("temp"))cpu["temp"]=null;
        j["sensor_status"]=AfterburnerValues.Count>0?"MSI Afterburner đang cung cấp "+AfterburnerValues.Count+" cảm biến":"MAHM chưa có dữ liệu · mở Afterburner và bật CPU.dll trong Monitoring";
        var g = ReadGameFps?fps.Current():null;
        j["game"] = g == null ? null : new JsonObject { ["name"] = g.Value.name, ["fps"] = Math.Round(g.Value.fps), ["target"] = Refresh(),["frame_ms"]=fps.FrameTime,["source"]=fps.Backend };
        if(ReadGameFps&&g==null){var afps=AfterburnerReader.Find(AfterburnerValues,"Framerate","Framerate avg");var ams=AfterburnerReader.Find(AfterburnerValues,"Frametime");if(afps!=null&&afps.Value>0&&afps.Value<10000)j["game"]=new JsonObject{["name"]="RTSS / Afterburner",["fps"]=afps.Value,["target"]=Refresh(),["frame_ms"]=ams?.Value??1000/afps.Value,["source"]="Afterburner"};}
        j["fps_status"]=ReadGameFps?fps.Status:"Đọc FPS đang tắt trên PC";
        Latest=(JsonObject)j.DeepClone();return j;
    }

    double CpuClockFallback()
    {
        double aggregate=windowsClock.ReadMHz();if(aggregate>0)return aggregate;
        if((DateTime.UtcNow-fallbackClockAt).TotalSeconds<5)return fallbackClock;
        fallbackClockAt=DateTime.UtcNow;
        try {using var query=new ManagementObjectSearcher("SELECT CurrentClockSpeed FROM Win32_Processor");using var result=query.Get();foreach(ManagementObject row in result)using(row){fallbackClock=Convert.ToDouble(row["CurrentClockSpeed"]);if(fallbackClock>100)return fallbackClock;}}catch{}
        return fallbackClock;
    }
    JsonObject Net()
    {
        long rx = 0, tx = 0;
        foreach (var n in NetworkInterface.GetAllNetworkInterfaces().Where(n => n.OperationalStatus == OperationalStatus.Up && n.NetworkInterfaceType != NetworkInterfaceType.Loopback))
        { var s = n.GetIPStatistics(); rx += s.BytesReceived; tx += s.BytesSent; }
        var now = DateTime.UtcNow; var dt = (now - lastNet).TotalSeconds;
        if (lastRx > 0 && dt > 0) { dn = (rx - lastRx) * 8 / 1e6 / dt; up = (tx - lastTx) * 8 / 1e6 / dt; }
        lastRx = rx; lastTx = tx; lastNet = now;
        if ((now - lastPing).TotalSeconds > 2)
        {
            lastPing = now;
            _ = Task.Run(() => { try { using var p = new Ping(); var r = p.Send("1.1.1.1", 900); if (r.Status == IPStatus.Success) ping = r.RoundtripTime; } catch { } });
        }
        return new JsonObject { ["ping"] = ping, ["dn"] = Math.Round(dn, 1), ["up"] = Math.Round(up, 1) };
    }

    static int Refresh() { var d = new DEVMODE { dmSize = (short)Marshal.SizeOf<DEVMODE>() }; return EnumDisplaySettings(null, -1, ref d) ? d.dmDisplayFrequency : 60; }

    public void Dispose() { diskRead?.Dispose();diskWrite?.Dispose();windowsClock.Dispose(); fps.Dispose(); try { pc.Close(); } catch { } }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Auto)]
    sealed class MEMORYSTATUSEX { public uint dwLength = (uint)Marshal.SizeOf<MEMORYSTATUSEX>(); public uint dwMemoryLoad; public ulong ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual; }
    [DllImport("kernel32.dll")] static extern bool GlobalMemoryStatusEx([In, Out] MEMORYSTATUSEX m);
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
    struct DEVMODE { [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName; public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; public int dmFields, dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput; public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName; public short dmLogPixels; public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency; }
    [DllImport("user32.dll")] static extern bool EnumDisplaySettings(string? dev, int mode, ref DEVMODE dm);
}

