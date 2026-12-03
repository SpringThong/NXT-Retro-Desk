// SPDX-License-Identifier: GPL-3.0-only
using System.Runtime.InteropServices;
using System.Diagnostics;
namespace NxtDesk;
// English PDH paths also work on Vietnamese/localized Windows.  Frequency is
// the nominal MHz; % Processor Performance includes frequency scaling/turbo.
// Sample the aggregate over a full second, not max(Core #n) from the sensors.
sealed class WindowsCpuClock : IDisposable
{
    readonly TaskManagerClock taskManager=new();public string Source{get;private set;}="Windows performance counters";
    IntPtr query, frequency, performance; long sampled; double value;
    public WindowsCpuClock()
    {
        if(PdhOpenQuery(null,IntPtr.Zero,out query)!=0)return;
        if(PdhAddEnglishCounter(query,@"\Processor Information(_Total)\Processor Frequency",IntPtr.Zero,out frequency)!=0 ||
           PdhAddEnglishCounter(query,@"\Processor Information(_Total)\% Processor Performance",IntPtr.Zero,out performance)!=0){PdhCloseQuery(query);query=IntPtr.Zero;return;}
        PdhCollectQueryData(query); sampled=Stopwatch.GetTimestamp();
    }
    public double ReadMHz()
    {
        double tm=taskManager.ReadMHz();if(tm>0){Source="Task Manager / Speed";return tm;}Source="Windows aggregate / performance counters";
        if(query==IntPtr.Zero || Stopwatch.GetElapsedTime(sampled).TotalSeconds<1)return value;
        sampled=Stopwatch.GetTimestamp();
        if(PdhCollectQueryData(query)!=0)return value=0;
        if(PdhGetFormattedCounterValue(frequency,0x200,IntPtr.Zero,out var mhz)!=0 || mhz.Status>1 ||
           PdhGetFormattedCounterValue(performance,0x200,IntPtr.Zero,out var pct)!=0 || pct.Status>1)return value=0;
        double result=mhz.Value*pct.Value/100.0;
        return value=double.IsFinite(result)&&result>0&&result<20000?result:0;
    }
    public void Dispose(){taskManager.Dispose();if(query!=IntPtr.Zero){PdhCloseQuery(query);query=IntPtr.Zero;}}
    [StructLayout(LayoutKind.Explicit)] struct Formatted{[FieldOffset(0)]public uint Status;[FieldOffset(8)]public double Value;}
    [DllImport("pdh.dll",CharSet=CharSet.Unicode)]static extern uint PdhOpenQuery(string? source,IntPtr user,out IntPtr query);
    [DllImport("pdh.dll",CharSet=CharSet.Unicode)]static extern uint PdhAddEnglishCounter(IntPtr query,string path,IntPtr user,out IntPtr counter);
    [DllImport("pdh.dll")]static extern uint PdhCollectQueryData(IntPtr query);
    [DllImport("pdh.dll")]static extern uint PdhGetFormattedCounterValue(IntPtr counter,uint format,IntPtr type,out Formatted value);
    [DllImport("pdh.dll")]static extern uint PdhCloseQuery(IntPtr query);
}
