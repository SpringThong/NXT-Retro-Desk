package vn.nguyenxuanthong.nxtdesk
import org.junit.Assert.*
import org.junit.Test
class RegressionTest2 {
 @Test fun messengerReplyIsNotACall(){
  assertEquals(NotificationRules.Kind.MESSAGE,NotificationRules.classify("msg",true,false,0,true,true,false,false,"Minh Anh","Trả lời mình nha"))
  assertEquals(NotificationRules.Kind.MESSAGE,NotificationRules.classify("msg",false,false,0,false,true,true,false,"Minh Anh","Tin mới"))
 }
 @Test fun callsNeedCallEvidence(){
  assertEquals(NotificationRules.Kind.CALL,NotificationRules.classify("call",true,false,1,false,false,true,true,"Minh Anh","Cuộc gọi thoại đến"))
  assertEquals(NotificationRules.Kind.CALL,NotificationRules.classify(null,true,false,0,false,false,true,true,"Minh Anh","đang gọi cho bạn"))
  assertEquals(NotificationRules.Kind.MESSAGE,NotificationRules.classify("call",false,false,0,true,true,false,false,"Minh Anh","Tin nhắn"))
  assertEquals(NotificationRules.Kind.IGNORE,NotificationRules.classify("call",true,true,1,false,false,true,true,"Messenger","Tổng hợp"))
 }
 @Test fun chatHeadsAndTransportDoNotBecomeMessages(){
  assertEquals(NotificationRules.Kind.IGNORE,NotificationRules.classify(null,true,false,0,false,false,false,false,"Messenger","Bong bóng chat đang bật"))
  assertEquals(NotificationRules.Kind.IGNORE,NotificationRules.classify("msg",false,false,0,false,false,false,false,"Messenger","Bong bóng chat đang bật"))
  assertEquals(NotificationRules.Kind.IGNORE,NotificationRules.classify("transport",false,false,0,false,false,false,false,"Spotify","Bài hát"))
  assertEquals(NotificationRules.Kind.IGNORE,NotificationRules.classify(null,false,false,0,false,false,false,false,"Messenger",""))
 }
 @Test fun androidVolumeUsesNativeSteps(){
  assertEquals(8,MediaMath.target(7,15,50,5));assertEquals(6,MediaMath.target(7,15,50,-5))
  assertEquals(15,MediaMath.target(15,15,100,5));assertEquals(0,MediaMath.target(0,15,0,-5))
  assertEquals(10,MediaMath.target(4,20,50,0))
 }
}
