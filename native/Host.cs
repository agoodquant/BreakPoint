using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Drawing.Imaging;
using System.Diagnostics;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Collections.Generic;
using System.Media;

namespace BreakPoint
{
 static class GPU {
    [DllImport("Renderer.dll")] internal static extern int Init(IntPtr handle,int width,int height);
    [DllImport("Renderer.dll")] internal static extern int PaintFrame(float[] data);
    [DllImport("Renderer.dll")] internal static extern void Upload(IntPtr rgba);
    [DllImport("Renderer.dll")] internal static extern int ReadFrame(IntPtr rgba);
    [DllImport("Renderer.dll")] static extern IntPtr Reason();
    internal static void Check(int ok) {
        if(ok==0)throw new Exception(Marshal.PtrToStringAnsi(Reason()));
    }
    internal static void Save(string path,int w,int h){
        using(var shot=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
            var bits=shot.LockBits(new Rectangle(0,0,w,h),ImageLockMode.WriteOnly,shot.PixelFormat);
            GPU.Check(ReadFrame(bits.Scan0));
            shot.UnlockBits(bits); shot.Save(path,ImageFormat.Png);
        }
    }
 }

 [StructLayout(LayoutKind.Sequential)]
 struct Pad {
    public uint Packet;
    public ushort Buttons;
    public byte LeftTrigger,RightTrigger;
    public short X,Y,RX,RY;
    [DllImport("xinput1_4.dll")] static extern uint XInputGetState(uint id,out Pad pad);
    public static Pad Poll(uint i) {
        Pad pad;
        try { if(XInputGetState(i,out pad)==0) return pad; } catch(DllNotFoundException){}
        return new Pad();
    }
    public bool Has(int mask){return (Buttons & mask)!=0;}
    public float Horizontal{get{return Has(4)?-1:Has(8)?1:Math.Abs((int)X)<7800?0:X/32768f;}}
    public float Vertical{get{return Has(1)?1:Has(2)?-1:Math.Abs((int)Y)<7800?0:Y/32768f;}}
 }

 sealed class TennisWindow : Form {
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] static extern bool PeekMessage(out NativeMessage m,IntPtr h,uint a,uint b,uint flags);
    [StructLayout(LayoutKind.Sequential)] struct NativeMessage {
        public IntPtr Hwnd;public uint Message;public IntPtr W,L;public uint Time;public Point Point;public uint Spare;
    }
    Game g;
    Rectangle saved;
    bool fullscreen;
    public TennisWindow(){
        Text="Break Point  /  Centre Court";
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;
        int w=Math.Min(1600,Math.Min(Screen.PrimaryScreen.WorkingArea.Width-60,(Screen.PrimaryScreen.WorkingArea.Height-96)*16/9));
        ClientSize=new Size(w,w*9/16);KeyPreview=true;BackColor=Color.FromArgb(5,13,25);
        SetStyle(ControlStyles.AllPaintingInWmPaint|ControlStyles.Opaque|ControlStyles.UserPaint,true);
        Shown+=delegate{
            GPU.Check(GPU.Init(Handle,1920,1080));g=new Game(false);
            Application.Idle+=OnIdle;
        };
        FormClosed+=delegate{Application.Idle-=OnIdle;};
        KeyDown+=(o,e)=>{
            if(g==null)return;
            if(e.KeyCode==Keys.F11&&!g.Down(Keys.F11)) ToggleScreen();
            if(g.keys.Add(e.KeyCode))g.Command(e.KeyCode);
            e.Handled=true;
        };
        KeyUp+=(o,e)=>{if(g!=null)g.keys.Remove(e.KeyCode);};
        Deactivate+=delegate{if(g!=null)g.LoseFocus();};
        MouseDown+=(o,e)=>{if(g!=null)g.Click(e.X*1600/ClientSize.Width,e.Y*900/ClientSize.Height);};
        MouseWheel+=(o,e)=>{if(g!=null)g.Command(e.Delta<0?Keys.Right:Keys.Left);};
    }
    protected override bool IsInputKey(Keys keyData) {
        switch(keyData & Keys.KeyCode) {
            case Keys.Up:case Keys.Down:case Keys.Left:case Keys.Right:case Keys.Tab:case Keys.Enter:case Keys.Escape:
                return true;
        }
        return base.IsInputKey(keyData);
    }
    void ToggleScreen(){
        if(!fullscreen){
            saved=Bounds;
            var monitor=Screen.FromControl(this);
            FormBorderStyle=FormBorderStyle.None;Bounds=monitor.Bounds;
        }else{FormBorderStyle=FormBorderStyle.FixedSingle;Bounds=saved;}
        fullscreen=!fullscreen;
    }
    readonly Stopwatch timer=Stopwatch.StartNew();
    double last;
    void OnIdle(object sender,EventArgs e){
        NativeMessage msg;
        while(!IsDisposed&&!PeekMessage(out msg,IntPtr.Zero,0,0,0)){
            if(g.Quit){Close();return;}
            double now=timer.Elapsed.TotalSeconds;
            float dt=(float)Math.Min(.066,now-last);last=now;
            if(WindowState==FormWindowState.Minimized||!ContainsFocus){System.Threading.Thread.Sleep(45);continue;}
            g.Update(dt);g.Draw();
        }
    }

