using System;
using System.Diagnostics;
using System.Collections.Generic;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

namespace BreakPoint
{
 sealed partial class Game
 {
    public readonly HashSet<Keys> keys=new HashSet<Keys>();
    public bool Quit;
    readonly string[] roster=File.ReadAllLines("Ratings.txt");
    readonly string[] surfaces={"Miami Hard","Paris Clay","London Grass"};
    readonly string[] levels={"Rookie","Club","Pro","Legend"};
    readonly string[] formats={"Quick 7","Tour Cup","First to 10","Local 2P","Short Set"};
    readonly string[] cameras={"Broadcast","Courtside","High tactical"};
    readonly int[] profiles={0,1};
    readonly MatchAudio audio;
    readonly bool testing;
    readonly Random rng=new Random();
    readonly int[] draw=new int[4];
    int selected=6,level=1,court,mode,camera=1,round,previousHits,previousBounce;
    bool menu=true,paused,night,dirty=true,help;
    float bounceX,bounceZ,bounceTime=-1;
    int oldClock=-1;
    Pad pad,second;
    float time,follow,pending,flash,playhead,impact;
    const float tick=1f/120;
    Rally game;
    string note="";
    readonly Queue<float[]> tape=new Queue<float[]>();
    float[][] movie;
    public Game(bool test){
        testing=test;audio=new MatchAudio(test);
        game=NewGame();
    }
    Rally.Player Read(int i){return Rally.Player.Parse(roster[profiles[i]]);}
    Rally NewGame(){
        var first=Read(0);var other=Read(1);
        Configure(first,0);Configure(other,1);
        return new Rally(first,other){
            ShortSet=mode==4,
            Target=mode==2?10:7,Local=mode==3,Surface=court,Difficulty=level
        };
    }
    public bool Down(Keys key){return keys.Contains(key);}
    public void LoseFocus(){
        keys.Clear();
        if(!menu&&game.State!=Rally.Phase.Finished){paused=true;dirty=true;}
    }
    void Start(bool advance){
        if(!advance){
            round=0;draw[0]=profiles[1];
            for(int j=1;j<4;j++){
                int n;
                do{n=rng.Next(j==3?9:j==2?24:roster.Length);}
                while(n==profiles[0]||Array.IndexOf(draw,n,0,j)>=0);
                draw[j]=n;
            }
        }else round++;
        if(mode==1)profiles[1]=draw[round];
        game=NewGame();tape.Clear();movie=null;menu=false;paused=false;
        previousHits=previousBounce=0;pending=follow=flash=impact=0;bounceTime=-1;
        keys.Clear();audio.Play(4);dirty=true;
    }
    void ReturnToMenu(){
        if(mode==1)profiles[1]=draw[0];
        menu=true;movie=null;paused=false;selected=6;
        dirty=true;keys.Clear();
    }
    public void Command(Keys key){
        dirty=true;
        if(key==Keys.F1){if(!menu&&!paused&&movie==null&&game.State!=Rally.Phase.Finished){paused=true;}help=!help;return;}
        if(help){help=false;return;}
        if(key==Keys.M){audio.Muted=!audio.Muted;return;}
        if(movie!=null){if(key==Keys.Escape||key==Keys.R||key==Keys.Enter)movie=null;return;}
        if(help){Command(Keys.F1);return;}
        if(menu){
            if(lab){StudioKey(key);return;}
            if(key==Keys.T){lab=true;demo=0;return;}
            if(key==Keys.Escape){Quit=true;return;}
            if(key==Keys.Up||key==Keys.Down){selected=(selected+(key==Keys.Up?6:1))%7;audio.Play(2);return;}
            if(key==Keys.Enter||key==Keys.Space){Start(false);return;}
            if(key!=Keys.Left&&key!=Keys.Right)return;
            int step=key==Keys.Left?-1:1;
            switch(selected){
                case 0:case 1:profiles[selected]=(profiles[selected]+roster.Length+step)%roster.Length;break;
                case 2:mode=(mode+step+5)%5;break;
                case 3:court=(court+step+3)%3;break;
                case 4:night=!night;break;
                case 5:level=(level+step+4)%4;break;
            }
            audio.Play(2);return;
        }
        if(key==Keys.R&&tape.Count>12){
            movie=tape.ToArray();playhead=0;audio.Play(2);return;
        }
        if(game.State==Rally.Phase.Finished){
            if(key==Keys.Escape)ReturnToMenu();
            else if(key==Keys.Enter)Start(mode==1&&game.Score[0]>game.Score[1]&&round<3);
            return;
        }
        if(key==Keys.B)camera=(camera+1)%3;
        if(key==Keys.Escape||key==Keys.P){paused=!paused;return;}
        if(paused){
            if(key==Keys.Enter)paused=false;
            if(key==Keys.Q)ReturnToMenu();
        }
    }
    public void Click(int x,int y){
        if(menu){
            if(lab){
                dirty=true;
                if(y>746&&x<660)StudioKey(Keys.Enter);
                else if(y>188&&y<245&&x<660){edit=x<366?0:1;demo=0;}
                else if(y>=265&&y<661&&x<660){category=(y-265)/66;if(category<3)stroke=category;StudioKey(x<250?Keys.Left:Keys.Right);}
                return;
            }
            if(x>=1280&&x<1541&&y>=40&&y<92&&ChangeScreen!=null){ChangeScreen();return;}
            if(y>827&&x>378){Command(Keys.F1);return;}
            if(y>155&&y<236&&x>450&&x<660){Command(Keys.T);return;}
            if(x>700)return;
            if(y>=746&&y<=832){Start(false);return;}
            for(int j=0;j<6;j++){
                int top=RowY(j);
                if(y>=top&&y<top+(j<2?90:60)){selected=j;Command(x<207?Keys.Left:Keys.Right);return;}
            }
        }else if(movie!=null)Command(Keys.R);
        else if(paused||game.State==Rally.Phase.Finished)Command(x<800?(paused?Keys.Q:Keys.Escape):Keys.Enter);
        else if(y<98&&x>1180)Command(x<1370?Keys.B:x<1470?Keys.M:Keys.Escape);
    }
    void Poll(){
        if(testing)return;
        var old=pad;pad=Pad.Poll(0);second=Pad.Poll(1);
        int trigger=pad.Buttons&~old.Buttons;
        if((trigger&16)!=0)Command(menu?Keys.Enter:Keys.Escape);
        if((trigger&32)!=0)Command(menu?Keys.F1:Keys.R);
        if((trigger&512)!=0)Command(Keys.B);
        if(menu&&(trigger&32768)!=0)Command(Keys.T);
        if(menu&&lab&&(trigger&16384)!=0)Command(Keys.Tab);
        if(help||menu||paused||movie!=null||game.State==Rally.Phase.Finished){
            if((trigger&1)!=0)Command(Keys.Up);
            if((trigger&2)!=0)Command(Keys.Down);
            if((trigger&4)!=0)Command(Keys.Left);
            if((trigger&8)!=0)Command(Keys.Right);
            if((trigger&4096)!=0)Command(Keys.Enter);
            if((trigger&8192)!=0)Command(paused?Keys.Q:Keys.Escape);
        }
    }
    float Axis(Keys neg,Keys pos,float analog){
        return Down(neg)?-1:Down(pos)?1:analog;
    }
    Rally.Stroke Shot(Keys slice,Keys lob,Keys drop,Pad p){
        return Down(slice)||p.Has(16384)?Rally.Stroke.Slice:
            Down(lob)||p.Has(32768)?Rally.Stroke.Lob:
            Down(drop)||p.Has(8192)?Rally.Stroke.Drop:Rally.Stroke.Drive;
    }
    void SimulationStep(){
        game.SecondX=Axis(Keys.A,Keys.D,second.Horizontal);
        game.SecondZ=Axis(Keys.S,Keys.W,second.Vertical);
        game.SecondShot=Shot(Keys.G,Keys.H,Keys.J,second);
        game.SecondPressed=Down(Keys.F)||second.Has(4096)||game.SecondShot!=Rally.Stroke.Drive;
        var s=Shot(Keys.X,Keys.C,Keys.V,pad);
        var before=game.State;
        game.Step(tick,Axis(Keys.Left,Keys.Right,pad.Horizontal),Axis(Keys.Down,Keys.Up,pad.Vertical),
            Down(Keys.Space)||s!=Rally.Stroke.Drive||pad.Has(4096),s);
        if(before!=game.State){
            dirty=true;
            if(game.State==Rally.Phase.Toss)tape.Clear();
            if(game.State==Rally.Phase.Point||game.State==Rally.Phase.Finished){audio.Play(3);flash=0;}
        }
        if(game.Bounce!=previousBounce&&game.Bounce==1){ audio.Play(1);bounceX=game.X;bounceZ=game.Z;bounceTime=time; }
        if(game.Hits!=previousHits&&game.Hits>0){
            audio.Play(0);dirty=true;impact=.12f;flash=.72f;
            int i=1-game.Receiver;
            note=game.IsServe?"SERVE":game.LastStroke!=Rally.Stroke.Drive?game.LastStroke.ToString().ToUpper():
                game.Players[i].Motion==1?(game.Players[i].Forehand==1?"TOPSPIN":"FOREHAND"):"BACKHAND";
        }
        previousHits=game.Hits;previousBounce=game.Bounce;
    }
    public void Update(float dt){
        Poll();time+=dt;
        if(help)return;
        if(menu||paused){if(lab)demo+=slow?dt*.5f:dt;return;}
        if(movie!=null){
            playhead+=dt*.44f;
            if(playhead>movie[movie.Length-1][11]-movie[0][11]+.22f){movie=null;dirty=true;}
            return;
        }
        if(game.State==Rally.Phase.Finished)return;
        pending+=dt;impact=Math.Max(0,impact-dt);
        if(flash>0){flash-=dt;if(flash<=0)dirty=true;}
        while(pending>=tick){SimulationStep();pending-=tick;}
        float shift=game.Players[0].X*.52f+game.X*.165f;
        follow+=(shift-follow)*(float)(1-Math.Exp(-dt*6.9));
        if(game.State==Rally.Phase.Toss&&(int)(game.Clock*25)!=oldClock){
            oldClock=(int)(game.Clock*25);dirty=true;
        }
    }
    float[] Frame(){
        if(movie!=null){
            int j=0;
            while(j+1<movie.Length&&movie[j+1][11]-movie[0][11]<=playhead)j++;
            var copy=(float[])movie[j].Clone();
            copy[29]=0;copy[42]=0;
            int last=movie.Length-1;
            while(last>0&&movie[last-1][30]==movie[movie.Length-1][30])last--;
            if(last>0&&Math.Abs(movie[last][11]-copy[11])<.59f){
                int k=(int)movie[last][13],p=k==0?15:19;
                float dr=k==0?1:-1;
                float lateral=(movie[last][23]-movie[last][p])>0?1:-1;
                copy[0]=copy[p]+lateral*3.2f;copy[1]=1.52f;copy[2]=copy[p+1]-dr*4.28f;
                copy[3]=copy[p]+lateral*.23f;copy[4]=1.22f;copy[5]=copy[p+1]+.3f*dr;
                copy[6]=38;copy[7]=5.2f;
            }
            return copy;
        }
        float[] v=new float[47];v[45]=4;
        v[31]=techniques[0][5];v[32]=techniques[1][5];
        v[35]=game.Players[0].Hand;v[38]=game.Players[1].Hand;
        v[8]=court==1?-.87f:.55f;v[9]=court==2?.44f:.71f;v[10]=night?1:0;
        v[11]=time;v[12]=court;v[13]=1-game.Receiver;
        if(menu){
            Demo(v);return v;
        }
        v[0]=follow;v[1]=camera==0?9.2f:camera==1?6.6f:14.8f;
        v[1]+=impact*.11f*(float)Math.Sin(time*124);
        v[2]=camera==0?-24:camera==1?-22.35f:-26;
        v[3]=follow*.48f;v[4]=.16f;v[5]=camera==2?-3.8f:-4.65f;v[6]=camera==2?51:46;
        for(int i=0;i<2;i++){
            var p=game.Players[i];int j=15+4*i;
            v[j]=p.X;v[j+1]=p.Z;
            v[j+2]=p.Motion<0?187+13*p.Footwork+p.Stride*12:Clip(i,p.Motion,p.Slice,p.Overhead)*17+8*(1+Math.Max(-1,Math.Min(1,p.MotionTime)));
            if(p.Motion>0&&!p.Overhead){
                float close=Math.Max(0,1-Math.Abs(p.MotionTime)*3.1f);
                v[33+3*i]=Math.Min(.64f,Math.Max(-.49f,p.HitHeight-1.05f))*close;
                v[34+3*i]=(p.Motion==1?1:-1)*Math.Max(-.54f,Math.Min(.36f,p.HitWidth-.8f))*close;
            }
            v[j+3]=p.Motion<0?p.Run:1;
        }
        v[23]=game.X;v[24]=Math.Max(.075f,game.Y);v[25]=game.Z;
        if(game.State==Rally.Phase.Ready){v[23]+=game.Players[game.Server].Hand*(game.Server==0?-.185f:.185f);v[25]+=game.Server==0?.38f:-.38f;}
        v[26]=Math.Min(.125f,Math.Max(.066f,(game.Z-v[2])*.0037f));
        if(game.State==Rally.Phase.InPlay){
            float lag=Math.Min(.034f,game.Flight);
            float scale=lag/(1+game.Flight*(game.IsServe?1.81f:1.06f));
            v[39]=game.VX*scale;v[40]=game.VY*lag;v[41]=game.VZ*scale;
            v[42]=1;
        }
        v[43]=bounceX;v[44]=bounceZ;v[45]=time-bounceTime;
        v[46]=game.State==Rally.Phase.Point?1:0;
        v[27]=game.TargetX;v[28]=game.TargetZ;
        v[29]=game.State==Rally.Phase.InPlay&&game.Bounce==0?1:0;v[30]=game.Hits;
        return v;
    }
    public void Draw(){
        var v=Frame();
        if(movie==null&&!menu&&!paused&&(game.State==Rally.Phase.InPlay||game.State==Rally.Phase.Toss)){
            tape.Enqueue(v);while(tape.Count>1&&time-tape.Peek()[11]>3.4f)tape.Dequeue();
        }
        if(dirty){PaintUI();dirty=false;}
        GPU.Check(GPU.PaintFrame(v));
    }
 }
}
