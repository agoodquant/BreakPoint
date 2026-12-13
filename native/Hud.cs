using System;
using System.Drawing;
using System.Drawing.Text;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Windows.Forms;
using System.IO;
using System.Collections.Generic;

namespace BreakPoint
{
 sealed partial class Game
 {
    readonly Bitmap overlay=new Bitmap(1600,900,PixelFormat.Format32bppPArgb);
    readonly Dictionary<string,Font> fonts=new Dictionary<string,Font>();
    Graphics g;
    const int White=0xf4f7fb, Ink=0x061323, Lime=0xd4fd43, Mist=0x9bb0c7, Coral=0xff896d;
    static Color Col(int rgb,int a=255){return Color.FromArgb(a,(rgb>>16)&255,(rgb>>8)&255,rgb&255);}
    void Fill(int x,int y,int w,int h,int rgb,int opacity=255){
        using(var b=new SolidBrush(Col(rgb,opacity)))g.FillRectangle(b,x,y,w,h);
    }
    void Text(string s,int x,int y,int size,int rgb,bool italic=false,bool bold=true,int align=0){
        string key=size+"."+italic+"."+bold;
        if(!fonts.ContainsKey(key)){
            var flags=(italic?FontStyle.Italic:FontStyle.Regular)|(bold?FontStyle.Bold:FontStyle.Regular);
            fonts[key]=new Font(italic?"Arial Black":"Segoe UI",size,flags,GraphicsUnit.Pixel);
        }
        using(var b=new SolidBrush(Col(rgb))){
            var f=fonts[key];
            float extra=align==0?0:g.MeasureString(s,f).Width*align*.5f;
            g.DrawString(s,f,b,x-extra,y);
        }
    }
    void Slash(int x,int y,int rgb){
        using(var b=new SolidBrush(Col(rgb)))
            g.FillPolygon(b,new[]{new Point(x,y),new Point(x+9,y),new Point(x,y+19),new Point(x-9,y+19)});
    }
    int RowY(int i){return i<2?242+i*98:446+(i-2)*69;}
    public Action ChangeScreen;
    bool full;
    public bool Fullscreen {get{return full;} set{full=value;dirty=true;}}
    void Menu(){
        using(var gradient=new LinearGradientBrush(new Rectangle(0,0,980,900),Col(Ink),Col(Ink,0),0f)){
            gradient.InterpolationColors=new ColorBlend{Positions=new float[]{0,.51f,.72f,1},Colors=new[]{Col(0x04111d),Col(0x061322,251),Col(0x081629,211),Col(0x061324,0)}};
            g.FillRectangle(gradient,0,0,979,900);
        }
        if(lab){DrawStudio();return;}
        Fill(1280,40,261,52,Ink,230);
        Text(Fullscreen?"F11    EXIT FULLSCREEN":"F11    FULLSCREEN",1410,53,18,Lime,false,true,1);
        for(int i=0;i<3;i++)Slash(81+14*i,55,Lime);
        Text("C E N T R E   C O U R T     /     W I N D O W S",137,53,15,White);
        Text("BREAK",65,90,72,White,true);
        Text("POINT",350,90,72,Lime,true);
        Text("Original athletes    /    80 skill profiles",75,188,18,Mist,false,false);
        Fill(459,176,198,48,0x20394a);Text("T   Stroke Studio",555,187,18,Lime,false,true,1);
        for(int i=0;i<6;i++){
            int y=RowY(i);bool hot=i==selected;
            Fill(78,y,579,i<2?89:60,hot?0x22364b:0x112439,234);
            Fill(78,y,4,i<2?89:60,hot?Lime:0x334658);
            int col=hot?Lime:Mist;
            Text("‹",93,y+(i<2?19:5),32,col);Text("›",624,y+(i<2?19:5),32,col);
            if(i<2){
                var p=Read(i);
                Text(i==0?"01    YOU":mode==3?"02    PLAYER TWO":"02    OPPONENT",133,y+11,13,i==0?Lime:Coral);
                Text(p.Name,131,y+31,25,White);
                int[] vals={p.Serve,p.Power,p.Speed,p.Control,p.Net};
                for(int k=0;k<5;k++){
                    int xx=419+k*39;
                    Text(new[]{"SRV","PWR","SPD","AIM","NET"}[k],xx,y+19,10,Mist,false,true,1);
                    Text(vals[k].ToString(),xx,y+35,17,White,false,true,1);
                    Fill(xx-14,y+62,28,3,0x394f64);Fill(xx-14,y+62,(int)(28*(vals[k]-60)/40.0),3,i==0?Lime:Coral);
                }
            }else{
                Text(new[]{"FORMAT","COURT","LIGHTING","CPU LEVEL"}[i-2],133,y+19,15,col);
                string value=i==2?formats[mode]:i==3?surfaces[court]:i==4?(night?"Night session":"Day session"):mode==3?"Two players":levels[level];
                Text(value,603,y+12,23,White,false,true,2);
            }
        }
        Fill(78,746,579,78,Lime);
        Text("PLAY MATCH",115,763,30,Ink,true);Text("ENTER    /    A",610,771,18,Ink,false,true,2);
        Text("↑ ↓   Select      ← →   Change        F1   Controls        Esc   Quit",77,848,16,Mist);
        Fill(1226,804,315,46,Ink,203);Fill(1226,804,4,46,Lime);
        Text("DIRECT3D 11    /    "+(night?"NIGHT":"DAY")+"    /    "+(court==0?"HARD":court==1?"CLAY":"GRASS"),1385,816,15,White,false,true,1);
    }
    void Match(){
        Fill(38,34,383,126,Ink,236);Fill(38,34,5,126,Lime);
        Text((mode==1?"TOUR CUP   "+(round+1)+" / 4":formats[mode].ToUpper())+(game.ShortSet?(game.Breaker?"   /   TIEBREAK":"   /   GAMES   PTS"):"    •    FIRST TO "+game.Target),61,45,14,Mist);
        for(int i=0;i<2;i++){
            int y=72+40*i;
            Text(game.Players[i].Name,62,y,22,i==0?White:0xdee8f4);
            if(game.Server==i)Fill(308,y+13,8,8,Lime);
            Text((game.ShortSet?game.Games[i]+"   ":"")+game.DisplayScore(i),405,y-1,21,i==0?Lime:Coral,false,true,2);
        }
        Fill(1181,34,382,53,Ink,227);
        Text("B   "+cameras[camera],1199,50,16,White);
        Text(audio.Muted?"M   Off":"M   On",1375,50,16,Mist);
        Text("Esc   II",1491,50,16,White);
        if(movie!=null){
            Fill(631,792,338,55,Ink,231);Text("REPLAY     × 0.44     /     R   EXIT",800,807,17,Lime,false,true,1);return;
        }
        if(flash>0){
            Fill(1321,108,242,83,Ink,209);
            Text(note,1541,114,16,Lime,false,true,2);
            Text((int)game.LastSpeed+" km/h",1541,137,28,White,true,true,2);
        }
        if(game.State==Rally.Phase.Point){
            Fill(480,315,640,94,Ink,232);
            Text(game.Call,800,336,32,White,true,true,1);
        }
        if(game.State==Rally.Phase.Toss&&(game.Server==0||game.Local)){
            Fill(40,674,335,82,Ink,220);
            Text(game.Released?(game.Timing>.89?"PERFECT TOSS":"RELEASED"):"RELEASE IN GREEN",62,685,16,White);
            Fill(63,725,288,7,0x54708c);Fill(63+(int)(288*(game.IdealRelease-.1f)),725,58,7,Lime);Fill(62+(int)(288*game.Toss),716,4,24,White);
        }
        string text=game.State==Rally.Phase.Ready?(game.Server==0?"P1    Hold SPACE or A to serve":game.Local?"P2    Hold F or A to serve":"Rival serving   /   Hold a shot to return"):
          "RALLY   "+game.Hits+"      SPACE  Drive      X  Slice      C  Lob      V  Drop      R  Replay";
        Fill(417,832,766,45,Ink,219);Text(text,800,842,17,White,false,true,1);
        if(paused||game.State==Rally.Phase.Finished){
            Fill(0,0,1600,900,0x020b18,170);
            Fill(417,235,766,430,Ink,252);Fill(417,235,766,5,Lime);
            bool next=mode==1&&game.Score[0]>game.Score[1]&&round<3;
            Text(paused?"TIME OUT":next?"ROUND WON":mode==1&&round==3&&game.LastWinner==0?"CUP CHAMPION":"MATCH OVER",800,276,43,White,true,true,1);
            Text(paused?"Move with arrows or the left stick. Hold a shot and aim.":game.Call,800,358,21,Lime,false,true,1);
            Text(paused?"Drive   Space / A     Slice   X     Lob   C / Y     Drop   V / B":
                 "Score   "+(game.ShortSet?game.Games[0]:game.Score[0])+" – "+(game.ShortSet?game.Games[1]:game.Score[1])+"         Best rally   "+game.Best+"         Aces   "+game.Aces[0]+" – "+game.Aces[1],800,405,20,White,false,true,1);
            Text(paused?"P2   WASD + F G H J    /    Second controller":"Press R for a slow-motion replay",800,452,18,Mist,false,false,1);
            Fill(463,543,316,73,0x24394e);Fill(820,543,316,73,Lime);
            Text(paused?"MENU     Q":"MENU     ESC",621,565,20,White,false,true,1);
            Text(paused?"RESUME    ENTER":next?"NEXT    ENTER":"REMATCH    ENTER",978,565,20,Ink,false,true,1);
        }
    }
    void Guide(){
        Fill(0,0,1600,900,0x030b12,190);
        Fill(290,92,1020,717,Ink,250);Fill(290,92,1020,5,Lime);
        Text("COURT GUIDE",345,133,41,White,true);
        Text("Hold a shot to chase the ball. While holding, aim sideways, then release to recover.",350,210,20,Mist);
        Text("On serve, release in the green zone. Run toward the net between shots to volley.",350,243,20,Mist);
        string[,] rows={
            {"ACTION","PLAYER 1","PLAYER 2","GAMEPAD"},
            {"Move or aim","Arrows","W A S D","Left stick"},
            {"Drive or serve","Space","F","A"},
            {"Slice","X","G","X"},
            {"Lob","C","H","Y"},
            {"Drop","V","J","B"},
            {"Replay","R","R","View"},
            {"Camera","B","B","Right bumper"},
            {"Pause","Escape","Escape","Start"}
        };
        for(int j=0;j<9;j++){
            if(j%2==0)Fill(345,302+j*43,907,42,0x1c3148,210);
            for(int k=0;k<4;k++)Text(rows[j,k],367+225*k,310+j*43,18,j==0?Lime:White);
        }
        Text("F11   Fullscreen       M   Audio       T   Studio (menu)         F1   Close",350,724,20,Lime);
    }
    void PaintUI(){
        using(g=Graphics.FromImage(overlay)){
            g.Clear(Color.Transparent);g.SmoothingMode=SmoothingMode.AntiAlias;
            g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
            if(menu)Menu();else Match();
            if(help)Guide();
        }
        var bits=overlay.LockBits(new Rectangle(0,0,1600,900),ImageLockMode.ReadOnly,overlay.PixelFormat);
        GPU.Upload(bits.Scan0);overlay.UnlockBits(bits);
    }
    public static void Verify(){
        const int W=1440,H=810;
        GPU.Check(GPU.Init(IntPtr.Zero,W,H));
        var client=new Game(true);
        client.time=2.25f;client.Draw();GPU.Save("Title.png",W,H);
        client.Command(Keys.F1);client.Draw();GPU.Save("Guide.png",W,H);client.Command(Keys.F1);
        client.Command(Keys.T);client.Command(Keys.Down);client.Command(Keys.Right);client.demo=2.25f;client.Draw();GPU.Save("Studio.png",W,H);
        client.Command(Keys.Tab);client.Command(Keys.Down);client.Command(Keys.Right);client.demo=2.25f;client.Draw();GPU.Save("Backhand.png",W,H);
        client.Command(Keys.T);client.Command(Keys.Enter);client.keys.Add(Keys.Space);
        for(int j=0;j<150;j++){
            client.Update(1f/60);
            if(j%5==0)client.Draw();
            if(j==59){client.Draw();GPU.Save("Rally.png",W,H);}
        }
        client.Command(Keys.R);
        if(client.movie==null)throw new Exception("Replay not recorded");
        for(int j=0;j<25;j++)client.Update(1f/60);
        client.Draw();GPU.Save("Replay.png",W,H);
        client.Command(Keys.R);client.Command(Keys.Escape);client.Draw();GPU.Save("Pause.png",W,H);
        client.Command(Keys.Q);client.night=true;client.court=1;client.time=2.25f;
        client.Draw();GPU.Save("Evening.png",W,H);
        client.Command(Keys.Enter);client.keys.Add(Keys.Space);
        for(int i=0;i<140;i++)client.Update(1f/60);
        client.Draw();GPU.Save("Clay.png",W,H);
        File.WriteAllText("verify.log","Native Direct3D render, menu, match, replay, pause and second match passed.");
    }
 }
}
