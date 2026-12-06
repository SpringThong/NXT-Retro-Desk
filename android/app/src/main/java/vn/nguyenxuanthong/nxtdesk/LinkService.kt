// SPDX-License-Identifier: GPL-3.0-only
// NXT Retro Desk — Android companion v1.0: keeps the link to the Brick, forwards calls, battery, media and calendar,
// and executes Brick commands (quick reply, reject + SMS, silence, find phone). Protocol: docs/PROTOCOL.md.
// Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông).
package vn.nguyenxuanthong.nxtdesk

import android.Manifest
import android.app.*
import android.content.*
import android.content.pm.PackageManager
import android.database.Cursor
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.graphics.Bitmap
import android.media.AudioAttributes
import android.media.AudioManager
import android.media.RingtoneManager
import android.view.KeyEvent
import android.media.session.MediaController
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.net.wifi.WifiManager
import android.os.*
import android.provider.CalendarContract
import android.provider.CallLog
import android.provider.ContactsContract
import android.telecom.TelecomManager
import android.telephony.PhoneStateListener
import android.telephony.SmsManager
import android.telephony.TelephonyManager
import org.json.JSONArray
import org.json.JSONObject
import java.io.BufferedReader
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executors

object Prefs {
    fun p(c: Context): SharedPreferences = c.getSharedPreferences("nxtdesk", Context.MODE_PRIVATE)
}

class LinkService : Service() {
    companion object {
        @Volatile var instance: LinkService? = null
        @Volatile var status = "Chưa kết nối Brick"
        @Volatile var locationStatus="Chưa có vị trí · bật GPS và cấp quyền vị trí chính xác"
        @Volatile var mediaStatus="Chưa đọc được phiên nhạc"
        @Volatile var agendaStatus="Lịch · cần cấp quyền đọc lịch"
        @Volatile var spectrumStatus="Phổ thật đang tắt"
        val discovered = ConcurrentHashMap<String, String>()
        const val PORT = 47800
        const val BEACON = 47801
        fun start(c: Context) { try { c.startForegroundService(Intent(c, LinkService::class.java).putExtra("visible",c is android.app.Activity)) } catch (_: Exception) { status="Mở NXT Desk để bật lại kết nối nền" } }
    }

    private val main = Handler(Looper.getMainLooper())
    private val io = Executors.newFixedThreadPool(4)
    private val tx=Executors.newSingleThreadExecutor()
    private val events=Executors.newSingleThreadExecutor()
    private val agendaIo=Executors.newSingleThreadExecutor()
    private var calendarObserverRegistered=false
    private var agendaAt=0L
    private val calendarObserver=object:android.database.ContentObserver(main){
        override fun onChange(selfChange:Boolean){main.removeCallbacks(calendarChanged);main.postDelayed(calendarChanged,1500)}
    }
    private val calendarChanged=Runnable{refreshAgenda(false)}
    private val mediaSequence=java.util.concurrent.atomic.AtomicLong()
    @Volatile private var remoteHidden=false
    private var observed:MediaController?=null
    private var mediaPinnedUntil=0L
    private val mediaCandidates=ConcurrentHashMap<String,MediaController>()
    @Suppress("DEPRECATION") fun rememberMedia(key:String,n:Notification){try{n.extras.getParcelable<android.media.session.MediaSession.Token>(Notification.EXTRA_MEDIA_SESSION)?.let{mediaCandidates[key]=MediaController(this,it)}}catch(_:Exception){}}
    fun forgetMedia(key:String){mediaCandidates.remove(key)}
    private val audioSpectrum by lazy { AudioSpectrum(this){packet->send(packet)} }

    private val mediaCallback=object:MediaController.Callback(){override fun onPlaybackStateChanged(state:PlaybackState?){if(!remoteHidden)sendMediaFast()}
        override fun onMetadataChanged(metadata:android.media.MediaMetadata?){if(!remoteHidden){sendMediaFast();sendMedia()}}
        override fun onAudioInfoChanged(info:MediaController.PlaybackInfo?){if(!remoteHidden)sendMediaFast()}}
    @Volatile private var running = true
    @Volatile private var out: OutputStreamWriter? = null
    @Volatile private var sock: Socket? = null
    private var mlock: WifiManager.MulticastLock? = null

    private var lastCallNumber = ""
    private var ringing = false
    private var ringVol = -1
    private val sentAssets=ConcurrentHashMap.newKeySet<String>()
    private var artIdentity=""
    private var artBytes:ByteArray?=null
    private var artRetry=0L
    private val mediaBusy=java.util.concurrent.atomic.AtomicBoolean(false)
    private var locationStarted=false
    private var locationCancel:CancellationSignal?=null
    private var phoneListener:PhoneStateListener?=null
    private var locationLast:Location?=null
    private var locationName=""
    private var geocodedLocation:Location?=null
    private var geocodedAt=0L
    private val geocodeGate=Any()
    private val locationListener=object:LocationListener {
        override fun onLocationChanged(location:Location){ publishLocation(location) }
        override fun onProviderEnabled(provider:String){}
        override fun onProviderDisabled(provider:String){}
        @Deprecated("Legacy location callback") override fun onStatusChanged(provider:String?,status:Int,extras:Bundle?){}
    }
    private fun permission(p:String)=checkSelfPermission(p)==PackageManager.PERMISSION_GRANTED

