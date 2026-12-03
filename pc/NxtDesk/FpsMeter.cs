// SPDX-License-Identifier: GPL-3.0-only
using System.Diagnostics;
using System.Globalization;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
namespace NxtDesk;
// Passive ETW capture by Intel PresentMon. No DLL is injected into any game.
sealed class FpsMeter : IDisposable
{
    readonly RtssReader rtss=new();public double FrameTime{get;private set;}public string Backend{get;private set;}="PresentMon";
    readonly object gate=new(); readonly PresentCsv csv=new(); Process? capture; bool disposed;volatile bool enabled=true;
    public string Status {get;private set;}="Đang khởi động PresentMon";
    static readonly string Folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"NXT Desk","PresentMon-2.3.1");
    static readonly string LogFile=Path.Combine(Path.GetDirectoryName(Folder)!,"fps.log");
    public void Start()=>_ = Task.Run(async()=>{
        int failures=0;
        while(!disposed){
            if(!enabled){failures=0;await Task.Delay(250);continue;}if(failures>=3){await Task.Delay(1000);continue;}
            try {
                Directory.CreateDirectory(Folder);string file=Path.Combine(Folder,"PresentMon.exe");
                const string hash="364E5D98D4D134BD54DD25C22ED2CA2F4883F8BC3ED6502BEE0C151E3436D30C";
                if(!File.Exists(file)||Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(file)))!=hash){
                    using var resource=Assembly.GetExecutingAssembly().GetManifestResourceStream("PresentMon.exe")!;
                    using var data=new MemoryStream();resource.CopyTo(data);var bytes=data.ToArray();
                    if(Convert.ToHexString(SHA256.HashData(bytes))!=hash)throw new InvalidDataException("PresentMon checksum");
                    File.WriteAllBytes(file,bytes);
                }
                using(var license=Assembly.GetExecutingAssembly().GetManifestResourceStream("PresentMon-LICENSE.txt"))if(license!=null)using(var target=File.Create(Path.Combine(Folder,"LICENSE.txt")))license.CopyTo(target);
                var start=new ProcessStartInfo(file){UseShellExecute=false,RedirectStandardOutput=true,RedirectStandardError=true,CreateNoWindow=true};
                foreach(var a in new[]{"--output_stdout","--no_console_stats","--v1_metrics","--session_name","NXTDesk-FPS-"+Environment.ProcessId,"--stop_existing_session"})start.ArgumentList.Add(a);
                if(disposed||!enabled)continue;capture=Process.Start(start)??throw new IOException("PresentMon failed to start");
                capture.ErrorDataReceived+=(_,e)=>{if(!string.IsNullOrEmpty(e.Data)){Status=e.Data;Log(e.Data);}};capture.BeginErrorReadLine();
                Status="PresentMon đang chờ game";Log("Started "+start.Arguments);
                while(!disposed && await capture.StandardOutput.ReadLineAsync() is {} line){lock(gate)csv.Accept(line);}
                await capture.WaitForExitAsync();if(disposed)return;if(!enabled)continue;
                Status="PresentMon đã dừng, mã "+capture.ExitCode;Log(Status);
            }catch(Exception e){Status="Không đọc được FPS: "+e.Message;Log(Status);}
            failures++;await Task.Delay(2000);
        }
    });
    public void SetEnabled(bool value){enabled=value;if(!value){Status="Đọc FPS đang tắt";try{if(capture is {HasExited:false})capture.Kill();}catch{}}}
    public (string name,double fps)? Current(){if(!enabled)return null;GetWindowThreadProcessId(GetForegroundWindow(),out int pid);var external=rtss.Current(pid);if(external!=null){Backend="RTSS";FrameTime=external.Value.frameMs;Status="RTSS: "+external.Value.name;return(external.Value.name,external.Value.fps);}
 Backend="PresentMon";lock(gate){var value=csv.Current(pid);FrameTime=value.HasValue?1000/value.Value.fps:0;if(value!=null)Status="PresentMon: "+value.Value.name;return value;}}
    static void Log(string text){try{Directory.CreateDirectory(Path.GetDirectoryName(LogFile)!);if(File.Exists(LogFile)&&new FileInfo(LogFile).Length>256000)File.Delete(LogFile);File.AppendAllText(LogFile,DateTime.Now.ToString("O")+" "+text+Environment.NewLine);}catch{}}
    public void Dispose(){disposed=true;try{if(capture is {HasExited:false})capture.Kill(true);}catch{}capture?.Dispose();}
    [DllImport("user32.dll")]static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")]static extern uint GetWindowThreadProcessId(IntPtr window,out int pid);
}
// Separated from Win32 to test with real-format CSV on any build host.
public sealed class PresentCsv {
    string[] header=Array.Empty<string>();readonly Dictionary<string,Stream> streams=new();
    sealed class Stream {public int Pid;public string App=""; public long At;public readonly Queue<double> Ms=new();public double Total;}
    public static string[] Fields(string line){var fields=new List<string>();var b=new StringBuilder();bool quoted=false;for(int i=0;i<line.Length;i++){char c=line[i];if(c=='"'){if(quoted&&i+1<line.Length&&line[i+1]=='"'){b.Append('"');i++;}else quoted=!quoted;}else if(c==','&&!quoted){fields.Add(b.ToString());b.Clear();}else b.Append(c);}fields.Add(b.ToString());return fields.ToArray();}
    public void Accept(string line){var f=Fields(line);if(f.Length<3)return;if(f[0]=="Application"&&f.Contains("ProcessID")){header=f;return;}if(header.Length!=f.Length)return;
        string At(string k){int i=Array.IndexOf(header,k);return i>=0?f[i]:"";}
        if(!int.TryParse(At("ProcessID"),out int pid)||!double.TryParse(At("MsBetweenPresents"),NumberStyles.Float,CultureInfo.InvariantCulture,out double ms)||!double.IsFinite(ms)||ms<=0||ms>2000)return;
        var key=pid+":"+At("SwapChainAddress");if(!streams.TryGetValue(key,out var s)){if(streams.Count>=256){var old=streams.MinBy(x=>x.Value.At);streams.Remove(old.Key);}streams[key]=s=new(){Pid=pid,App=At("Application")};}
        if(Stopwatch.GetElapsedTime(s.At).TotalSeconds>3){s.Ms.Clear();s.Total=0;}
        s.At=Stopwatch.GetTimestamp();s.Ms.Enqueue(ms);s.Total+=ms;while(s.Ms.Count>2&&(s.Total-s.Ms.Peek()>1000||s.Ms.Count>1024))s.Total-=s.Ms.Dequeue();
    }
    static readonly HashSet<string> Ignored=new(StringComparer.OrdinalIgnoreCase){"dwm","explorer","chrome","msedge","firefox","Discord","Steam","steamwebhelper","NXT Desk","Code","obs64","Spotify","LeagueClient","LeagueClientUx","RiotClientServices","Garena","GarenaPlatform"};
    static bool Known(string app)=>app.Contains("League of Legends",StringComparison.OrdinalIgnoreCase)||app.Contains("FCOnline",StringComparison.OrdinalIgnoreCase)||app.Contains("fifaonline",StringComparison.OrdinalIgnoreCase);
    public (string name,double fps)? Current(int foreground){
        foreach(var key in streams.Where(x=>Stopwatch.GetElapsedTime(x.Value.At).TotalSeconds>3).Select(x=>x.Key).ToArray())streams.Remove(key);
        var active=streams.Values.Where(s=>s.Ms.Count>=3&&s.Total>0&&!Ignored.Contains(Path.GetFileNameWithoutExtension(s.App))).ToArray();
        var selected=active.Where(s=>s.Pid==foreground).OrderByDescending(s=>s.Ms.Count/s.Total).FirstOrDefault() ?? active.Where(s=>Known(s.App)).OrderByDescending(s=>s.At).FirstOrDefault();
        return selected==null?null:(Path.GetFileNameWithoutExtension(selected.App),1000*selected.Ms.Count/selected.Total);
    }
}
