// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
import android.app.Notification
import android.app.RemoteInput
import android.content.Intent
import android.os.Bundle
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import org.json.JSONObject
import java.util.concurrent.ConcurrentHashMap

class NotifListener : NotificationListenerService() {
 private val main=Handler(Looper.getMainLooper())
 private val pending=HashMap<String,Runnable>()
 companion object {
  @Volatile var instance:NotifListener?=null
  private val replies=ConcurrentHashMap<String,Notification.Action>()
  private val lastText=ConcurrentHashMap<String,String>()
  private val calls=ConcurrentHashMap<String,Pair<String,Array<Notification.Action>>>()
  fun reply(key:String,text:String):Boolean {val svc=instance?:return false;val a=replies[key]?:return false;val ri=a.remoteInputs?.firstOrNull()?:return false;val i=Intent();val b=Bundle();b.putCharSequence(ri.resultKey,text);RemoteInput.addResultsToIntent(arrayOf(ri),i,b);return try{a.actionIntent.send(svc,0,i);true}catch(_:Exception){false}}
  fun dismiss(key:String){try{instance?.cancelNotification(key)}catch(_:Exception){}}
  fun callAction(key:String,op:String):Boolean {val svc=instance?:return false;val actions=calls[key]?.second?:return false
   val words=if(op=="reject")Regex("(?i)(từ chối|kết thúc|decline|reject|hang up|end call)")else if(op=="answer")Regex("(?i)(trả lời|chấp nhận|answer|accept)")else return false
   val action=actions.firstOrNull{words.containsMatchIn(it.title?.toString().orEmpty())}?:return false
   return try{action.actionIntent.send(svc,0,Intent());true}catch(_:Exception){false}
  }
 }
 override fun onListenerConnected(){instance=this;LinkService.start(this);try{activeNotifications?.forEach{rememberMedia(it)}}catch(_:Exception){}}
 override fun onListenerDisconnected(){instance=null}
 @Suppress("DEPRECATION")
 private fun person(n:Notification):String {return try{if(Build.VERSION.SDK_INT>=28)n.extras.getParcelable<android.app.Person>("android.callPerson")?.name?.toString().orEmpty() else ""}catch(_:Exception){""}}
 private fun rememberMedia(sbn:StatusBarNotification){LinkService.instance?.rememberMedia(sbn.key,sbn.notification)}
 fun mediaControllers():List<android.media.session.MediaController> = try{activeNotifications.orEmpty().mapNotNull{s->
  @Suppress("DEPRECATION") val token=s.notification.extras.getParcelable<android.media.session.MediaSession.Token>(Notification.EXTRA_MEDIA_SESSION)
  token?.let{android.media.session.MediaController(this,it)}
 }}catch(_:Exception){emptyList()}
 override fun onNotificationPosted(sbn:StatusBarNotification){
  val n=sbn.notification?:return;if(sbn.packageName==packageName)return
  rememberMedia(sbn)
  val ex=n.extras;val title=ex.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
  var text=(ex.getCharSequence(Notification.EXTRA_BIG_TEXT)?:ex.getCharSequence(Notification.EXTRA_TEXT))?.toString().orEmpty()
  if(text.isBlank())text=ex.getCharSequenceArray(Notification.EXTRA_TEXT_LINES)?.joinToString("\n").orEmpty()
  var sender="";var messaging=false
  try{val style=if(Build.VERSION.SDK_INT>=28)Notification.Builder.recoverBuilder(this,n).style as? Notification.MessagingStyle else null;messaging=style!=null;val last=style?.messages?.lastOrNull();if(last!=null){if(!last.text.isNullOrBlank())text=last.text.toString();sender=if(Build.VERSION.SDK_INT>=28)last.senderPerson?.name?.toString().orEmpty()else @Suppress("DEPRECATION") last.sender?.toString().orEmpty()}}catch(_:Exception){}
  val label=try{packageManager.getApplicationLabel(packageManager.getApplicationInfo(sbn.packageName,0)).toString()}catch(_:Exception){sbn.packageName}
  val app=when(sbn.packageName){"com.zing.zalo"->"Zalo";"com.facebook.orca","com.facebook.mlite"->"Messenger";"com.google.android.apps.messaging","com.samsung.android.messaging","com.android.mms"->"SMS";else->label}
  val actions=n.actions?:emptyArray();val callLabels=actions.filter{it.remoteInputs.isNullOrEmpty()}.joinToString(" "){it.title?.toString().orEmpty()}
  val action=actions.firstOrNull{it.remoteInputs?.isNotEmpty()==true}
  val kind=NotificationRules.classify(n.category,sbn.isOngoing,n.flags and Notification.FLAG_GROUP_SUMMARY!=0,ex.getInt("android.callType",0),messaging,action!=null,
   Regex("(?i)(trả lời|chấp nhận|answer|accept)").containsMatchIn(callLabels),Regex("(?i)(từ chối|decline|reject)").containsMatchIn(callLabels),title,text)
  if(kind==NotificationRules.Kind.CALL){
   pending.remove(sbn.key)?.let{main.removeCallbacks(it)}
   @Suppress("DEPRECATION")
   val people=if(Build.VERSION.SDK_INT>=28)try{ex.getParcelableArrayList<android.app.Person>("android.people.list").orEmpty().mapNotNull{it.name?.toString()}}catch(_:Exception){emptyList()}else emptyList()
   val more=people+listOf("android.title.big","android.subText","android.summaryText").map{ex.getCharSequence(it)?.toString().orEmpty()}
   val found=CallNames.name(person(n),sender,title,text,app,more)
   val prior=calls[sbn.key]
   val named=if(!CallNames.known(found,app)&&prior!=null&&CallNames.known(prior.first,app))prior.first else found
   calls[sbn.key]=Pair(named,actions)
   if(prior?.first!=named)LinkService.instance?.sendNotification(JSONObject().put("t","call").put("op","ring").put("id",sbn.key).put("app",app).put("from",named).put("text",text),sbn.packageName,n.smallIcon)
   return
  }
  if(calls.remove(sbn.key)!=null)LinkService.instance?.sendEvent(JSONObject().put("t","call").put("op","end").put("id",sbn.key).put("app",app))
  if(kind==NotificationRules.Kind.IGNORE)return
  val identity="$title|$sender|$text";if(lastText[sbn.key]==identity)return;lastText[sbn.key]=identity
  if(action!=null)replies[sbn.key]=action else replies.remove(sbn.key)
  val message=JSONObject().put("t","notif").put("id",sbn.key).put("app",app).put("from",sender.ifBlank{title.ifBlank{app}}).put("text",text).put("reply",action!=null)
  pending.remove(sbn.key)?.let{main.removeCallbacks(it)}
  val task=Runnable{pending.remove(sbn.key);LinkService.instance?.sendNotification(message,sbn.packageName,n.smallIcon)}
  pending[sbn.key]=task;main.postDelayed(task,180)
 }
 override fun onNotificationRemoved(sbn:StatusBarNotification){LinkService.instance?.forgetMedia(sbn.key);pending.remove(sbn.key)?.let{main.removeCallbacks(it)};replies.remove(sbn.key);lastText.remove(sbn.key);if(calls.remove(sbn.key)!=null)LinkService.instance?.sendEvent(JSONObject().put("t","call").put("op","end").put("id",sbn.key))}
 override fun onDestroy(){main.removeCallbacksAndMessages(null);pending.clear();super.onDestroy()}
}
