# Windows installer

`NxtDesk.wxs` builds an actual Windows Installer database containing the published x64 NXT Desk executable. It creates Start Menu/Desktop shortcuts and supports removal in Windows Settings. It does not bundle or silently install third-party drivers/tools.

Linux (msitools/wixl):

```sh
wixl -a x64 -D ExePath="/absolute/path/to/NXT Desk.exe" -D ToolsPath="/absolute/path/to/Cai_Bo_Doc_CPU_FPS.cmd" -o NXT_Desk_PC_v1.6_Setup.msi NxtDesk.wxs
```

Windows with WiX v3: compile using `candle` with `-dExePath=...` then link using `light`. The GUI inside NXT Desk has official download links for MSI Afterburner and RTSS. Their original installers have their own installation/license steps.
