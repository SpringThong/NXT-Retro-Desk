// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
object AddressLabels {
 fun compose(ward:String,district:String,city:String):String {
  fun clean(v:String)=v.trim().replace(Regex("(?i)^(phường|xã|thành phố|quận|huyện)\\s+"),"").replace(Regex("(?i)^(ho chi minh city|hồ chí minh|tp\\.?hcm)$"),"TP.HCM")
  return listOf(ward,district,city).map{clean(it)}.filter{it.isNotBlank()}.distinctBy{it.lowercase()}.joinToString(", ")
 }
}
