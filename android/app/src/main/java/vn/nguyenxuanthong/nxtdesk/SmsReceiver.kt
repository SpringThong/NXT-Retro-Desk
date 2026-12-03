// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.provider.Telephony
class SmsReceiver:BroadcastReceiver(){override fun onReceive(c:Context,i:Intent){if(i.action!=Telephony.Sms.Intents.SMS_RECEIVED_ACTION)return
 val messages=Telephony.Sms.Intents.getMessagesFromIntent(i);if(messages.isEmpty())return
 val number=messages[0].displayOriginatingAddress.orEmpty();val text=messages.joinToString(""){it.displayMessageBody.orEmpty()}
 if(text.isNotBlank())LinkService.instance?.incomingSms(number,text,messages[0].timestampMillis)
}}
