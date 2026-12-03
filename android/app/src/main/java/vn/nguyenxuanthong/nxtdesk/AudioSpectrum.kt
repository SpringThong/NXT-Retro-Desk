// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.media.audiofx.Visualizer
import android.os.SystemClock
import org.json.JSONArray
import org.json.JSONObject
import kotlin.math.*
// Android's output-mix visualizer. No AudioRecord or microphone input is created.
class AudioSpectrum(private val context:Context,private val send:(JSONObject)->Unit):AutoCloseable {
 private var visualizer:Visualizer?=null;private var retry=0L;private var last=0L;private var seq=0L;private var wantedUntil=0L
 private val main=android.os.Handler(android.os.Looper.getMainLooper())
 private val lease=object:Runnable{override fun run(){if(wantedUntil>0&&SystemClock.elapsedRealtime()>wantedUntil){close();return};if(wantedUntil>0)main.postDelayed(this,1000)}}
 fun setWanted(wanted:Boolean){
  if(!wanted||!Prefs.p(context).getBoolean("spectrum",false)){close();return}
  wantedUntil=SystemClock.elapsedRealtime()+8000;main.removeCallbacks(lease);main.postDelayed(lease,1000)
  if(visualizer!=null||SystemClock.elapsedRealtime()<retry)return
  if(context.checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){LinkService.spectrumStatus="Cần cấp quyền phân tích âm thanh phát";return}
  try{
   val v=Visualizer(0);visualizer=v;v.captureSize=Visualizer.getCaptureSizeRange()[1].coerceAtMost(1024)
   v.scalingMode=Visualizer.SCALING_MODE_AS_PLAYED
   v.setDataCaptureListener(object:Visualizer.OnDataCaptureListener{
    override fun onWaveFormDataCapture(v:Visualizer?,waveform:ByteArray?,samplingRate:Int){}
    override fun onFftDataCapture(v:Visualizer?,fft:ByteArray?,samplingRate:Int){
     val now=SystemClock.elapsedRealtime();if(now-last<95||fft==null)return;last=now
     val rate=samplingRate/1000.0;val bins=fft.size/2;val values=JSONArray()
     for(b in 0 until 28){val lo=max(1,(45.0*(min(16000.0,rate/2)/45.0).pow(b/28.0)*fft.size/rate).toInt());val hi=max(lo+1,(45.0*(min(16000.0,rate/2)/45.0).pow((b+1)/28.0)*fft.size/rate).toInt());var energy=0.0
      for(k in lo until min(hi,bins)){val re=fft[2*k].toDouble();val im=fft[2*k+1].toDouble();energy=max(energy,sqrt(re*re+im*im)/128.0)}
      values.put(if(energy<=.001)0.0 else ((20*log10(energy)+60)/60).coerceIn(0.0,1.0))
     }
     LinkService.spectrumStatus="Phổ thật · Android output mix"
     send(JSONObject().put("t","spectrum").put("seq",++seq).put("bands",values).put("source","Android output mix"))
    }
   },min(Visualizer.getMaxCaptureRate(),10000),false,true);v.enabled=true
   LinkService.spectrumStatus="Đang phân tích âm thanh phát"
  }catch(e:Exception){close();retry=SystemClock.elapsedRealtime()+15000;LinkService.spectrumStatus="Android không cấp phổ output: ${e.message}"}
 }
 override fun close(){wantedUntil=0;main.removeCallbacks(lease);try{visualizer?.release()}catch(_:Exception){};visualizer=null}
}
