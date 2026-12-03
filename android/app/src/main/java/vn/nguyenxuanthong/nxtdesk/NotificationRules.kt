// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
object NotificationRules {
 enum class Kind { IGNORE, MESSAGE, CALL }
 fun classify(category:String?,ongoing:Boolean,summary:Boolean,callType:Int,messaging:Boolean,
              remoteReply:Boolean,answer:Boolean,decline:Boolean,title:String,text:String):Kind {
  if(summary)return Kind.IGNORE
  val body="$title $text".trim()
  val ended=Regex("(?i)(gọi nhỡ|missed call|đã kết thúc|call ended|đã hủy|cancelled)").containsMatchIn(body)
  val callWords=Regex("(?i)(cuộc gọi|đang gọi|is calling|incoming call|video call|voice call|calling you)").containsMatchIn(body)
  // A RemoteInput 'Trả lời' belongs to a message, not a call answer action.
  if(!ended && (callType==1 || (!messaging&&!remoteReply&&decline&&(answer||callWords)) ||
      (!messaging&&!remoteReply&&category=="call"&&callWords)))return Kind.CALL
  if(callType==2)return Kind.IGNORE
  if(category=="transport"||category=="progress"||text.isBlank())return Kind.IGNORE
  val bubble=Regex("(?i)^(bong bóng chat|bong bóng trò chuyện|chat heads?( are)? active|hiển thị trên các ứng dụng khác|displaying over other apps|messenger is displaying|đang hiển thị bong bóng)").containsMatchIn(text.trim())
  if(bubble&&!messaging&&!remoteReply&&(title.equals("Messenger",true)||title.contains("bong bóng",true)||title.contains("chat head",true)))return Kind.IGNORE
  if(!messaging&&category!="msg"&&!remoteReply&&(ongoing||bubble))return Kind.IGNORE
  return Kind.MESSAGE
 }
}
