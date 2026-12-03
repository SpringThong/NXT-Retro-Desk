// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
object CallNames {
 private fun fold(s:String)=java.text.Normalizer.normalize(s,java.text.Normalizer.Form.NFD).replace(Regex("\\p{M}+"),"").lowercase(java.util.Locale.ROOT).replace('đ','d')
 private fun clean(raw:String):String=raw.replace(Regex("[\\u200B-\\u200F\\u202A-\\u202E\\u2066-\\u2069]"),"")
  .replace(Regex("(?i)^(?:(?:cuộc gọi|gọi)(?: video| thoại| thoại video)?(?: đến)? từ|(?:incoming )?(?:video |voice )?call from|người gọi|caller)\\s*[:：-]?\\s*"),"")
  .replace(Regex("(?i)\\s+(?:đang gọi(?: video| thoại)?(?: cho bạn)?|is calling(?: you)?|calling you)[.!…]*$"),"")
  .trim(' ','.',':','：','…','-','\n','\t','"','“','”').take(90)
 fun known(value:String,app:String):Boolean {
  val s=fold(value.trim());if(s.isBlank()||s==fold(app)||s in setOf("messenger","facebook","zalo","meta","so an","unknown","unknown caller","khong ro","chua xac dinh nguoi goi"))return false
  if(s.startsWith("nguoi goi tren "))return false
  if(Regex("^(?:cuoc goi|goi)(?: video| thoai)?(?: den| dang den| nho)?$").matches(s))return false
  if(Regex("^(?:incoming )?(?:video |voice |audio )?call(?:ing| incoming)?$").matches(s))return false
  return !Regex("^(nhan |cham |tap |click |tra loi|answer|tu choi|decline|dang ket noi|connecting)").containsMatchIn(s)
 }
 fun name(person:String,sender:String,title:String,text:String,app:String,extra:List<String> = emptyList()):String {
  // Android CallStyle/Person is authoritative. Generic Messenger titles must
  // never hide a real caller in bigTitle, subText or the notification body.
  return (listOf(person,sender)+extra+listOf(title,text)).asSequence().flatMap{it.lineSequence()}.map{clean(it)}.firstOrNull{known(it,app)}?:"Người gọi trên $app"
 }
}
