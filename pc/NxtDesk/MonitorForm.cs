// SPDX-License-Identifier: GPL-3.0-only
using System.Diagnostics;
using System.Text.Json.Nodes;
namespace NxtDesk;
sealed class MonitorForm:Form {
 readonly Link link;readonly System.Windows.Forms.Timer timer=new(){Interval=500};
 readonly Label headline=new(){AutoSize=false,Dock=DockStyle.Top,Height=102,Padding=new(16),Font=new("Segoe UI",11)};
 readonly Label state=new(){AutoSize=false,Dock=DockStyle.Bottom,Height=82,Padding=new(12)};
 readonly TextBox raw=new(){Multiline=true,ReadOnly=true,ScrollBars=ScrollBars.Both,Dock=DockStyle.Fill,Font=new("Consolas",10)};
 readonly Plot plot=new(){Dock=DockStyle.Fill};
 public MonitorForm(Link connection){
  link=connection;Icon=DeskBrand.Icon;Text="NXT Desk · CPU / FPS game";Width=960;Height=720;MinimumSize=new(720,560);StartPosition=FormStartPosition.CenterScreen;Font=new("Segoe UI",10);
  var tabs=new TabControl{Dock=DockStyle.Fill};var live=new TabPage("CPU / FPS và biểu đồ");var detail=new TabPage("Cảm biến và nguồn đo");var setup=new TabPage("Cài bộ đọc FPS / cảm biến");tabs.TabPages.AddRange(new[]{live,detail,setup});Controls.Add(tabs);
  var enabled=new CheckBox{Text="Đọc FPS game (RTSS / PresentMon)",Checked=link.Monitor.ReadGameFps,Dock=DockStyle.Top,Height=34,Padding=new(14,0,0,0)};
  enabled.CheckedChanged+=(_,_)=>link.Monitor.SetReadFps(enabled.Checked);
  live.Controls.Add(plot);live.Controls.Add(state);live.Controls.Add(headline);live.Controls.Add(enabled);detail.Controls.Add(raw);
  var guide=new FlowLayoutPanel{Dock=DockStyle.Fill,FlowDirection=FlowDirection.TopDown,WrapContents=false,AutoScroll=true,Padding=new(18)};setup.Controls.Add(guide);
  guide.Controls.Add(new Label{Text="1. Cài MSI Afterburner và RTSS từ trang chính thức.\n2. Mở Afterburner → Settings → Monitoring, bật cảm biến CPU cần đọc (CPU.dll nếu có).\n3. Mở RTSS, để Application detection ở Low/Medium, sau đó chạy game.\n4. Trở lại tab Cảm biến để xem nguồn nào đang có dữ liệu.\n\nNXT Desk chỉ đọc số liệu; không thay đổi xung, điện áp hoặc cấu hình bảo vệ game.",AutoSize=true,MaximumSize=new(800,0)});
  Button Action(string text,Action run){var b=new Button{Text=text,AutoSize=true,Height=38};b.Click+=(_,_)=>{try{run();}catch(Exception e){MessageBox.Show(e.Message,"NXT Desk");}};return b;}
  void Web(string url)=>Process.Start(new ProcessStartInfo(url){UseShellExecute=true});
  guide.Controls.Add(Action("Cài cả hai bộ đọc bằng winget",()=>{var file=Path.Combine(AppContext.BaseDirectory,"Cai_Bo_Doc_CPU_FPS.cmd");if(!File.Exists(file))file=Path.Combine(Path.GetDirectoryName(Environment.ProcessPath)!,"Cai_Bo_Doc_CPU_FPS.cmd");Process.Start(new ProcessStartInfo(file){UseShellExecute=true});}));
  guide.Controls.Add(Action("Tải MSI Afterburner · MSI chính thức",()=>Web("https://www.msi.com/Landing/afterburner/graphics-cards")));
  guide.Controls.Add(Action("Tải RTSS · Guru3D chính thức",()=>Web("https://www.guru3d.com/download/rtss-rivatuner-statistics-server-download/")));
  guide.Controls.Add(Action("Mở Afterburner đã cài",()=>RunInstalled("MSI Afterburner","MSIAfterburner.exe")));
  guide.Controls.Add(Action("Mở RTSS đã cài",()=>RunInstalled("RivaTuner Statistics Server","RTSS.exe")));
  guide.Controls.Add(Action("Lưu chẩn đoán vào thư mục cấu hình",()=>{Directory.CreateDirectory(Config.Dir);File.WriteAllText(Path.Combine(Config.Dir,"monitor-diagnostics.json"),raw.Text);Process.Start("explorer.exe",Config.Dir);}));
  timer.Tick+=(_,_)=>RefreshMonitor();timer.Start();RefreshMonitor();FormClosed+=(_,_)=>timer.Dispose();
 }
 static void RunInstalled(string folder,string file){string path=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),folder,file);if(!File.Exists(path))throw new FileNotFoundException("Chưa tìm thấy bộ đọc. Bấm nút tải chính thức để cài.");Process.Start(new ProcessStartInfo(path){UseShellExecute=true});}
 static string Value(JsonNode? n,string format="0.0")=>n is JsonValue v&&v.TryGetValue<double>(out double d)?d.ToString(format):"—";
 void RefreshMonitor(){var j=link.Monitor.Latest;if(j==null){headline.Text="Đang lấy mẫu CPU/FPS…";return;}var cpu=j["cpu"];var game=j["game"];
  headline.Text=$"CPU: {Value(cpu?["temp"],"0")} °C     {Value(cpu?["clk"],"0.00")} GHz     tải {Value(cpu?["load"],"0")}%\nGame: {(string?)game?["name"]??"chưa có mẫu FPS"}     {Value(game?["fps"],"0")} FPS     {Value(game?["frame_ms"])} ms\nNguồn: {(string?)cpu?["temp_source"]??"chưa có cảm biến nhiệt"} · {(string?)game?["source"]??"—"}";
  state.Text=$"{link.StatusText}\n{(string?)j["sensor_status"]}\n{(string?)j["fps_status"]}";
  var doc=(JsonObject)j.DeepClone();var all=new JsonArray();foreach(var r in link.Monitor.AfterburnerValues)all.Add(new JsonObject{["name"]=r.Name,["unit"]=r.Unit,["value"]=r.Value});doc["afterburner_sensors"]=all;raw.Text=doc.ToJsonString(new(){WriteIndented=true});
  double? Number(JsonNode? n)=>n is JsonValue v&&v.TryGetValue<double>(out double d)?d:null;
  plot.Add(Number(cpu?["temp"]),Number(cpu?["clk"]),Number(game?["fps"]),Number(game?["frame_ms"]));
 }
 sealed class Plot:Control {
  readonly List<double?[]> rows=new();public Plot(){DoubleBuffered=true;BackColor=Color.FromArgb(20,25,31);}
  public void Add(params double?[] data){rows.Add(data);if(rows.Count>120)rows.RemoveAt(0);Invalidate();}
  protected override void OnPaint(PaintEventArgs e){base.OnPaint(e);e.Graphics.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;string[] names={"CPU °C","CPU GHz","FPS game","Frame time ms"};Color[] colors={Color.Coral,Color.DeepSkyBlue,Color.LightGreen,Color.Gold};
   for(int k=0;k<4;k++){int x=k%2*Width/2+18,y=k/2*Height/2+22,w=Width/2-44,h=Height/2-52;if(w<10||h<10)continue;
    using var pen=new Pen(colors[k],2);using var grid=new Pen(Color.FromArgb(45,52,62));using var brush=new SolidBrush(colors[k]);e.Graphics.DrawString(names[k]+" · 60 giây",Font,brush,x,y-20);
    for(int i=0;i<4;i++)e.Graphics.DrawLine(grid,x,y+h*i/3f,x+w,y+h*i/3f);
    double max=Math.Max(k==0?100:k==1?6:k==2?60:25,rows.Select(a=>a[k]??0).DefaultIfEmpty(0).Max()*1.12);PointF? previous=null;
    for(int i=0;i<rows.Count;i++){if(rows[i][k] is not {} value){previous=null;continue;}var p=new PointF(x+(120-rows.Count+i)*w/119f,y+h-(float)Math.Clamp(value/max,0,1)*h);if(previous is {} before)e.Graphics.DrawLine(pen,before,p);previous=p;}
   }
  }
 }
}