    override fun onBind(i: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        instance = this
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel("link", "Kết nối Brick", NotificationManager.IMPORTANCE_MIN))
        val pi = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val n = Notification.Builder(this, "link").setSmallIcon(vn.nguyenxuanthong.nxtdesk.R.drawable.ic_stat_nxt).setContentTitle("NXT Desk").setContentText("Đang gửi thông báo sang Brick").setContentIntent(pi).build()
        if (Build.VERSION.SDK_INT >= 29) startForeground(1, n, android.content.pm.ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE) else startForeground(1, n)
        mlock = (applicationContext.getSystemService(WIFI_SERVICE) as WifiManager).createMulticastLock("nxtdesk").apply { setReferenceCounted(false); acquire() }
        io.execute { beacons() }
        io.execute { connectLoop() }
        registerReceiver(battery, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(alarmChanged, IntentFilter(AlarmManager.ACTION_NEXT_ALARM_CLOCK_CHANGED), Context.RECEIVER_NOT_EXPORTED)
        else registerReceiver(alarmChanged, IntentFilter(AlarmManager.ACTION_NEXT_ALARM_CLOCK_CHANGED))
        watchCalls()
        watchCalendar()
        main.postDelayed(periodic, 3000)
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int):Int {
        watchCalls()
        watchCalendar()
        if(intent?.getBooleanExtra("visible",false)==true && (permission(Manifest.permission.ACCESS_FINE_LOCATION)||permission(Manifest.permission.ACCESS_COARSE_LOCATION))) {
            try {if(Build.VERSION.SDK_INT>=29){val nm=getSystemService(NotificationManager::class.java);val n=nm.activeNotifications.firstOrNull{it.id==1}?.notification
                if(n!=null)startForeground(1,n,android.content.pm.ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE or android.content.pm.ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION)}
                refreshLocation()
            }catch(_:SecurityException){}catch(_:Exception){}
        }
        return START_STICKY
    }

    override fun onDestroy() {
        running = false; instance = null
        try { sock?.close() } catch (_: Exception) {}
        try { unregisterReceiver(battery) } catch (_: Exception) {}
        try { unregisterReceiver(alarmChanged) } catch (_: Exception) {}
        try {(getSystemService(LOCATION_SERVICE) as LocationManager).removeUpdates(locationListener)}catch(_:Exception){}
        locationCancel?.cancel()
        try {phoneListener?.let{(getSystemService(TELEPHONY_SERVICE) as TelephonyManager).listen(it,PhoneStateListener.LISTEN_NONE)}}catch(_:Exception){}
        if(calendarObserverRegistered)contentResolver.unregisterContentObserver(calendarObserver)
        agendaIo.shutdownNow();audioSpectrum.close();io.shutdownNow();tx.shutdownNow();events.shutdownNow();observed?.unregisterCallback(mediaCallback)
        mlock?.release(); main.removeCallbacksAndMessages(null)
        super.onDestroy()
    }

    /* ---------- discovery & connection ---------- */
    private fun beacons() {
        try {
            DatagramSocket(null).use { s ->
                s.reuseAddress = true; s.broadcast = true; s.bind(InetSocketAddress(BEACON)); s.soTimeout = 3000
                val buf = ByteArray(1024)
                while (running) {
                    try {
                        val p = DatagramPacket(buf, buf.size); s.receive(p)
                        val j = JSONObject(String(p.data, 0, p.length, Charsets.UTF_8))
                        if (j.optString("t") != "nxtdesk") continue
                        val ip = p.address.hostAddress ?: continue
                        discovered[ip] = j.optString("name", "NXT Brick")
                        val pr = Prefs.p(this)
                        if (pr.getString("brickName", "") == j.optString("name") && pr.getString("ip", "") != ip) pr.edit().putString("ip", ip).apply()
                    } catch (_: java.net.SocketTimeoutException) {}
                }
            }
        } catch (_: Exception) {}
    }

    private fun hello(): JSONObject = JSONObject().put("t", "hello").put("role", "android").put("name", Build.MODEL).put("ver", "2.1")

    /** Pair with a code from the Brick. Runs on a worker thread. */
    fun pair(ip: String, code: String, done: (Boolean) -> Unit) {
        io.execute {
            val ok = try {
                Socket().use { s ->
                    s.connect(InetSocketAddress(ip, PORT), 4000); s.soTimeout = 5000
                    val w = OutputStreamWriter(s.getOutputStream(), Charsets.UTF_8)
                    w.write(hello().put("code", code).toString() + "\n"); w.flush()
                    val r = JSONObject(BufferedReader(InputStreamReader(s.getInputStream(), Charsets.UTF_8)).readLine() ?: "{}")
                    if (r.optString("t") == "welcome") { Prefs.p(this).edit().putString("ip", ip).putString("token", r.optString("token")).putString("brickName", r.optString("name")).apply(); true } else false
                }
            } catch (_: Exception) { false }
            try { sock?.close() } catch (_: Exception) {}
            main.post { done(ok) }
        }
    }

