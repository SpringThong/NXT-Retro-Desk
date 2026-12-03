// SPDX-License-Identifier: GPL-3.0-only
using System.IO.MemoryMappedFiles;
using System.Text;
namespace NxtDesk;
// Read-only RTSS SDK v2 header/application layout; the installed RTSS owns all hooks.
public sealed class RtssReader {
 public static (int pid,string name,double fps,double frameMs)? Parse(byte[] b,int foreground,uint now){
  if(b.Length<20)return null;uint U(int o)=>BitConverter.ToUInt32(b,o);
  if(U(0)!=0x52545353&&U(0)!=0x53535452)return null;if(U(4)<0x20000)return null;
  uint stride=U(8),offset=U(12),count=U(16);if(stride<284||stride>1048576||count>4096||offset>b.Length)return null;
  (int pid,string name,double fps,double frameMs)? best=null;uint latestAge=uint.MaxValue;
  for(uint i=0;i<count;i++){ulong start=(ulong)offset+(ulong)i*stride;if(start+284>(ulong)b.Length)break;int p=(int)start;int pid=(int)U(p);if(pid<=0)continue;
   uint t0=U(p+268),t1=U(p+272),frames=U(p+276),us=U(p+280),dt=unchecked(t1-t0),age=unchecked(now-t1);if(t0==0||age>4000||dt==0||dt>10000||frames==0)continue;
   double fps=1000.0*frames/dt,ms=us>0?us/1000.0:1000/fps;if(!double.IsFinite(fps)||fps<=0||fps>10000)continue;
   string name=Encoding.Default.GetString(b,p+4,260).Split('\0')[0];name=Path.GetFileNameWithoutExtension(name.Replace('\\','/'));if(new[]{"dwm","explorer","NXT Desk","RTSS","MSIAfterburner"}.Contains(name,StringComparer.OrdinalIgnoreCase))continue;
   if(pid==foreground)return(pid,name,fps,ms);if(age<latestAge){latestAge=age;best=(pid,name,fps,ms);}
  }return best;
 }
 public (int pid,string name,double fps,double frameMs)? Current(int foreground){try{
  using var map=MemoryMappedFile.OpenExisting("RTSSSharedMemoryV2",MemoryMappedFileRights.Read);using var view=map.CreateViewAccessor(0,0,MemoryMappedFileAccess.Read);if(view.Capacity<20||view.Capacity>16*1024*1024)return null;
  var data=new byte[(int)view.Capacity];view.ReadArray(0,data,0,data.Length);return Parse(data,foreground,unchecked((uint)Environment.TickCount64));
 }catch{return null;}}
}
