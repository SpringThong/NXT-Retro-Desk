// SPDX-License-Identifier: GPL-3.0-only
namespace NxtDesk;
public static class SpectrumMath {
 public static double[] Bands(float[] pcm,int rate,int count=28){
  int n=pcm.Length;if(n<32||(n&(n-1))!=0||rate<8000)return new double[count];
  var re=new double[n];var im=new double[n];
  for(int i=0;i<n;i++)re[i]=pcm[i]*(.5-.5*Math.Cos(2*Math.PI*i/(n-1)));
  for(int i=1,j=0;i<n;i++){int bit=n>>1;for(; (j&bit)!=0;bit>>=1)j^=bit;j^=bit;if(i<j)(re[i],re[j])=(re[j],re[i]);}
  for(int len=2;len<=n;len<<=1){double ar=Math.Cos(-2*Math.PI/len),ai=Math.Sin(-2*Math.PI/len);for(int a=0;a<n;a+=len){double wr=1,wi=0;for(int j=0;j<len/2;j++){int p=a+j,q=p+len/2;double tr=wr*re[q]-wi*im[q],ti=wr*im[q]+wi*re[q];re[q]=re[p]-tr;im[q]=im[p]-ti;re[p]+=tr;im[p]+=ti;(wr,wi)=(wr*ar-wi*ai,wr*ai+wi*ar);}}}
  var output=new double[count];double ratio=Math.Min(16000,rate/2.0)/45;
  for(int b=0;b<count;b++){int lo=Math.Max(1,(int)(45*Math.Pow(ratio,b/(double)count)*n/rate)),hi=Math.Max(lo+1,(int)(45*Math.Pow(ratio,(b+1)/(double)count)*n/rate));double peak=0;
   for(int k=lo;k<Math.Min(hi,n/2);k++)peak=Math.Max(peak,Math.Sqrt(re[k]*re[k]+im[k]*im[k])*4/n);
   output[b]=peak<=.001?0:Math.Clamp((20*Math.Log10(peak)+60)/60,0,1);
  }return output;
 }
}
