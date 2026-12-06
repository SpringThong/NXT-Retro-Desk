// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
import android.content.Context
import android.location.Location
import android.location.Geocoder
import org.json.JSONObject
import java.net.URL
import java.util.Locale
object LocationAddress {
    @Volatile private var retryAt=0L
    fun compose(ward:String,district:String,city:String)=AddressLabels.compose(ward,district,city)
    @Suppress("DEPRECATION")
    fun resolve(c:Context,l:Location):String {
        val a=try{Geocoder(c,Locale("vi","VN")).getFromLocation(l.latitude,l.longitude,1)?.firstOrNull()}catch(_:Exception){null}
        var ward=a?.subLocality.orEmpty()
        var district=a?.subAdminArea?.takeIf{it!=a.adminArea}.orEmpty()
        var city=a?.adminArea?:a?.locality.orEmpty()
        // Some Android geocoders only expose the district in addressLine(0).
        if(district.isEmpty())district=(a?.getAddressLine(0).orEmpty().split(',')).map{it.trim()}.firstOrNull{it.matches(Regex("(?i)^(quận|huyện|district|thị xã)\\s+.+"))}.orEmpty()
        if((ward.isEmpty()||district.isEmpty())&&System.currentTimeMillis()>retryAt){
            retryAt=System.currentTimeMillis()+60_000
            try {
                val url="https://nominatim.openstreetmap.org/reverse?format=jsonv2&addressdetails=1&zoom=18&accept-language=vi&lat=${l.latitude}&lon=${l.longitude}"
                val h=URL(url).openConnection() as java.net.HttpURLConnection
                h.connectTimeout=4500;h.readTimeout=4500;h.setRequestProperty("User-Agent","NXT-Retro-Desk/1.9 (github.com/SpringThong)")
                try {if(h.responseCode==200){
                    val text=h.inputStream.use{input->val out=java.io.ByteArrayOutputStream();val block=ByteArray(4096);while(out.size()<=131072){val count=input.read(block,0,minOf(block.size,131073-out.size()));if(count<0)break;out.write(block,0,count)};out.toByteArray()}
                    if(text.size<=131072){val j=JSONObject(String(text,Charsets.UTF_8)).optJSONObject("address")
                        if(j!=null){fun first(vararg keys:String)=keys.map{j.optString(it,"")}.firstOrNull{it.isNotBlank()}.orEmpty()
                            val area=first("city_district","county","state_district","district","borough");if(area.isNotBlank())district=area
                            val local=first("quarter","suburb","neighbourhood","village");if(local.isNotBlank())ward=local
                            val resolvedCity=first("state","city","town","municipality");if(resolvedCity.isNotEmpty())city=resolvedCity
                        }
                    }
                }}finally{h.disconnect()}
            }catch(_:Exception){}
        }
        // Never invent a district absent from both providers (administrative boundaries can change).
        return compose(ward,district,city)
    }
}
