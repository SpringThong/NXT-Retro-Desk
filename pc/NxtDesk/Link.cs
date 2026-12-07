// SPDX-License-Identifier: GPL-3.0-only
// NXT Retro Desk — PC companion: discovery, pairing and the JSON-lines link to the Brick (docs/PROTOCOL.md).
// Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông).
using System.Collections.Concurrent;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace NxtDesk;

public sealed class Link : IDisposable
{
    const int Port = 47800, Beacon = 47801;
    readonly Config cfg;
    readonly CancellationTokenSource stop = new();
    readonly Sensors sensors = new();
    public Sensors Monitor=>sensors;
    readonly MediaBridge media = new();
    readonly NotificationBridge notifs;
    readonly AudioSpectrum spectrum;
    TcpClient? tcp; StreamWriter? writer; readonly SemaphoreSlim wlock = new(1, 1);
    readonly HashSet<string> sentAssets=new(); readonly object assetGate=new();
    long pingSeq; double localRtt; int intervalMs=500; long metricSeq;
    public ConcurrentDictionary<string, string> Discovered { get; } = new();
    public string StatusText { get; private set; } = "Chưa kết nối Brick";

    public Link(Config c) { spectrum=new(packet=>{_=Send(packet);});cfg = c; notifs = new NotificationBridge(c, Send, SendAsset); }

    public void Start()
    {
        _ = Task.Run(ListenBeacons);
        _ = Task.Run(ConnectLoop);
        _ = Task.Run(async()=>{while(!stop.IsCancellationRequested){try{sensors.Snapshot();}catch{}try{await Task.Delay(500,stop.Token);}catch{break;}}});
    }

    async Task ListenBeacons()
    {
        using var u = new UdpClient(new IPEndPoint(IPAddress.Any, Beacon)) { EnableBroadcast = true };
        while (!stop.IsCancellationRequested)
        {
            try
            {
                var r = await u.ReceiveAsync(stop.Token);
                var j = JsonNode.Parse(Encoding.UTF8.GetString(r.Buffer));
                if ((string?)j?["t"] != "nxtdesk") continue;
                var ip = r.RemoteEndPoint.Address.ToString();
                Discovered[ip] = (string?)j?["name"] ?? "NXT Brick";
                if (cfg.BrickName.Length > 0 && cfg.BrickName == (string?)j?["name"] && cfg.BrickIp != ip) { cfg.BrickIp = ip; cfg.Save(); }   // Brick got a new DHCP address
            }
            catch (OperationCanceledException) { break; }
            catch { await Task.Delay(500); }
        }
    }

    static string Mac()
    {
        var nic = NetworkInterface.GetAllNetworkInterfaces()
            .Where(n => n.OperationalStatus == OperationalStatus.Up && n.NetworkInterfaceType is NetworkInterfaceType.Ethernet or NetworkInterfaceType.Wireless80211)
            .OrderBy(n => n.NetworkInterfaceType == NetworkInterfaceType.Ethernet ? 0 : 1).FirstOrDefault();
        var b = nic?.GetPhysicalAddress().GetAddressBytes() ?? Array.Empty<byte>();
        return string.Join(":", b.Select(x => x.ToString("X2")));
    }

    async Task<(TcpClient, StreamReader, StreamWriter)?> Open(string ip, JsonObject hello)
    {
        var c = new TcpClient { NoDelay = true };
        using var to = new CancellationTokenSource(4000);
        await c.ConnectAsync(ip, Port, to.Token);
        var s = c.GetStream();
        var w = new StreamWriter(s, new UTF8Encoding(false)) { AutoFlush = true, NewLine = "\n" };
        var r = new StreamReader(s, Encoding.UTF8);
        await w.WriteLineAsync(hello.ToJsonString());
        var reply = await r.ReadLineAsync().WaitAsync(TimeSpan.FromSeconds(5));
        var j = reply == null ? null : JsonNode.Parse(reply);
        if ((string?)j?["t"] != "welcome") { c.Dispose(); return null; }
        cfg.Token = (string?)j?["token"] ?? cfg.Token; cfg.BrickName = (string?)j?["name"] ?? cfg.BrickName; cfg.BrickIp = ip; cfg.Save();
        return (c, r, w);
    }