    private fun connectLoop() {
        while (running) {
            val pr = Prefs.p(this); val ip = pr.getString("ip", "") ?: ""; val token = pr.getString("token", "") ?: ""
            if (ip.isEmpty() || token.isEmpty()) { status = "Chưa ghép đôi"; Thread.sleep(1500); continue }
            try {
                status = "Đang kết nối $ip…"
                val s = Socket(); s.connect(InetSocketAddress(ip, PORT), 4000); s.tcpNoDelay = true; s.keepAlive = true
                val w = OutputStreamWriter(s.getOutputStream(), Charsets.UTF_8)
                w.write(hello().put("token", token).toString() + "\n"); w.flush()
                val r = BufferedReader(InputStreamReader(s.getInputStream(), Charsets.UTF_8))
                val first = JSONObject(r.readLine() ?: "{}")
                if (first.optString("t") != "welcome") { status = "Brick từ chối · cần ghép đôi lại"; pr.edit().remove("token").apply(); s.close(); continue }
                sentAssets.clear(); sock = s; out = w
                status = "Đã kết nối ${first.optString("name", "Brick")} ($ip)"
                main.post { sendTime(); sendBattery(); sendAlarm(); sendMissed(); sendMedia(); sendAgendaCache();refreshAgenda(true); locationLast?.let{publishLocation(it)} ?: sendLocation() }
                while (running) {
                    val line = r.readLine() ?: break
                    try { handle(JSONObject(line)) } catch (_: Exception) {}
                }
            } catch (_: Exception) {}
            main.post{audioSpectrum.close()};out = null; try { sock?.close() } catch (_: Exception) {}
            status = "Mất kết nối Brick · thử lại…"
            Thread.sleep(3000)
        }
    }

    fun send(j: JSONObject) {
        val w = out ?: return
        tx.execute { try { synchronized(w) { w.write(j.toString() + "\n"); w.flush() } } catch (_: Exception) { if(out===w)try { sock?.close() } catch (_: Exception) {} } }
    }

    /* ---------- commands from the Brick ---------- */
    private fun handle(j: JSONObject) {
        when (j.optString("t")) {
            "reply" -> main.post {
                var ok = NotifListener.reply(j.optString("id"), j.optString("text"))
                if (!ok && j.optInt("sms") == 1 && lastCallNumber.isNotEmpty()) ok=sms(lastCallNumber, j.optString("text"))
                send(JSONObject().put("t","reply_ack").put("id",j.optString("id")).put("ok",ok))
            }
            "cal_request" -> main.post { sendAgendaCache();refreshAgenda(false) }
            "loc_request" -> main.post { refreshLocation() }
            "call" -> main.post {
                if(j.optString("id").isNotBlank()&&j.optString("op")!="silence"){val ok=NotifListener.callAction(j.optString("id"),j.optString("op"));send(JSONObject().put("t","call_ack").put("ok",ok));return@post}
                when (j.optString("op")) {
                    "silence" -> silence(true)
                    "reject" -> { val rejected = reject(); val m = j.optString("sms"); if (rejected && m.isNotEmpty() && lastCallNumber.isNotEmpty()) sms(lastCallNumber, m) }
                }
            }
            "find" -> main.post { findPhone(j.optInt("sec", 30)) }
            "dismiss" -> main.post { NotifListener.dismiss(j.optString("id")) }
            "media" -> main.post { mediaControl(j.optString("op"), j.optInt("v", -1),j.optInt("step",0),j.optLong("id",0)) }
            "subscription" -> {val old=remoteHidden;remoteHidden=j.optBoolean("hidden",false);main.post{audioSpectrum.setWanted(!remoteHidden&&j.optBoolean("spectrum",false)&&Prefs.p(this).getBoolean("spectrum",false));if(old&&!remoteHidden){sendMediaFast();sendMedia()}}}
            "pong" -> {}
        }
    }

