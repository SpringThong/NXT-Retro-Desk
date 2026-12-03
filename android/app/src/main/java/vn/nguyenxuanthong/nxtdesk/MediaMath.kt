// SPDX-License-Identifier: GPL-3.0-only
package vn.nguyenxuanthong.nxtdesk
object MediaMath {
 fun target(current:Int,max:Int,percent:Int,step:Int):Int = if(step!=0)(current+if(step>0)1 else -1).coerceIn(0,max.coerceAtLeast(0)) else kotlin.math.round(percent.coerceIn(0,100)*max.coerceAtLeast(0)/100.0).toInt()
}
