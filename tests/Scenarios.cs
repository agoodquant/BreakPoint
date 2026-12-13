using System;
using System.IO;
using BreakPoint;
class Scenarios {
    static void Require(bool ok, string label){
        if(!ok)throw new Exception(label);
    }
    static void Main(){
        string[] roster=File.ReadAllLines("Unity/Assets/Resources/Ratings.txt");
        var choices=new Random(5701);
        int total=0,longest=0,breakers=0,passes=0;
        int[] returns=new int[4];
        foreach(int court in new[]{0,1,2})
        foreach(int level in new[]{0,1,2,3})
        foreach(int mode in new[]{0,1,2,3,4})
        for(int j=0;j<4;j++){
            var a=Rally.Player.Parse(roster[total%80]);
            var b=Rally.Player.Parse(roster[(total+1)%80]);
            a.Hand=(j%2==0)?1:-1;b.Hand=-a.Hand;
            a.Forehand=(level+j)%3;b.Forehand=(court+j)%3;
            a.Backhand=j%2;b.Backhand=1-j%2;
            a.Delivery=j%3;b.Delivery=court;
            a.Footwork=(court+level)%3;b.Footwork=level%3;
            var match=new Rally(a,b){Local=mode==3,ShortSet=mode==4,Difficulty=level,Target=mode==2?10:7,Surface=court};
            float lastZ=match.Z;int lastScore=0;bool breaker=false;
            for(int k=0;k<380000&&!match.Over;k++){
                float steer=match.Hits%4<2?-1:1;
                bool engage=match.Hits<18&&choices.Next(50)!=1;
                match.SecondPressed=match.Hits<21;
                match.SecondX=match.Hits%3==0?1:-1;
                match.SecondShot=(Rally.Stroke)(k/90%4);
                match.Step(1/120f,steer,0,engage,(Rally.Stroke)((match.Hits/2+j)%4));
                Require(!float.IsNaN(match.X+match.Y+match.Z),"Finite coordinates");
                if(match.Breaker)breaker=true;
                if(match.State==Rally.Phase.InPlay&&match.Z*lastZ<0) {
                    Require(match.Y>.91f,"Net clearance");
                    passes++;
                }
                if(match.State==Rally.Phase.InPlay){
                    Require(Math.Abs(match.TargetX)<5.7f,"Shot spread");
                    if(match.IsServe)Require(Math.Abs(match.TargetZ)<=6.4f,"Serve depth");
                    if(match.Hits>1)returns[(int)match.LastStroke]++;
                }
                if(match.State==Rally.Phase.Ready){
                    if(!match.ShortSet){
                        lastScore=match.Score[0]+match.Score[1];
                        Require(match.Server==(lastScore+1)/2%2,"Server order");
                    }
                }
                lastZ=match.Z;
            }
            Require(match.Over,"Timeout at "+total);
            if(mode==4)Require(Math.Max(match.Games[0],match.Games[1])==3,"Set scoring");
            else Require(Math.Max(match.Score[0],match.Score[1])>=match.Target&&Math.Abs(match.Score[0]-match.Score[1])>=2,"Win by two");
            longest=Math.Max(longest,match.Best);
            if(breaker)breakers++;
            total++;
        }
        foreach(int n in returns)Require(n>0,"Missing shot type");
        Console.WriteLine("{0} matches, {1} net crossings, {2} tiebreaks, {3} longest rally",total,passes,breakers,longest);
    }
}
