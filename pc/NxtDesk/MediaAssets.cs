// SPDX-License-Identifier: GPL-3.0-only
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text.Json.Nodes;
using Windows.Storage.Streams;
namespace NxtDesk;

static class MediaAssets
{
    public static byte[] Encode(Image image, int edge, bool icon)
    {
        using var small=new Bitmap(edge,edge); using(var g=Graphics.FromImage(small)) {
            g.Clear(icon?Color.Transparent:Color.Black);g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
            float scale=Math.Max((float)edge/image.Width,(float)edge/image.Height);
            g.DrawImage(image,(edge-image.Width*scale)/2,(edge-image.Height*scale)/2,image.Width*scale,image.Height*scale);
        }
        using var output=new MemoryStream();small.Save(output,icon?ImageFormat.Png:ImageFormat.Jpeg);
        return output.Length<=65536?output.ToArray():edge>96?Encode(image,edge/2,icon):Array.Empty<byte>();
    }
    public static string Id(byte[] data)=>Convert.ToHexString(SHA256.HashData(data)).ToLowerInvariant();
    public static async Task<byte[]?> CoverAsync(IRandomAccessStreamReference? reference)
    {
        if(reference==null)return null;
        try { using var input=await reference.OpenReadAsync(); if(input.Size>4*1024*1024)return null;
            using var bytes=new MemoryStream();await input.AsStreamForRead().CopyToAsync(bytes);bytes.Position=0;
            using var image=Image.FromStream(bytes);return Encode(image,320,false);
        }catch{return null;}
    }
    [StructLayout(LayoutKind.Sequential)] struct Size {public int cx,cy;}
    [ComImport,Guid("bcc18b79-ba16-442f-80c4-8a59c30c463b"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IShellItemImageFactory { [PreserveSig] int GetImage(Size size,uint flags,out IntPtr bitmap); }
    [DllImport("shell32.dll",CharSet=CharSet.Unicode,PreserveSig=false)] static extern void SHCreateItemFromParsingName(string path,IntPtr bind,ref Guid iid,[MarshalAs(UnmanagedType.Interface)]out IShellItemImageFactory item);
    [DllImport("gdi32.dll")]static extern bool DeleteObject(IntPtr obj);
    public static byte[]? AppIcon(string app)
    {
        try { var iid=typeof(IShellItemImageFactory).GUID;SHCreateItemFromParsingName(@"shell:AppsFolder\"+app,IntPtr.Zero,ref iid,out var item);
            try { if(item.GetImage(new Size{cx=72,cy=72},4,out var handle)!=0 || handle==IntPtr.Zero)return null;
                try { using var image=Image.FromHbitmap(handle);return Encode(image,72,true); } finally { DeleteObject(handle); }
            } finally { Marshal.ReleaseComObject(item); }
        }catch{}
        try { if(File.Exists(app)){using var icon=Icon.ExtractAssociatedIcon(app);if(icon!=null){using var image=icon.ToBitmap();return Encode(image,72,true);}} }catch{}
        return null;
    }
}
