// SPDX-License-Identifier: GPL-3.0-only
using System.Diagnostics;
using System.Globalization;
using System.Text.RegularExpressions;
using System.Windows.Automation;
namespace NxtDesk;
// If Task Manager's CPU page is open, read its own displayed Speed value.
// A single background worker avoids blocking sensors or accumulating UIA calls.
sealed class TaskManagerClock : IDisposable {
 volatile bool stopped;double value;long stamp;
 public TaskManagerClock(){_ = Task.Run(async()=>{while(!stopped){try{
  foreach(var process in Process.GetProcessesByName("Taskmgr"))using(process){var window=AutomationElement.RootElement.FindFirst(TreeScope.Children,new PropertyCondition(AutomationElement.ProcessIdProperty,process.Id));if(window==null)continue;
   var texts=window.FindAll(TreeScope.Descendants,new PropertyCondition(AutomationElement.ControlTypeProperty,ControlType.Text));
   var names=new List<string>();for(int i=0;i<texts.Count;i++)names.Add(texts[i].Current.Name);double mhz=SpeedLabelParser.ReadMHz(names);if(mhz>0){Volatile.Write(ref value,mhz);Interlocked.Exchange(ref stamp,Stopwatch.GetTimestamp());}

  }
 }catch{}await Task.Delay(1000);}});}
 public double ReadMHz()=>Interlocked.Read(ref stamp)>0&&Stopwatch.GetElapsedTime(Interlocked.Read(ref stamp)).TotalSeconds<3?Volatile.Read(ref value):0;
 public void Dispose()=>stopped=true;
}