    private fun sms(num: String, text: String):Boolean {
        if(!permission(Manifest.permission.SEND_SMS))return false
        return try { (if (Build.VERSION.SDK_INT >= 31) getSystemService(SmsManager::class.java) else @Suppress("DEPRECATION") SmsManager.getDefault()).sendTextMessage(num, null, text, null, null);true } catch (_: Exception) {false}
    }
    private fun silence(on: Boolean) {
        val am = getSystemService(AUDIO_SERVICE) as AudioManager
        try {
            if (on && ringVol < 0) { ringVol = am.getStreamVolume(AudioManager.STREAM_RING); am.adjustStreamVolume(AudioManager.STREAM_RING, AudioManager.ADJUST_MUTE, 0) }
            if (!on && ringVol >= 0) { am.adjustStreamVolume(AudioManager.STREAM_RING, AudioManager.ADJUST_UNMUTE, 0); ringVol = -1 }
        } catch (_: Exception) {}
    }
    @Suppress("DEPRECATION")
    private fun reject(): Boolean {
        if (Build.VERSION.SDK_INT < 28 || checkSelfPermission(Manifest.permission.ANSWER_PHONE_CALLS) != PackageManager.PERMISSION_GRANTED) return false
        return try { (getSystemService(TELECOM_SERVICE) as TelecomManager).endCall() }
        catch (_: SecurityException) { false }
        catch (_: Exception) { false }
    }
    private fun findPhone(sec: Int) {
        try {
            val r = RingtoneManager.getRingtone(this, RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM) ?: RingtoneManager.getDefaultUri(RingtoneManager.TYPE_RINGTONE))
            r.audioAttributes = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build()
            r.play(); main.postDelayed({ r.stop() }, sec * 1000L)
        } catch (_: Exception) {}
    }

    /* ---------- calls ---------- */
    @Suppress("DEPRECATION")
    private fun watchCalls() {
        if(!permission(Manifest.permission.READ_PHONE_STATE)||phoneListener!=null)return
        val tm = getSystemService(TELEPHONY_SERVICE) as TelephonyManager
        try {
            val listener=object : PhoneStateListener() {
                override fun onCallStateChanged(state: Int, number: String?) {
                    when (state) {
                        TelephonyManager.CALL_STATE_RINGING -> {
                            ringing = true; lastCallNumber = number ?: ""
                            send(JSONObject().put("t", "call").put("op", "ring").put("app", "Điện thoại").put("from", contact(lastCallNumber)).put("num", lastCallNumber))
                        }
                        TelephonyManager.CALL_STATE_OFFHOOK -> if (ringing) { ringing = false; silence(false); send(JSONObject().put("t", "call").put("op", "end").put("app","Điện thoại").put("how", 0)) }
                        TelephonyManager.CALL_STATE_IDLE -> { if (ringing) { ringing = false; silence(false); send(JSONObject().put("t", "call").put("op", "end").put("app","Điện thoại").put("how", 2)) }; main.postDelayed({ sendMissed() }, 2500) }
                    }
                }
            }
            tm.listen(listener,PhoneStateListener.LISTEN_CALL_STATE);phoneListener=listener
        } catch (_: SecurityException) {} catch (_: Exception) {}
    }
    fun incomingSms(number:String,text:String,stamp:Long){sendNotification(JSONObject().put("t","notif").put("id","sms:$stamp:$number").put("app","SMS").put("from",contact(number)).put("text",text).put("reply",false),"com.google.android.apps.messaging",null)}
    private fun contact(num: String): String {
        if (num.isEmpty()) return "Chưa xác định người gọi"
        return try {
            val uri = android.net.Uri.withAppendedPath(ContactsContract.PhoneLookup.CONTENT_FILTER_URI, android.net.Uri.encode(num))
            contentResolver.query(uri, arrayOf(ContactsContract.PhoneLookup.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else num } ?: num
        } catch (_: Exception) { num }
    }

    /* ---------- battery, media, calendar ---------- */
    private var lastBat = -1
    private var lastChg = -1
    private val battery = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            val l = i.getIntExtra(BatteryManager.EXTRA_LEVEL, -1); val s = i.getIntExtra(BatteryManager.EXTRA_SCALE, 100); val v = if (l >= 0) l * 100 / s else -1
            val st = i.getIntExtra(BatteryManager.EXTRA_STATUS, -1)
            val chg = if (st == BatteryManager.BATTERY_STATUS_CHARGING || st == BatteryManager.BATTERY_STATUS_FULL || i.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) != 0) 1 else 0
            if (v != lastBat || chg != lastChg) { lastBat = v; lastChg = chg; sendBattery() }
        }
    }
    private fun sendBattery() { if (lastBat >= 0) send(JSONObject().put("t", "bat").put("v", lastBat).put("chg", lastChg)) }

    /* 2.1: next alarm, unseen missed calls and the phone clock for the Brick */
    private val alarmChanged = object : BroadcastReceiver() { override fun onReceive(c: Context, i: Intent) { sendAlarm() } }
    private fun sendAlarm() {
        val at = try { (getSystemService(ALARM_SERVICE) as AlarmManager).nextAlarmClock?.triggerTime ?: 0L } catch (_: Exception) { 0L }
        send(JSONObject().put("t", "alarm").put("at", at))
    }
    private var lastMissed = ""
    private fun sendMissed(force: Boolean = true) {
        if (!permission(Manifest.permission.READ_CALL_LOG)) return
        io.execute {
            var n = 0; var from = ""; var at = 0L
            try {
                contentResolver.query(CallLog.Calls.CONTENT_URI, arrayOf(CallLog.Calls.NUMBER, CallLog.Calls.CACHED_NAME, CallLog.Calls.DATE),
                    "${CallLog.Calls.TYPE}=? AND ${CallLog.Calls.NEW}=1", arrayOf(CallLog.Calls.MISSED_TYPE.toString()), "${CallLog.Calls.DATE} DESC")?.use { c ->
                    n = c.count
                    if (c.moveToFirst()) { val num = c.getString(0) ?: ""; from = c.getString(1)?.takeIf { it.isNotBlank() } ?: contact(num); at = c.getLong(2) }
                }
            } catch (_: Exception) { return@execute }
            val key = "$n|$from|$at"
            if (force || key != lastMissed) { lastMissed = key; send(JSONObject().put("t", "missed").put("n", n).put("from", from).put("at", at)) }
        }
    }
    private fun sendTime() { send(JSONObject().put("t", "time").put("now", System.currentTimeMillis())) }

    private fun controller():MediaController? {
        val all=ArrayList<MediaController>()
        try{all.addAll((getSystemService(MEDIA_SESSION_SERVICE) as MediaSessionManager).getActiveSessions(ComponentName(this,NotifListener::class.java)))}catch(_:Exception){}
        all.addAll(mediaCandidates.values)
        if(all.isEmpty())all.addAll(NotifListener.instance?.mediaControllers().orEmpty())
        val sessions=all.distinctBy{it.sessionToken}
        val c=sessions.firstOrNull{SystemClock.elapsedRealtime()<mediaPinnedUntil&&it.sessionToken==observed?.sessionToken}
            ?:sessions.firstOrNull{it.playbackState?.state==PlaybackState.STATE_PLAYING}
            ?:sessions.firstOrNull{it.metadata!=null}?:sessions.firstOrNull()
        mediaStatus=if(c==null)"Chưa có phiên nhạc · bật quyền đọc thông báo, mở trình phát" else "Trình phát: ${c.packageName} · "+if(c.playbackInfo?.playbackType==MediaController.PlaybackInfo.PLAYBACK_TYPE_REMOTE)"thiết bị từ xa" else "âm lượng điện thoại"
        return c
    }
    private fun mediaVolume(c:MediaController?):Int {
        val info=c?.playbackInfo
        if(info!=null&&info.maxVolume>0)return (info.currentVolume*100.0/info.maxVolume).toInt()
        val am=getSystemService(AUDIO_SERVICE) as AudioManager;return (am.getStreamVolume(AudioManager.STREAM_MUSIC)*100.0/am.getStreamMaxVolume(AudioManager.STREAM_MUSIC).coerceAtLeast(1)).toInt()
    }
    private fun bindController(c:MediaController?){if(observed?.sessionToken!=c?.sessionToken){observed?.unregisterCallback(mediaCallback);observed=c;c?.registerCallback(mediaCallback,main)}}
    fun refreshMedia(){main.post{sendMediaFast();sendMedia()}}
    private fun sendMedia() {
        if(remoteHidden)return
        if(!mediaBusy.compareAndSet(false,true))return
        io.execute { try {
        val seq=mediaSequence.incrementAndGet()
        val c = controller(); main.post{bindController(c)};val md = c?.metadata; val st = c?.playbackState
        val playing = st?.state == PlaybackState.STATE_PLAYING
        val pos = if (st == null) 0L else st.position + if (playing) ((SystemClock.elapsedRealtime() - st.lastPositionUpdateTime) * st.playbackSpeed).toLong() else 0L
        val am = getSystemService(AUDIO_SERVICE) as AudioManager
        val cover=md?.getBitmap(android.media.MediaMetadata.METADATA_KEY_ALBUM_ART) ?: md?.getBitmap(android.media.MediaMetadata.METADATA_KEY_ART) ?: md?.getBitmap(android.media.MediaMetadata.METADATA_KEY_DISPLAY_ICON)
        val uri=md?.getString(android.media.MediaMetadata.METADATA_KEY_ALBUM_ART_URI) ?: md?.getString(android.media.MediaMetadata.METADATA_KEY_ART_URI) ?: md?.getString(android.media.MediaMetadata.METADATA_KEY_DISPLAY_ICON_URI)
        val identity="${c?.packageName}|${md?.getString(android.media.MediaMetadata.METADATA_KEY_TITLE)}|${md?.getString(android.media.MediaMetadata.METADATA_KEY_ARTIST)}|$uri"
        if(identity!=artIdentity || (artBytes==null && SystemClock.elapsedRealtime()>artRetry)){
            artIdentity=identity;artBytes=null;artRetry=SystemClock.elapsedRealtime()+15000
            val loaded=if(cover==null&&uri!=null)MediaAssets.fromUri(this,uri)else null
            val picture=cover?:loaded
            if(picture!=null)try{artBytes=MediaAssets.encode(picture).takeIf{it.isNotEmpty()}}catch(_:Exception){}
            loaded?.recycle()
        }
        val art=artBytes?.let{sendAsset(it,"cover")}?:""
        send(JSONObject().put("media_seq",seq).put("art",art).put("t", "media").put("title", md?.getString(android.media.MediaMetadata.METADATA_KEY_TITLE) ?: "")
            .put("artist", md?.getString(android.media.MediaMetadata.METADATA_KEY_ARTIST) ?: "").put("album", md?.getString(android.media.MediaMetadata.METADATA_KEY_ALBUM) ?: "")
            .put("state", if (c == null) 0 else if (playing) 1 else 2).put("pos", pos).put("dur", md?.getLong(android.media.MediaMetadata.METADATA_KEY_DURATION) ?: 0)
            .put("vol",mediaVolume(c)).put("seek",canSeek(st)))
            } catch(_:Exception){} finally {mediaBusy.set(false)} }
    }
    private fun sendMediaFast(){try{
        val seq=mediaSequence.incrementAndGet()
        val c=controller();val md=c?.metadata;val st=c?.playbackState;val playing=st?.state==PlaybackState.STATE_PLAYING
        val am=getSystemService(AUDIO_SERVICE) as AudioManager
        send(JSONObject().put("t","media").put("media_seq",seq).put("title",md?.getString(android.media.MediaMetadata.METADATA_KEY_TITLE)?:"")
            .put("artist",md?.getString(android.media.MediaMetadata.METADATA_KEY_ARTIST)?:"").put("album",md?.getString(android.media.MediaMetadata.METADATA_KEY_ALBUM)?:"")
            .put("state",if(c==null)0 else if(playing)1 else 2).put("pos",st?.position?:0L).put("dur",md?.getLong(android.media.MediaMetadata.METADATA_KEY_DURATION)?:0L)
            .put("vol",mediaVolume(c)).put("seek",canSeek(st)))
    }catch(_:Exception){}}
    /* 1.9: Brick asks for "seek" only when the player says it can. */
    private fun canSeek(st:PlaybackState?):Boolean{val a=st?.actions?:0L;return (a and (PlaybackState.ACTION_SEEK_TO or PlaybackState.ACTION_FAST_FORWARD or PlaybackState.ACTION_REWIND))!=0L}
    private val mediaDone=LinkedHashMap<Long,JSONObject>()
    private fun mediaControl(op: String, v: Int,step:Int=0,id:Long=0) {
        if(id!=0L&&mediaDone.containsKey(id)){send(mediaDone[id]!!);sendMediaFast();return;}
        mediaPinnedUntil=SystemClock.elapsedRealtime()+4000
        var ok=false;var error=""
        try {
            val am=getSystemService(AUDIO_SERVICE) as AudioManager
            val c=controller();if(c!=null){bindController(c);mediaPinnedUntil=SystemClock.elapsedRealtime()+4000}
            if(op=="vol"){
                val info=c?.playbackInfo;val direction=if(step>0)AudioManager.ADJUST_RAISE else AudioManager.ADJUST_LOWER
                if(c!=null&&info!=null){
                    if(info.volumeControl==android.media.VolumeProvider.VOLUME_CONTROL_FIXED)error="Thiết bị phát từ xa không cho điều chỉnh âm lượng"
                    else {if(step!=0)c.adjustVolume(direction,AudioManager.FLAG_SHOW_UI)else c.setVolumeTo(MediaMath.target(info.currentVolume,info.maxVolume,v,0),AudioManager.FLAG_SHOW_UI);ok=true}
                }else{
                    if(am.isVolumeFixed)error="Android khóa âm lượng của thiết bị này"
                    else {if(step!=0)am.adjustStreamVolume(AudioManager.STREAM_MUSIC,direction,0)
                          else am.setStreamVolume(AudioManager.STREAM_MUSIC,MediaMath.target(am.getStreamVolume(AudioManager.STREAM_MUSIC),am.getStreamMaxVolume(AudioManager.STREAM_MUSIC),v,0),0)
                          ok=true}
                }
            }else if(op=="seek"){
                /* v: target position in ms (from the Brick's estimate); step: ±ms for players that only fast-forward/rewind */
                val st=c?.playbackState;val actions=st?.actions?:0L
                if(c!=null&&st!=null&&(actions and PlaybackState.ACTION_SEEK_TO)!=0L){
                    val now=if(st.state==PlaybackState.STATE_PLAYING)st.position+((SystemClock.elapsedRealtime()-st.lastPositionUpdateTime)*st.playbackSpeed).toLong() else st.position
                    val target=if(v>=0)v.toLong() else now+step
                    c.transportControls.seekTo(if(target<0L)0L else target);ok=true
                }else if(c!=null&&(actions and (PlaybackState.ACTION_FAST_FORWARD or PlaybackState.ACTION_REWIND))!=0L){
                    if(step>=0)c.transportControls.fastForward() else c.transportControls.rewind();ok=true
                }else error="Trình phát này không hỗ trợ tua"
            }else{
                val actions=c?.playbackState?.actions?:0L;val playing=c?.playbackState?.state==PlaybackState.STATE_PLAYING
                val operation=if(op=="toggle")if(playing)"pause" else "play" else op
                val required=when(operation){"next"->PlaybackState.ACTION_SKIP_TO_NEXT;"prev"->PlaybackState.ACTION_SKIP_TO_PREVIOUS;"play"->PlaybackState.ACTION_PLAY;else->PlaybackState.ACTION_PAUSE}
                if(c!=null&&actions and required!=0L){when(operation){"next"->c.transportControls.skipToNext();"prev"->c.transportControls.skipToPrevious();"play"->c.transportControls.play();else->c.transportControls.pause()};ok=true}
                else{
                    val key=when(operation){"next"->KeyEvent.KEYCODE_MEDIA_NEXT;"prev"->KeyEvent.KEYCODE_MEDIA_PREVIOUS;"play"->KeyEvent.KEYCODE_MEDIA_PLAY;else->KeyEvent.KEYCODE_MEDIA_PAUSE}
                    val now=SystemClock.uptimeMillis();val down=KeyEvent(now,now,KeyEvent.ACTION_DOWN,key,0);val up=KeyEvent(now,now+1,KeyEvent.ACTION_UP,key,0)
                    val routed=if(c!=null)c.dispatchMediaButtonEvent(down).also{c.dispatchMediaButtonEvent(up)}else false
                    if(!routed){am.dispatchMediaKeyEvent(down);am.dispatchMediaKeyEvent(up)};ok=true
                }
            }
        }catch(e:Exception){error=e.message?:"Không điều khiển được trình phát"}
        val ack=JSONObject().put("t","media_ack").put("id",id).put("op",op).put("ok",ok).put("error",error);if(id!=0L){mediaDone[id]=ack;while(mediaDone.size>64)mediaDone.remove(mediaDone.keys.first())};send(ack)
        main.postDelayed({sendMediaFast();sendMedia()},250)
    }
    private fun watchCalendar() {
        if(calendarObserverRegistered||!permission(Manifest.permission.READ_CALENDAR))return
        try {contentResolver.registerContentObserver(CalendarContract.CONTENT_URI,true,calendarObserver);calendarObserverRegistered=true}catch(_:Exception){}
    }
    private val agendaLock=Any()
    private fun updateAgenda(key:String,value:JSONArray,status:String) {
        synchronized(agendaLock) {
            val pr=Prefs.p(this)
            val cache=try{JSONObject(pr.getString("agenda_cache","{}")?:"{}")}catch(_:Exception){JSONObject()}
            cache.put("t","cal").put("v",2).put(key,value).put(key+"_at",System.currentTimeMillis()/1000)
            if(key=="events")cache.put("calendar_status",status) else cache.put("tasks_status",status)
            pr.edit().putString("agenda_cache",cache.toString()).apply()
            send(cache)
        }
    }
    private fun sendAgendaCache() {
        val cache=try{JSONObject(Prefs.p(this).getString("agenda_cache","{}")?:"{}")}catch(_:Exception){JSONObject()}
        cache.remove("notes");cache.remove("notes_at");cache.remove("tasks_status")
        if(cache.length()>0){cache.put("t","cal").put("cached",true);send(cache)}
    }
    fun refreshAgenda(force:Boolean=false) {
        if(!running)return
        watchCalendar()
        agendaIo.execute {
            if(force||SystemClock.elapsedRealtime()-agendaAt>2500) {
                agendaAt=SystemClock.elapsedRealtime()
                try {
                    if(!permission(Manifest.permission.READ_CALENDAR))agendaStatus="Lịch · cần cấp quyền đọc lịch"
                    else {
                        val start=java.time.LocalDate.now().atStartOfDay(java.time.ZoneId.systemDefault()).toInstant().toEpochMilli()
                        val end=java.time.LocalDate.now().plusDays(30).atStartOfDay(java.time.ZoneId.systemDefault()).toInstant().toEpochMilli()
                        val uri=CalendarContract.Instances.CONTENT_URI.buildUpon().also{ContentUris.appendId(it,start);ContentUris.appendId(it,end)}.build()
                        val rows=JSONArray()
                        val projection=arrayOf(CalendarContract.Instances.BEGIN,CalendarContract.Instances.END,CalendarContract.Instances.TITLE,CalendarContract.Instances.EVENT_LOCATION,CalendarContract.Instances.CALENDAR_DISPLAY_NAME,CalendarContract.Instances.ALL_DAY,CalendarContract.Instances.EVENT_ID,CalendarContract.Events.ACCOUNT_TYPE)
                        val selection=CalendarContract.Calendars.VISIBLE+"=1 AND ("+CalendarContract.Events.STATUS+" IS NULL OR "+CalendarContract.Events.STATUS+"!=2)"
                        val cursor=contentResolver.query(uri,projection,selection,null,CalendarContract.Instances.BEGIN+" ASC")?:throw IllegalStateException("Calendar unavailable")
                        cursor.use { c->while(c.moveToNext()&&rows.length()<64) {
                            if(!c.getString(7).orEmpty().contains("google",true))continue
                            val allDay=c.getInt(5)==1
                            val begin=if(allDay)AgendaData.allDayLocal(c.getLong(0)) else c.getLong(0)/1000
                            val finish=if(allDay)AgendaData.allDayLocal(c.getLong(1)) else c.getLong(1)/1000
                            rows.put(JSONObject().put("id",c.getLong(6).toString()+":"+begin).put("t",begin).put("end",finish).put("all_day",allDay)
                                .put("n",c.getString(2).orEmpty().take(80)).put("w",c.getString(3).orEmpty().take(80)).put("cal",c.getString(4).orEmpty().take(40)).put("src",0))
                        }}
                        agendaStatus="Google Calendar · ${rows.length()} lịch hẹn · 30 ngày"
                        updateAgenda("events",rows,agendaStatus)
                    }
                }catch(_:SecurityException){agendaStatus="Lịch · quyền đọc đã bị thu hồi, giữ bản lưu"}
                 catch(_:Exception){agendaStatus="Lịch · chưa đọc được, giữ bản lưu"}
            }
            send(JSONObject().put("t","cal").put("calendar_status",agendaStatus))

        }
    }


    fun sendAsset(data:ByteArray,kind:String):String {
        if(data.isEmpty()||data.size>65536)return ""
        val id=MediaAssets.id(data)
        if(out!=null && sentAssets.add(id))send(JSONObject().put("t","asset").put("id",id).put("kind",kind).put("data",MediaAssets.base64(data)))
        return id
    }
    private val smsSeen=java.util.concurrent.ConcurrentHashMap<String,Long>()
    fun sendEvent(j:JSONObject){events.execute{send(j)}}
    fun sendNotification(j:JSONObject,pkg:String,fallback:android.graphics.drawable.Icon?=null) {
        if(j.optString("app")=="SMS"){val key=j.optString("from")+"|"+j.optString("text");val now=SystemClock.elapsedRealtime();val old=smsSeen.put(key,now);if(old!=null&&now-old<2000)return;if(smsSeen.size>128)smsSeen.entries.removeIf{now-it.value>10000}}
        events.execute {
        val image=MediaAssets.icon(this,pkg) ?: try{fallback?.loadDrawable(this)?.let{MediaAssets.drawable(it)}}catch(_:Exception){null};if(image!=null)j.put("icon",sendAsset(image,"icon"))
        j.put("pkg",pkg);send(j)
    } }
    fun refreshLocation() {
        if(!permission(Manifest.permission.ACCESS_FINE_LOCATION)&&!permission(Manifest.permission.ACCESS_COARSE_LOCATION)){locationStatus="Cần cấp quyền vị trí cho NXT Desk";return}
        locationStatus="Đang lấy vị trí mới…"
        val lm=getSystemService(LOCATION_SERVICE) as LocationManager
        try {
            if(locationStarted)lm.removeUpdates(locationListener)
            run {
                var registered=false
                for(provider in listOf(LocationManager.GPS_PROVIDER,LocationManager.NETWORK_PROVIDER)) {
                    try {if(lm.isProviderEnabled(provider)){lm.requestLocationUpdates(provider,60_000L,50f,locationListener,Looper.getMainLooper());registered=true}}catch(_:SecurityException){}catch(_:Exception){}
                }
                locationStarted=registered
            }
            if(!locationStarted){locationStatus="Bật Vị trí/GPS của điện thoại rồi thử lại";return}
            if(Build.VERSION.SDK_INT>=30){locationCancel?.cancel();locationCancel=CancellationSignal()
                val provider=if(permission(Manifest.permission.ACCESS_FINE_LOCATION)&&lm.isProviderEnabled(LocationManager.GPS_PROVIDER))LocationManager.GPS_PROVIDER else LocationManager.NETWORK_PROVIDER
                lm.getCurrentLocation(provider,locationCancel,main::post){loc->if(loc!=null)publishLocation(loc)}
            }
            sendLocation()
        }catch(_:SecurityException){}catch(_:Exception){}
    }
    @Suppress("DEPRECATION")
    private fun sendLocation() {
        if(!permission(Manifest.permission.ACCESS_FINE_LOCATION)&&!permission(Manifest.permission.ACCESS_COARSE_LOCATION))return
        val lm=getSystemService(LOCATION_SERVICE) as LocationManager
        val loc=listOf(LocationManager.GPS_PROVIDER,LocationManager.NETWORK_PROVIDER,LocationManager.PASSIVE_PROVIDER)
            .mapNotNull{try{lm.getLastKnownLocation(it)}catch(_:SecurityException){null}catch(_:Exception){null}}
            .filter{SystemClock.elapsedRealtimeNanos()-it.elapsedRealtimeNanos<300_000_000_000L}.maxByOrNull{it.elapsedRealtimeNanos}?:return
        publishLocation(loc)
    }
    @Suppress("DEPRECATION")
    private fun publishLocation(loc:Location) {
        if(System.currentTimeMillis()-loc.time>600_000 || loc.accuracy>5000)return
        locationLast=loc
        io.execute {
            var name:String
            synchronized(geocodeGate) {
                name=locationName
                if(name.isEmpty()||geocodedLocation==null||geocodedLocation!!.distanceTo(loc)>150||SystemClock.elapsedRealtime()-geocodedAt>1_800_000){
                    name=LocationAddress.resolve(this,loc)
                    if(name.isNotEmpty()){locationName=name;geocodedLocation=Location(loc);geocodedAt=SystemClock.elapsedRealtime()}
                }
            }
            if(name.isEmpty())name="%.5f, %.5f".format(java.util.Locale.US,loc.latitude,loc.longitude)
            locationStatus="$name · ±${loc.accuracy.toInt()} m"
            send(JSONObject().put("t","loc").put("lat",loc.latitude).put("lon",loc.longitude).put("name",name).put("accuracy",loc.accuracy.toDouble()).put("at",loc.time/1000).put("provider",loc.provider?:""))
        }
    }

    private var tick = 0
    private val periodic = object : Runnable {
        override fun run() {
            tick++
            send(JSONObject().put("t", "ping"))
            sendMedia()
            if (tick % 60 == 0 && out!=null) refreshAgenda(true)   // every 5 minutes while connected
            if (tick % 12 == 0 && out!=null) sendMissed(false)     // a minute: seen on the phone → count drops
            if (tick % 720 == 0 && out!=null) sendTime()           // hourly clock hint for the Brick
            if (tick % 120 == 0) sendLocation()   // every ~30 minutes
            main.postDelayed(this, 5000)
        }
    }
}

class BootReceiver : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) { if (Prefs.p(c).getString("token", "")?.isNotEmpty() == true) LinkService.start(c) }
}
