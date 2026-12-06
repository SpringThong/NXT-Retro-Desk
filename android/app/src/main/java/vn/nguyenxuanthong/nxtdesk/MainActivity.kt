// SPDX-License-Identifier: GPL-3.0-only
// NXT Retro Desk — Android companion: pairing and permissions screen.
// Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông).
package vn.nguyenxuanthong.nxtdesk

import android.Manifest
import android.app.Activity
import android.content.ComponentName
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.Settings
import android.text.InputType
import android.view.Gravity
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.*

class MainActivity : Activity() {
    private val ui = Handler(Looper.getMainLooper())
    private lateinit var status: TextView
    private lateinit var media:TextView
    private lateinit var agenda:TextView
    private lateinit var gps:TextView
    private lateinit var list: LinearLayout
    private lateinit var ip: EditText
    private lateinit var code: EditText
    private var shown = emptySet<String>()

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun text(s: String, size: Float = 15f, bold: Boolean = false, color: Int = Color.parseColor("#15181A")) = TextView(this).apply {
        text = s; textSize = size; setTextColor(color); if (bold) typeface = Typeface.DEFAULT_BOLD; setPadding(0, dp(6), 0, dp(6))
    }
    private fun button(s: String, onClick: () -> Unit) = Button(this).apply { text = s; isAllCaps = false; setOnClickListener { onClick() } }

