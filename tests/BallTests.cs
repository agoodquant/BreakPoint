using System;
using BreakPoint;
using Shot = BreakPoint.Rally.Stroke;

class BallTests
{
    const float Tick = 1f / 120;
    static void Require(bool ok, string message)
    {
        if (!ok) throw new Exception(message);
    }

    static float Drop(int surface)
    {
        var ball = new BallMotion { Y = 2.54f + BallMotion.Radius };
        float apex = 0, px, pz;
        int impacts = 0;
        for (int i = 0; i < 1400; ++i)
        {
            if (ball.Advance(Tick, surface, out px, out pz)) impacts++;
            Require(ball.Y >= BallMotion.Radius-.00001f, "Penetrated floor");
            if (impacts == 1) apex = Math.Max(apex, ball.Y-BallMotion.Radius);
        }
        Require(ball.Rolling && impacts > 2, "Did not settle");
        return apex;
    }

    static Rally Serve(float aim, int target)
    {
        const string p = "Demo|90|90|90|90|90";
        var game = new Rally(Player.Parse(p),Player.Parse(p)) { Local=true, Target=target };
        game.Step(Tick,aim,0,true,Shot.Drive);
        for (int k=0; k<250 && game.Bounce==0; k++)
            game.Step(Tick,aim,0,false,Shot.Drive);
        return game;
    }

    static void Run()
    {
        float hard = Drop(0), clay = Drop(1), grass = Drop(2);
        Console.WriteLine("Drop 2.54 m: hard {0:F3} m, clay {1:F3} m, grass {2:F3} m",hard,clay,grass);
        Require(hard >= 1.35f && hard <= 1.47f && clay>hard && grass<hard, "Rebound");
        for (int i = 0; i < 2; ++i)
        {
            float d = i==1 ? 1 : -1;
            Require(Rally.InCourt(4.115f,11.885f*d,i,false,1),"Corner");
            Require(Rally.InCourt(-4.124f,10*d,i,false,1),"Line overlap");
            Require(!Rally.InCourt(-4.14f,10*d,i,false,1),"Wide");
            Require(!Rally.InCourt(0,11.91f*d,i,false,1),"Long");
            Require(Rally.InCourt(-d,6.4f*d,i,true,1),"Service line");
            Require(!Rally.InCourt(d,6*d,i,true,1),"Wrong box");
            Require(!Rally.InCourt(-d,6.45f*d,i,true,1),"Service long");
            Require(Rally.InCourt(d,6*d,i,true,-1),"Ad side");
        }
        var live = Serve(0,7);
        Require(!live.Fault && live.State == Rally.Phase.InPlay && live.Bounce == 1, "Good serve");
        while (live.State == Rally.Phase.InPlay && live.Flight < 3)
            live.Step(Tick,0,0,false,Shot.Drive);
        Require(live.Score[0]==1 && live.BallVisible,"Unreturned serve");
        var wide = Serve(-1,7);
        Require(wide.Fault && wide.Score[1]==1 && wide.Bounce==1 && wide.VY>0,"Out bounce");
        Require(wide.LandingX < -4.13f && Math.Abs(wide.LandingZ-5.8f)<.02f,"Contact location");
        float z = wide.Z;
        for (int i=0;i<45;++i) wide.Step(Tick,0,0,true,Shot.Topspin);
        Require(wide.Y>.2f && wide.Z > z+1 && wide.BallVisible,"Motion after out");
        for (int i=0;i<1200;++i) wide.Step(Tick,0,0,false,Shot.Drive);
        Require(wide.Score[1]==1 && wide.Score[0]==0 && wide.BallVisible,"Duplicate award");
        Require(wide.State==Rally.Phase.Ready && wide.Y<.035f && Math.Abs(wide.VZ)<.01f,"Loose ball settled");
        wide.SecondPressed = true;
        wide.SecondShot = Shot.Slice;
        wide.Step(Tick,0,0,false,Shot.Drive);
        Require(wide.State==Rally.Phase.Toss && wide.BallVisible && !wide.Fault,"Next serve");
        var test = new BallMotion { X=11.8f,Y=1,Vx=22 };
        float x0,z0;
        test.Advance(Tick,0,out x0,out z0);
        Require(test.HitFence() && test.Vx<0 && test.Vx>-22,"Wall");
        var low = new BallMotion { X = 1, Y = .6f, Z = .12f, Vz = 26 };
        Require(low.HitNet(1,.62f,-.1f) && low.Vz < 0 && low.Z < 0,"Net");
        var final = new Rally(Player.Parse("A|90|90|90|90|90"),Player.Parse("B|90|90|90|90|90")) { Local = true };
        final.Score[1] = 6;
        for (int k = 0; k < 250 && !final.Over; k++)
            final.Step(Tick,-1,0,k==0,Shot.Drive);
        float finalZ = final.Z;
        for (int k=0; k<30; k++) final.Step(Tick,0,0,false,Shot.Drive);
        Require(final.Over && final.Score[1]==7 && final.Z>finalZ && final.BallVisible,"Match point");
        var a = new BallMotion { Y=1,Vz=30 };
        var b = a; b.Wx = 3000*BallMotion.Rpm;
        var c = a; c.Wy = 2000*BallMotion.Rpm;
        for(int i=0;i<30;i++) { a.Fly(Tick); b.Fly(Tick); c.Fly(Tick); }
        Require(a.Vz<30 && b.Y<a.Y && c.X>0,"Drag and Magnus");
        Console.WriteLine("Ball, bounds, scoring, wall and spin checks passed.");
    }

    static int Main()
    {
        try { Run(); return 0; }
        catch(Exception ex) { Console.WriteLine(ex.Message); return 1; }
    }
}
