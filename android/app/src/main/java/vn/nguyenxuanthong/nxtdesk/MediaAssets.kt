// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.BitmapFactory
import android.net.Uri
import java.net.HttpURLConnection
import android.graphics.drawable.Drawable
import android.util.Base64
import java.io.ByteArrayOutputStream
import java.security.MessageDigest
import java.util.concurrent.ConcurrentHashMap

object MediaAssets {
    private val icons=ConcurrentHashMap<String,ByteArray>()
    fun id(data:ByteArray)=MessageDigest.getInstance("SHA-256").digest(data).joinToString(""){"%02x".format(it)}
    fun base64(data:ByteArray)=Base64.encodeToString(data,Base64.NO_WRAP)
    fun encode(bitmap:Bitmap, icon:Boolean=false, edge:Int=if(icon)72 else 320):ByteArray {
        val size=edge
        val small=Bitmap.createScaledBitmap(bitmap,size,size,true)
        val bytes=ByteArrayOutputStream().use { out -> small.compress(if(icon)Bitmap.CompressFormat.PNG else Bitmap.CompressFormat.JPEG,78,out);out.toByteArray() }
        if(small!==bitmap)small.recycle()
        return if(bytes.size<=65536)bytes else if(edge>96)encode(bitmap,icon,edge/2) else ByteArray(0)
    }
    fun drawable(draw:Drawable):ByteArray {val image=Bitmap.createBitmap(72,72,Bitmap.Config.ARGB_8888);draw.setBounds(0,0,72,72);draw.draw(Canvas(image));val data=encode(image,true);image.recycle();return data}
    fun fromUri(c:Context,value:String):Bitmap? = try {
        val uri=Uri.parse(value);var connection:HttpURLConnection?=null
        val input=when(uri.scheme){
            "content","android.resource"->c.contentResolver.openInputStream(uri)
            "https"->{connection=java.net.URL(value).openConnection() as HttpURLConnection;connection!!.connectTimeout=3000;connection!!.readTimeout=3000;connection!!.inputStream}
            else->null
        }
        val data=try{input?.use { stream->val out=ByteArrayOutputStream();val buffer=ByteArray(8192);while(true){val n=stream.read(buffer);if(n<0)break;if(out.size()+n>2*1024*1024)throw java.io.IOException("Artwork too large");out.write(buffer,0,n)};out.toByteArray()}}finally{connection?.disconnect()}
        if(data==null)null else {val bounds=BitmapFactory.Options().apply{inJustDecodeBounds=true};BitmapFactory.decodeByteArray(data,0,data.size,bounds)
            if(bounds.outWidth<1||bounds.outHeight<1||bounds.outWidth>8192||bounds.outHeight>8192)null else {val options=BitmapFactory.Options().apply{inSampleSize=1};while(bounds.outWidth/options.inSampleSize>640 || bounds.outHeight/options.inSampleSize>640)options.inSampleSize=if(options.inSampleSize<1)2 else options.inSampleSize*2;BitmapFactory.decodeByteArray(data,0,data.size,options)}
        }
    }catch(_:Exception){null}
    fun icon(c:Context,pkg:String):ByteArray? = try {
        icons[pkg] ?: run {val draw=c.packageManager.getApplicationIcon(pkg);val image=Bitmap.createBitmap(72,72,Bitmap.Config.ARGB_8888)
            draw.setBounds(0,0,72,72);draw.draw(Canvas(image));val data=encode(image,true);image.recycle();if(icons.size>64)icons.clear();icons[pkg]=data;data}
    }catch(_:Exception){null}
}