    override fun onCreate(b: Bundle?) {
        super.onCreate(b)
        val root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setPadding(dp(20), dp(28), dp(20), dp(20)); setBackgroundColor(Color.parseColor("#ECEEEA")) }
        root.addView(ImageView(this).apply { setImageResource(vn.nguyenxuanthong.nxtdesk.R.drawable.ic_launcher) }, dp(64), dp(64))
        root.addView(text("NXT Desk · 2.0", 28f, true))
        root.addView(text("Gửi tin nhắn, cuộc gọi, pin, nhạc và lịch từ điện thoại sang TrimUI Brick.", 14f, color = Color.parseColor("#6B6F72")))
        status = text("", 15f, true, Color.parseColor("#FF5A36")); root.addView(status)
        root.addView(text("Brick đang phát trên Wi-Fi này", 13f, color = Color.parseColor("#6B6F72")))
        list = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }; root.addView(list)
        ip = EditText(this).apply { hint = "hoặc nhập IP của Brick"; inputType = InputType.TYPE_CLASS_PHONE }; root.addView(ip)
        code = EditText(this).apply { hint = "Mã 6 số trên Brick (MENU → Ghép đôi)"; inputType = InputType.TYPE_CLASS_NUMBER; textSize = 22f; gravity = Gravity.CENTER }; root.addView(code)
        root.addView(button("Ghép đôi") { pair() })
        root.addView(button("Lấy GPS mới · dùng vị trí chính xác") { LinkService.start(this); ui.postDelayed({ LinkService.instance?.refreshLocation() },400) })
        gps=text(LinkService.locationStatus,12f);root.addView(gps)
        media=text("",12f);root.addView(media)
        root.addView(button("Làm mới quyền và trình phát nhạc") { if(hasListener()){android.service.notification.NotificationListenerService.requestRebind(ComponentName(this,NotifListener::class.java));LinkService.start(this);ui.postDelayed({LinkService.instance?.refreshMedia()},500)}else startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS)) })
        root.addView(button("Bật phổ thật từ âm thanh phát · không dùng micro") { Prefs.p(this).edit().putBoolean("spectrum",true).apply();requestPermissions(arrayOf(Manifest.permission.RECORD_AUDIO),9) })
        root.addView(button("Tắt phổ thật") {Prefs.p(this).edit().putBoolean("spectrum",false).apply();LinkService.spectrumStatus="Phổ thật đã tắt"})
        root.addView(text("Google Calendar",20f,true))
        agenda=text("",13f);root.addView(agenda)
        root.addView(button("Cấp quyền và đồng bộ Google Calendar") {requestPermissions(arrayOf(Manifest.permission.READ_CALENDAR),15)})
        root.addView(button("Đồng bộ lịch ngay") {LinkService.start(this);ui.postDelayed({LinkService.instance?.refreshAgenda(true)},400)})
        root.addView(text("NXT Retro Desk 2.0",20f,true))
        root.addView(text("Tác giả: Nguyễn Xuân Thông (Spring Thông)\nBrick / Brick Pro · NX Redux / NextUI / Stock · Windows / Android / iPhone",14f))
        root.addView(button("Hướng dẫn cài và sử dụng") {openLink("https://github.com/SpringThong/NXT-Retro-Desk#huong-dan")})
        root.addView(button("Kiểm tra bản mới trên GitHub") {openLink("https://github.com/SpringThong/NXT-Retro-Desk/releases/latest")})
        root.addView(button("Ủng hộ tác giả / Donate") {openLink("https://nxt-retro-website.vercel.app/#support")})
        root.addView(text("Quyền cần cấp", 13f, color = Color.parseColor("#6B6F72")))
        root.addView(button("1 · Đọc thông báo (bắt buộc)") { startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS)) })
        root.addView(button("2 · Cuộc gọi, danh bạ, SMS, lịch, vị trí") { askRuntime() })
        root.addView(button("3 · Không tối ưu pin cho NXT Desk") { startActivity(Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS)) })
        root.addView(text("Mẹo: giữ điện thoại và Brick cùng mạng Wi-Fi. Trả lời nhanh dùng nút trả lời của chính ứng dụng (Zalo, Messenger, SMS…).", 12f, color = Color.parseColor("#6B6F72")))
        setContentView(ScrollView(this).apply { addView(root, MATCH_PARENT, WRAP_CONTENT) })
        if (hasListener()) LinkService.start(this)
        ui.post(refresh)
    }

    private fun openLink(url:String){try{startActivity(Intent(Intent.ACTION_VIEW,android.net.Uri.parse(url)))}catch(_:Exception){Toast.makeText(this,"Mở GitHub trong trình duyệt để xem hướng dẫn",Toast.LENGTH_LONG).show()}}

    private fun hasListener() = Settings.Secure.getString(contentResolver, "enabled_notification_listeners")?.contains(ComponentName(this, NotifListener::class.java).flattenToString()) == true

    private fun askRuntime() {
        val p = mutableListOf(Manifest.permission.READ_PHONE_STATE, Manifest.permission.READ_CALL_LOG, Manifest.permission.READ_CONTACTS, Manifest.permission.ANSWER_PHONE_CALLS, Manifest.permission.SEND_SMS, Manifest.permission.RECEIVE_SMS, Manifest.permission.READ_CALENDAR, Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION)
        if (Build.VERSION.SDK_INT >= 33) p += Manifest.permission.POST_NOTIFICATIONS
        requestPermissions(p.toTypedArray(), 7)
    }

    private fun pair() {
        val c = code.text.toString().filter { it.isDigit() }; val host = ip.text.toString().trim()
        if (host.isEmpty() || c.length != 6) { status.text = "Chọn Brick (hoặc nhập IP) và nhập đủ 6 số."; return }
        LinkService.start(this)
        status.text = "Đang ghép đôi…"
        ui.postDelayed({
            val s = LinkService.instance ?: run { status.text = "Chưa chạy được dịch vụ · mở lại app"; return@postDelayed }
            s.pair(host, c) { ok -> status.text = if (ok) "Đã ghép đôi với Brick" else "Không ghép đôi được: kiểm tra mã và cùng mạng Wi-Fi" }
        }, 400)
    }

    private val refresh = object : Runnable {
        override fun run() {
            status.text = LinkService.status + if(!hasListener()) " · Chưa cấp quyền thông báo" else ""
            gps.text=LinkService.locationStatus
            agenda.text=LinkService.agendaStatus
            media.text=LinkService.mediaStatus+"\n"+LinkService.spectrumStatus
            val now = LinkService.discovered.entries.map { "${it.key}  ·  ${it.value}" }.toSet()
            if (now != shown) {
                shown = now; list.removeAllViews()
                if (now.isEmpty()) list.addView(text("Chưa thấy Brick nào · mở NXT Retro Desk trên Brick", 13f, color = Color.parseColor("#6B6F72")))
                now.forEach { s -> list.addView(button(s) { ip.setText(s.substringBefore(' ')) }) }
            }
            ui.postDelayed(this, 1000)
        }
    }

    override fun onResume() { super.onResume(); if(hasListener() || Prefs.p(this).getString("token", "")?.isNotEmpty()==true) LinkService.start(this) }
    override fun onRequestPermissionsResult(requestCode:Int, permissions:Array<out String>, grantResults:IntArray) {
        super.onRequestPermissionsResult(requestCode,permissions,grantResults)
        if(requestCode==7||requestCode==15){LinkService.start(this);ui.postDelayed({LinkService.instance?.refreshAgenda(true)},400)}
    }
    override fun onDestroy() { ui.removeCallbacksAndMessages(null); super.onDestroy() }
}