    [STAThread] static int Main(string[] args){
        Directory.SetCurrentDirectory(AppDomain.CurrentDomain.BaseDirectory);
        bool test=args.Length!=0&&(args[0]=="--verify"||args[0]=="--check-window");
        try{
            if(test){
                if(args[0]=="--verify") Game.Verify();
                else {
                    using(var probe=new Form()){
                        probe.ClientSize=new Size(1280,720);
                        GPU.Check(GPU.Init(probe.Handle,1280,720));
                        var client=new Game(true);
                        client.Draw();client.Command(Keys.Enter);client.keys.Add(Keys.Space);
                        for(int i=0;i<20;i++){client.Update(.05f);client.Draw();}
                        File.WriteAllText("window-test.log","Presented menu and match frames to a Windows swap chain.");
                    }
                }
                return 0;
            }
            SetProcessDPIAware();
            Application.EnableVisualStyles();
            Application.SetUnhandledExceptionMode(UnhandledExceptionMode.ThrowException);
            Application.Run(new TennisWindow());return 0;
        }catch(Exception ex){
            if(test)File.WriteAllText("verify.log",ex.ToString());
            else MessageBox.Show(ex.Message,"Break Point",MessageBoxButtons.OK,MessageBoxIcon.Error);
            return 1;
        }
    }
 }
 sealed class MatchAudio {
    readonly Dictionary<int,SoundPlayer> effects=new Dictionary<int,SoundPlayer>();
    public bool Muted;
    public MatchAudio(bool testing){
        Muted=testing;if(testing)return;
        for(int type=0;type<5;type++){
            int hz=24000,n=(int)(hz*(type==3?1.55:type==4?.27:.21));
            var bytes=new MemoryStream();var w=new BinaryWriter(bytes);
            w.Write(0x46464952);w.Write(36+2*n);w.Write(0x45564157);w.Write(0x20746d66);
            w.Write(16);w.Write((short)1);w.Write((short)1);w.Write(hz);w.Write(hz*2);
            w.Write((short)2);w.Write((short)16);w.Write(0x61746164);w.Write(2*n);
            var rand=new Random(71);double filtered=0;
            for(int j=0;j<n;j++){
                double t=(double)j/hz,r=rand.NextDouble()*2-1;
                filtered=.82*filtered+.18*r;
                double thump=Math.Sin(6.283*(type==1?138:246)*Math.Log(1+12*t)/12)*Math.Exp(-31*t);
                double sample=type==3?filtered*Math.Min(1,t*6)*Math.Exp(-1.9*t):
                   type==4?Math.Sin(6.283*(t<.1?530:790)*t)*Math.Exp(-13*t)*.28:
                   type==2?Math.Sin(6.283*480*t)*Math.Exp(-72*t)*.19:
                   thump*.63+r*Math.Exp(-120*t)*(type==1?.21:.63)+.15*filtered*Math.Exp(-19*t);
                w.Write((short)(Math.Max(-1,Math.Min(sample,1))*27600));
            }
            bytes.Position=0;effects[type]=new SoundPlayer(bytes);
        }
    }
    public void Play(int type){
        if(Muted)return;
        try{effects[type].Play();}catch{Muted=true;}
    }
 }
}

