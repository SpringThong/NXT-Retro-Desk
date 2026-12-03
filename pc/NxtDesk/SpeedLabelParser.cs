// SPDX-License-Identifier: GPL-3.0-only
using System.Globalization;
using System.Text.RegularExpressions;
namespace NxtDesk;
public static class SpeedLabelParser {
 public static double ReadMHz(IReadOnlyList<string> text){for(int i=0;i<text.Count;i++){
  string label=text[i].Trim().TrimEnd(':');if(!new[]{"Speed","Tốc độ","Geschwindigkeit","Vitesse","Velocidad"}.Contains(label,StringComparer.OrdinalIgnoreCase))continue;
  for(int j=i+1;j<Math.Min(i+5,text.Count);j++){if(Regex.IsMatch(text[j],"(?i)(base speed|tốc độ cơ bản|sockets|số ổ cắm)"))break;var m=Regex.Match(text[j],@"([\d]+[.,]?[\d]*)\s*GHz",RegexOptions.IgnoreCase);if(m.Success&&double.TryParse(m.Groups[1].Value.Replace(',','.'),NumberStyles.Float,CultureInfo.InvariantCulture,out double ghz)&&ghz>0&&ghz<20)return ghz*1000;}
 }return 0;}
}
