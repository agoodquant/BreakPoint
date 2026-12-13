using System;
using System.IO;
using System.Diagnostics;
using System.Reflection;
using System.Windows.Forms;
class BreakPointChampionship {
 [STAThread] static void Main(){
 try {
 var path=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"BreakPointChampionshipArcade");
 Directory.CreateDirectory(path);
 var file=Path.Combine(path,"BreakPointChampionship.html");
 using(var src=Assembly.GetExecutingAssembly().GetManifestResourceStream("Game"))
 using(var dst=File.Create(file)) src.CopyTo(dst);
 foreach(var dir in new[]{Environment.SpecialFolder.ProgramFilesX86,Environment.SpecialFolder.ProgramFiles,Environment.SpecialFolder.LocalApplicationData}){
 var edge=Path.Combine(Environment.GetFolderPath(dir),@"Microsoft\Edge\Application\msedge.exe");
 if(File.Exists(edge)){Process.Start(edge,"--app=\""+new Uri(file).AbsoluteUri+"\" --start-maximized");return;}
 }
 Process.Start(new ProcessStartInfo(file){UseShellExecute=true});
 } catch(Exception e){MessageBox.Show(e.Message,"Break Point");}
 }
}
