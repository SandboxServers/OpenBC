# What a game's console window says, into a file: a script error stops a game in a
# window there, and the text is nowhere else. Windows only.
#   -Launcher  the launcher's process id; the game is its child
#   -Out       the file to write
param([int]$Launcher, [string]$Out)
Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Screen {
 [DllImport("kernel32")] static extern bool FreeConsole();
 [DllImport("kernel32",SetLastError=true)] static extern bool AttachConsole(int p);
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr CreateFileW(string n,uint a,uint s,IntPtr z,uint c,uint f,IntPtr t);
 [StructLayout(LayoutKind.Sequential)] struct Info { public short w,h,cx,cy; public short at; public short l,t,r,b; public short mw,mh; }
 [DllImport("kernel32")] static extern bool GetConsoleScreenBufferInfo(IntPtr h,out Info i);
 [DllImport("kernel32",CharSet=CharSet.Unicode)] static extern bool ReadConsoleOutputCharacterW(IntPtr h,StringBuilder b,uint n,int xy,out uint r);
 public static string Read(int p){
  FreeConsole();
  if(!AttachConsole(p)) return null;
  IntPtr h=CreateFileW("CONOUT$",0xC0000000,3,IntPtr.Zero,3,0,IntPtr.Zero);
  Info i;
  if(!GetConsoleScreenBufferInfo(h,out i)) return null;
  var all=new StringBuilder();
  for(int y=0;y<=i.b;y++){
   var line=new StringBuilder(i.w+1); uint read;
   ReadConsoleOutputCharacterW(h,line,(uint)i.w,(y<<16),out read);
   string got=line.ToString(); if(got.Length>(int)read) got=got.Substring(0,(int)read);
   all.AppendLine(got.TrimEnd());
  }
  FreeConsole();
  return all.ToString().Trim();
 }
}
'@
$games = @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$Launcher" | ForEach-Object ProcessId)
$found = foreach ($id in $games + $Launcher) {
    $text = [Screen]::Read($id)
    if ($text) { "--- process $id"; $text; break }
}
if (-not $found) { $found = "no console found for launcher $Launcher or its children" }
[IO.File]::WriteAllText($Out, ($found -join "`r`n"))
