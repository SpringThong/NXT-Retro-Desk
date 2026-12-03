// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk

import org.json.JSONArray
import org.json.JSONObject
import java.time.Instant
import java.time.ZoneId
import java.time.ZoneOffset

/** Read models sent to Brick. Epoch seconds are used for timed calendar events.
 * Google Tasks due values are dates, not times, and must not shift with timezone. */
object AgendaData {
    fun allDayLocal(utcMillis:Long,zone:ZoneId=ZoneId.systemDefault()):Long =
        Instant.ofEpochMilli(utcMillis).atZone(ZoneOffset.UTC).toLocalDate().atStartOfDay(zone).toEpochSecond()
    fun task(item:JSONObject,list:String):JSONObject = JSONObject()
        .put("id",item.optString("id").take(128))
        .put("n",item.optString("title","Công việc").take(80))
        .put("body",item.optString("notes").take(1000))
        .put("due",item.optString("due").take(10))
        .put("app",list.take(40))
        .put("done",item.optString("status")=="completed")
        .put("src",0)
    fun sortedTasks(items:List<JSONObject>):JSONArray {
        val sorted=items.sortedWith(compareBy<JSONObject> { it.optBoolean("done") }
            .thenBy { it.optString("due").ifEmpty { "9999-99-99" } }
            .thenBy { it.optString("n") })
        return JSONArray(sorted.take(32))
    }
}