    JsonObject Hello() => new() { ["t"] = "hello", ["role"] = "pc", ["name"] = Environment.MachineName, ["mac"] = Mac(), ["ver"] = "2.1" };

    public async Task<bool> PairAsync(string ip, string code)
    {
        try
        {
            var h = Hello(); h["code"] = code;
            var r = await Open(ip, h);
            if (r == null) return false;
            r.Value.Item1.Dispose();   // the connect loop reconnects with the new token
            tcp?.Close();
            return true;
        }
        catch { return false; }
    }

    async Task ConnectLoop()
    {
        while (!stop.IsCancellationRequested)
        {
            if (cfg.Token.Length == 0 || cfg.BrickIp.Length == 0) { StatusText = "Chưa ghép đôi · mở “Ghép đôi với Brick…”"; await Task.Delay(1000); continue; }
            try
            {
                StatusText = $"Đang kết nối {cfg.BrickIp}…";
                var h = Hello(); h["token"] = cfg.Token;
                var o = await Open(cfg.BrickIp, h);
                if (o == null) { StatusText = "Brick từ chối · cần ghép đôi lại"; cfg.Token = ""; cfg.Save(); continue; }
                (tcp, var reader, writer) = o.Value;
                StatusText = $"Đã kết nối {cfg.BrickName} ({cfg.BrickIp})";
                using var session = CancellationTokenSource.CreateLinkedTokenSource(stop.Token);
                var pump = Task.Run(() => Pump(session.Token));
                lock(assetGate)sentAssets.Clear(); notifs.Start();
                try { while (!session.IsCancellationRequested)
                {
                    var line = await reader.ReadLineAsync(session.Token);
                    if (line == null) break;
                    try { Handle(JsonNode.Parse(line)); } catch { }
                }
                } finally { session.Cancel(); await pump.ContinueWith(_ => { }); }
            }
            catch (OperationCanceledException) when (stop.IsCancellationRequested) { break; }
            catch { }
            finally { spectrum.SetWanted(false);tcp?.Dispose(); tcp = null; writer = null; }
            StatusText = "Mất kết nối Brick · thử lại sau 3 giây";
            await Task.Delay(3000);
        }
    }

    async Task<string> SendAsset(byte[] data,string kind)
    {
        if(data.Length==0||data.Length>65536)return "";
        var id=MediaAssets.Id(data);bool needed;lock(assetGate)needed=sentAssets.Add(id);
        if(needed)await Send(new JsonObject{["t"]="asset",["id"]=id,["kind"]=kind,["data"]=Convert.ToBase64String(data)});
        return id;
    }
    bool remoteHidden;
    readonly SemaphoreSlim pumpWake=new(0,1);
    async Task Pump(CancellationToken ct)
    {
        long lastMedia=0,lastPing=0;
        while(!ct.IsCancellationRequested)
        {
            long started=System.Diagnostics.Stopwatch.GetTimestamp();
            // Sampling and the send have no UI or artwork decode work between them.
            var m=(JsonObject)(sensors.Latest?.DeepClone()??new JsonObject{["t"]="pc"});
            var a=AudioControl.State();m["vol"]=a.vol;m["mute"]=a.mute;m["playing"]=media.Playing;
            var net=m["net"] as JsonObject;if(net!=null){net["internet_ping"]=net["ping"]?.DeepClone();net["ping"]=Math.Round(Volatile.Read(ref localRtt),1);}
            m["seq"]=Interlocked.Increment(ref metricSeq);m["age_ms"]=0;await Send(m);
            long now=Environment.TickCount64;
            if(now-lastPing>=1000){lastPing=now;long seq=System.Diagnostics.Stopwatch.GetTimestamp();Interlocked.Exchange(ref pingSeq,seq);await Send(new JsonObject{["t"]="ping",["seq"]=seq});}
            if(now-lastMedia>=(Volatile.Read(ref remoteHidden)?15000:750)){lastMedia=now;var md=await media.SnapshotAsync();
                if(!Volatile.Read(ref remoteHidden)&&media.ArtBytes is {Length:>0} bytes)await SendAsset(bytes,"cover");
                if(md!=null)await Send(md);
                }
            var elapsed=System.Diagnostics.Stopwatch.GetElapsedTime(started).TotalMilliseconds;
            await pumpWake.WaitAsync(Math.Max(1,Volatile.Read(ref intervalMs)-(int)elapsed),ct);
        }
    }

