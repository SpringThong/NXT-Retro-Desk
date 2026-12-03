// SPDX-License-Identifier: GPL-3.0-only
using NAudio.Wave;
using System.Text.Json.Nodes;
namespace NxtDesk;
// Output loopback only; never opens microphone input or saves raw audio.
sealed class AudioSpectrum:IDisposable {
 readonly object gate=new();readonly Action<JsonObject> send;WasapiLoopbackCapture? capture;
 readonly float[] samples=new float[2048];int filled;long last,seq,wantedUntil;bool disposed;readonly System.Threading.Timer lease;
 public string Status{get;private set;}="Phổ output đang tắt";
 public AudioSpectrum(Action<JsonObject> publish){send=publish;lease=new(_=>{lock(gate){if(wantedUntil>0&&Environment.TickCount64>wantedUntil){wantedUntil=0;Stop();}}},null,1000,1000);}
 public void SetWanted(bool wanted){lock(gate){if(disposed)return;wantedUntil=wanted?Environment.TickCount64+8000:0;if(!wanted){Stop();return;}if(capture!=null)return;
  try{capture=new WasapiLoopbackCapture();capture.DataAvailable+=Data;capture.RecordingStopped+=(_,e)=>{if(e.Exception!=null)Status="Không đọc được output: "+e.Exception.Message;};capture.StartRecording();Status="Phổ thật · WASAPI output loopback";}
  catch(Exception e){Stop();Status="Không mở được phổ output: "+e.Message;}
 }}
 void Data(object? sender,WaveInEventArgs e){lock(gate){if(disposed||capture==null)return;var format=capture.WaveFormat;int width=format.BitsPerSample/8,channels=format.Channels;if(width<2||width>4||channels<1)return;
  bool floating=format.Encoding==WaveFormatEncoding.IeeeFloat || format is WaveFormatExtensible f && f.SubFormat==new Guid("00000003-0000-0010-8000-00aa00389b71");
  for(int p=0;p+format.BlockAlign<=e.BytesRecorded;p+=format.BlockAlign){double mono=0;for(int c=0;c<channels;c++){int o=p+c*width;mono+=floating&&width==4?BitConverter.ToSingle(e.Buffer,o):width==2?BitConverter.ToInt16(e.Buffer,o)/32768.0:width==4?BitConverter.ToInt32(e.Buffer,o)/2147483648.0:((e.Buffer[o]|e.Buffer[o+1]<<8|e.Buffer[o+2]<<16)<<8)/2147483648.0;}
   samples[filled++]=(float)(mono/channels);if(filled<samples.Length)continue;filled=0;long now=Environment.TickCount64;if(now-last<95)continue;last=now;
   var bins=new JsonArray();foreach(double v in SpectrumMath.Bands(samples,format.SampleRate))bins.Add(Math.Round(v,4));send(new JsonObject{["t"]="spectrum",["seq"]=++seq,["source"]="WASAPI output mix",["bands"]=bins});
  }
 }}
 void Stop(){var old=capture;capture=null;filled=0;if(old!=null){old.DataAvailable-=Data;_=Task.Run(()=>{try{old.StopRecording();}catch{}old.Dispose();});}Status="Phổ output đang tắt";}
 public void Dispose(){lease.Dispose();lock(gate){Stop();disposed=true;}}
}
