package vn.nguyenxuanthong.nxtdesk
import org.junit.Test
import org.junit.Assert.*
import org.json.JSONObject
import java.time.Instant
import java.time.ZoneId
class AgendaTest {
 @Test fun allDayKeepsCalendarDateInVietnam(){
  val utc=Instant.parse("2026-12-03T00:00:00Z").toEpochMilli()
  val actual=Instant.ofEpochSecond(AgendaData.allDayLocal(utc,ZoneId.of("Asia/Ho_Chi_Minh")))
  assertEquals("2026-12-02T17:00:00Z",actual.toString())
 }
}