    public async Task Send(JsonNode j)
    {
        var w = writer; if (w == null) return;
        await wlock.WaitAsync();
        try { await w.WriteLineAsync(j.ToJsonString()); } catch { tcp?.Close(); } finally { wlock.Release(); }
    }

    void Handle(JsonNode? j)
    {
        var t = (string?)j?["t"];
        if(t=="pong") {long seq=(long?)j?["seq"]??0;if(seq>0&&seq==Interlocked.Read(ref pingSeq)){double value=System.Diagnostics.Stopwatch.GetElapsedTime(seq).TotalMilliseconds;Volatile.Write(ref localRtt,value);}return;}
        if(t=="subscription"){spectrum.SetWanted((bool?)j?["spectrum"]==true&&(bool?)j?["hidden"]!=true);Volatile.Write(ref remoteHidden,(bool?)j?["hidden"]??false);Volatile.Write(ref intervalMs,Math.Clamp((int?)j?["metrics_ms"]??500,250,3000));if(pumpWake.CurrentCount==0)pumpWake.Release();return;}
        if (t == "cmd")
        {
            var c = (string?)j?["c"]; var v = (int?)j?["v"] ?? 0;
            switch (c)
            {
                case "vol": _=ControlMedia("vol",v,(int?)j?["step"]??0);break;
                case "mute": AudioControl.SetMute(v != 0); break;
                case "media": _ = media.ControlAsync(v < 0 ? "prev" : v > 0 ? "next" : "toggle"); break;
                case "lock": Power.Lock(); break;
                case "sleep": Power.Sleep(); break;
                case "restart": Power.Restart(); break;
                case "shutdown": Power.Shutdown(); break;
            }
        }
        else if (t == "media")
        {
            var op = (string?)j?["op"] ?? "toggle";
            _ = ControlMedia(op,(int?)j?["v"]??50,(int?)j?["step"]??0,(long?)j?["id"]??0);
        }
        else if (t == "dismiss") notifs.Dismiss((string?)j?["id"] ?? "");
    }

    readonly SemaphoreSlim controlGate=new(1,1);readonly Dictionary<long,JsonObject> mediaDone=new();
    async Task ControlMedia(string op,int value,int step=0,long id=0){await controlGate.WaitAsync();try{if(id!=0&&mediaDone.TryGetValue(id,out var old)){await Send(old);return;}
        bool ok;if(op=="vol"){AudioControl.SetVolume(step!=0?AudioControl.State().vol+step:value);ok=true;}else if(op=="seek")ok=await media.SeekAsync(value);else ok=await media.ControlAsync(op);
        var ack=new JsonObject{["t"]="media_ack",["id"]=id,["op"]=op,["ok"]=ok,["error"]=ok?"":op=="seek"?"Trình phát này không cho tua":"Đã gửi phím media · chờ trình phát xác nhận"};if(id!=0){mediaDone[id]=ack;while(mediaDone.Count>64)mediaDone.Remove(mediaDone.Keys.First());}await Send(ack);
        await Task.Delay(100);var state=await media.SnapshotAsync();if(state!=null)await Send(state);
    }catch(Exception e){await Send(new JsonObject{["t"]="media_ack",["op"]=op,["id"]=id,["ok"]=false,["error"]=e.Message});}finally{controlGate.Release();}}
    public void Dispose() { stop.Cancel(); tcp?.Dispose(); spectrum.Dispose();sensors.Dispose(); notifs.Dispose(); }
}
