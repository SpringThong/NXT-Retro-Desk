package vn.nguyenxuanthong.nxtdesk
import org.junit.Test
import org.junit.Assert.*
class CallerIdentityTest {
 @Test fun genericVideoTitleCannotHideMessengerCaller(){
  assertEquals("Thông Nguyễn",CallNames.name("","","Cuộc gọi video đến","Thông Nguyễn đang gọi cho bạn","Messenger"))
  assertEquals("Thảo",CallNames.name("","","Messenger","Incoming video call from Thảo","Messenger"))
  assertEquals("Nam",CallNames.name("","","Cuộc gọi thoại","Nhấn để trả lời","Messenger",listOf("Nam")))
 }
 @Test fun callPersonWinsAndGenericWordsNeverBecomeNames(){
  assertEquals("Lan",CallNames.name("Lan","","Cuộc gọi đến","Nam đang gọi","Messenger",listOf("Nam")))
  for(value in listOf("Cuộc gọi video đến","Cuộc gọi thoại","Incoming video call","Số ẩn","Messenger"))
   assertEquals("Người gọi trên Messenger",CallNames.name("","",value,"Nhấn để trả lời","Messenger"))
  assertTrue(CallNames.known("Thông Nguyễn","Messenger"))
  assertFalse(CallNames.known("Người gọi trên Messenger","Messenger"))
 }
 @Test fun callWordsInsideAChatMessageDoNotTurnItIntoACall(){
  assertEquals(NotificationRules.Kind.MESSAGE,NotificationRules.classify("msg",false,false,0,true,true,false,false,"Lan","Bạn gọi video cho mình nhé"))
 }
}
