// SPDX-License-Identifier: GPL-3.0-only
using System.IO.MemoryMappedFiles;
using System.Text;
namespace NxtDesk;
public sealed class AfterburnerReader {
 public record Reading(string Name,string Unit,double Value,uint Device,uint Source);
 // MAHM SDK ABI: 32-byte header, five 260-byte strings, float value and flags/IDs.
 public static IReadOnlyList<Reading> Parse(byte[] bytes,long unixTime){
  var values=new List<Reading>();if(bytes.Length<32||BitConverter.ToUInt32(bytes,0)!=0x4d41484d)return values;
  uint header=BitConverter.ToUInt32(bytes,8),count=BitConverter.ToUInt32(bytes,12),stride=BitConverter.ToUInt32(bytes,16),stamp=BitConverter.ToUInt32(bytes,20);
  if(header<32||header>bytes.Length||count>4096||stride<1324||stride>65536||Math.Abs(unixTime-stamp)>10)return values;
  string Text(int o)=>Encoding.Default.GetString(bytes,o,260).Split('\0')[0].Trim();
  for(uint i=0;i<count;i++){ulong start=(ulong)header+(ulong)i*stride;if(start+1324>(ulong)bytes.Length)break;int p=(int)start;float value=BitConverter.ToSingle(bytes,p+1300);
   if(!float.IsFinite(value)||Math.Abs(value)>1e20)continue;
   values.Add(new(Text(p),Text(p+260),value,BitConverter.ToUInt32(bytes,p+1316),BitConverter.ToUInt32(bytes,p+1320)));
  }return values;
 }
 public IReadOnlyList<Reading> Read(){try{using var map=MemoryMappedFile.OpenExisting("MAHMSharedMemory",MemoryMappedFileRights.Read);using var view=map.CreateViewAccessor(0,0,MemoryMappedFileAccess.Read);if(view.Capacity<32||view.Capacity>16*1024*1024)return Array.Empty<Reading>();var bytes=new byte[(int)view.Capacity];view.ReadArray(0,bytes,0,bytes.Length);return Parse(bytes,DateTimeOffset.UtcNow.ToUnixTimeSeconds());}catch{return Array.Empty<Reading>();}}
 public static Reading? Find(IEnumerable<Reading> list,params string[] names){foreach(var name in names){var match=list.FirstOrDefault(r=>r.Name.Equals(name,StringComparison.OrdinalIgnoreCase));if(match!=null)return match;}return null;}
}
