// SPDX-License-Identifier: GPL-3.0-only
namespace NxtDesk;
static class DeskBrand {
 public static Icon Icon { get; } = Load();
 static Icon Load(){using var s=typeof(DeskBrand).Assembly.GetManifestResourceStream("NxtDesk.app.ico");return s==null?SystemIcons.Application:new Icon(s);}
}
sealed class AboutForm:Form {
 public AboutForm(){
  Text="NXT Retro Desk · 2.0";Icon=DeskBrand.Icon;Size=new(560,440);StartPosition=FormStartPosition.CenterScreen;Font=new("Segoe UI",11);
  var root=new FlowLayoutPanel{Dock=DockStyle.Fill,FlowDirection=FlowDirection.TopDown,Padding=new(24),WrapContents=false,AutoScroll=true};Controls.Add(root);
  root.Controls.Add(new PictureBox{Image=DeskBrand.Icon.ToBitmap(),Size=new(64,64),SizeMode=PictureBoxSizeMode.Zoom});
  root.Controls.Add(new Label{Text="NXT Retro Desk 2.0",AutoSize=true,Font=new("Segoe UI",18,FontStyle.Bold)});
  root.Controls.Add(new Label{Text="Tác giả: Nguyễn Xuân Thông (Spring Thông)\nBrick / Brick Pro · NX Redux / NextUI / Stock\nKết nối Windows, Android và iPhone\n\nDonate PayPal: thongkhung2@gmail.com",AutoSize=true,Margin=new(0,12,0,16)});
  foreach(var item in new[]{("Hướng dẫn sử dụng","https://github.com/SpringThong/NXT-Retro-Desk#huong-dan"),("Cập nhật / GitHub Releases","https://github.com/SpringThong/NXT-Retro-Desk/releases/latest"),("Ủng hộ tác giả / QR ngân hàng","https://nxt-retro-website.vercel.app/#support")}){
   var b=new Button{Text=item.Item1,AutoSize=true};b.Click+=(_,_)=>{try{System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(item.Item2){UseShellExecute=true});}catch{}};root.Controls.Add(b);
  }
 }
}
