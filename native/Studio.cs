using System;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;

namespace BreakPoint {
 sealed partial class Game {
    readonly int[][] techniques={new[]{1,0,1,0,0,0},new[]{2,1,0,0,1,1}};
    readonly string[][] options={
        new[]{"Compact snap","High toss","Kick serve"},
        new[]{"Power drive","Heavy topspin","Inside-out whip"},
        new[]{"One-handed","Two-handed"},
        new[]{"Right","Left"},
        new[]{"Split step","Deep slide","Quick recovery"},
        new[]{"Nico   /   Ocean","Malik   /   Fire","Ari   /   Ice","Leo   /   Alpine"}
    };
    bool lab,slow;
    float demo;
    int edit,stroke,category,angle;
    void Configure(Rally.Player p,int i) {
        int[] spec=techniques[i];
        p.Delivery=spec[0];p.Forehand=spec[1];p.Backhand=spec[2];
        p.Hand=spec[3]==0?1:-1;p.Footwork=spec[4];
    }
    int Clip(int i,int motion,bool cut,bool smash) {
        if(smash)return 10;
        if(cut&&motion!=0)return motion==1?8:9;
        int[] spec=techniques[i];
        return (motion==0?0:motion==1?3:6)+spec[motion];
    }
    void StudioKey(Keys key) {
        if(key==Keys.Escape||key==Keys.T||key==Keys.Enter){
            lab=false;return;
        }
        if(key==Keys.Tab||key==Keys.X)edit=1-edit;
        if(key==Keys.Space)slow=!slow;
        if(key==Keys.B)angle=(angle+1)%3;
        if(key==Keys.Down||key==Keys.Up){
            category=(category+(key==Keys.Down?1:5))%6;
            if(category<3)stroke=category;
        }
        if(key==Keys.Right||key==Keys.Left) {
            int n=options[category].Length;
            techniques[edit][category]=(techniques[edit][category]+n+(key==Keys.Right?1:-1))%n;
        }
        if(key!=Keys.Space)demo=0;
        audio.Play(2);
    }
    void DrawStudio(){
        Text("S T R O K E     S T U D I O",79,59,18,Lime);
        Text("TECHNIQUE",70,96,56,White,true);
        Fill(78,189,280,53,edit==0?Lime:0x183148);
        Fill(373,189,280,53,edit==1?Lime:0x183148);
        Text("01   YOUR ATHLETE",218,202,18,edit==0?Ink:White,false,true,1);
        Text("02   RIVAL",513,202,18,edit==1?Ink:White,false,true,1);
        for(int i=0;i<6;i++){
            int y=265+i*66;
            Fill(78,y,575,59,i==category?0x27415c:0x112439,244);
            Text(new[]{"SERVE","FOREHAND","BACKHAND","HAND","FOOTWORK","KIT"}[i],118,y+20,15,i==category?Lime:Mist);
            Text(options[i][techniques[edit][i]],599,y+12,22,White,false,true,2);
            Text("‹",88,y+6,29,i==category?Lime:Mist);Text("›",617,y+6,29,i==category?Lime:Mist);
        }
        Text("TAB   Change side       B   Camera       SPACE   "+(slow?"Full speed":"Half speed"),76,685,18,Mist);
        Fill(78,746,575,76,Lime);Text("DONE",118,762,31,Ink,true);Text("ENTER",613,770,18,Ink,false,true,2);
        Fill(1100,780,436,65,Ink,210);
        Text(options[stroke][techniques[edit][stroke]].ToUpper(),1318,794,23,White,true,true,1);
        Fill(1100,842,436,4,Lime);
    }
    void Demo(float[] v){
        int i=lab?edit:0;
        int action=lab?stroke:0;
        int[] spec=techniques[i];
        int hand=spec[3]==0?1:-1;
        float t=lab?demo:time;
        float phase=(t%4.6f-2.25f)/1.58f;
        float u=Math.Min(1,Math.Max(-1,phase));
        float a=lab?(angle==0?.66f:angle==1?1.48f:2.68f):.72f+.177f*(float)Math.Sin(time*.5);
        float offset=action==0?1.47f:(action==1?hand:-hand)>0?1.13f:1.73f;
        float range=action==0?4.98f:4.77f;
        v[0]=(float)Math.Sin(a)*range;v[1]=1.36f;v[2]=-10.6f-(float)Math.Cos(a)*range;
        v[3]=-offset*(float)Math.Cos(a);v[4]=action==0?1.39f:1.06f;v[5]=-10.6f-offset*(float)Math.Sin(a);
        v[6]=action==0?39:36;v[7]=range;
        v[15]=0;v[16]=-10.6f;v[19]=-1;v[20]=11;
        v[17]=Clip(i,action,false,false)*17+8+8*u;
        v[18]=Math.Min(1,Math.Max(0,(1.36f-Math.Abs(phase))*3));
        v[31]=spec[5];v[35]=hand;
        if(action==0){
            v[23]=(.17f+.36f*Math.Min(u,0))*hand;
            v[24]=u<0?1.11f+(u+1)*1.53f+(float)Math.Sin((u+1)*Math.PI)*(spec[0]==0?.58f:spec[0]==1?1.08f:.81f):2.64f-u*1.64f;
            v[25]=-10.345f+Math.Max(u,0)*12;
        } else {
            v[23]=((action==1?.8f:-.8f)-u*1.26f)*hand;
            v[24]=1.05f+u*1.25f;v[25]=-10.14f+Math.Abs(u)*9;
        }
        v[26]=phase>1||u<-.76f&&action!=0?0:.043f;
    }
 }
}
