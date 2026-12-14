using System;
using BreakPoint;
using Shot = BreakPoint.Rally.Stroke;

class StrokeTests
{
    const float Tick = 1f/120;
    static Player Athlete()
    {
        return Player.Parse("Test|92|90|91|95|88");
    }

    static void Check(bool ok, string label)
    {
        if (!ok) throw new Exception(label);
    }

    static GroundstrokeTurn At(Player p,float time)
    {
        p.MotionTime = time;
        return GroundstrokeTurn.Sample(p);
    }

    static void Motion(int stroke, int backhand)
    {
        var p = Athlete();
        p.Motion = stroke;
        p.Backhand = backhand;
        var ready = At(p,-1);
        var load = At(p,-.51f);
        var release = At(p,-.32f);
        var hit = At(p,0);
        var finish = At(p,.47f);
        var reset = At(p,1);
        Check(ready.Shoulders == 0 && reset.Shoulders == 0 && reset.Pelvis == 0, "Recovery");
        Check(Math.Abs(load.Shoulders-load.Pelvis) > 35, "Shoulder and hip separation");
        Check(Math.Abs(release.Pelvis) < Math.Abs(load.Pelvis)-10, "Pelvis leads");
        Check(Math.Abs(release.Shoulders-load.Shoulders) < 1, "Hold shoulders into release");
        Check(hit.Pelvis*load.Pelvis < 0 && load.Shoulders*finish.Shoulders < 0, "Unwind");
        Check(hit.Drive>.7f && load.Load>.95f,"Transfer");
        Console.WriteLine("Shot {0}/{1}, shoulder yaw {2:F0}, {3:F0}, {4:F0}",stroke,backhand,
            load.Shoulders,hit.Shoulders,finish.Shoulders);
        p.Overhead = true;
        Check(At(p,-.5f).Weight == 0,"Overhead");
    }

    static void WaitForServe(Rally g)
    {
        for(int i=0;i<800 && g.State!=Rally.Phase.Ready;i++)
            g.Step(Tick,0,0,false,Shot.Drive);
        Check(g.State==Rally.Phase.Ready,"Reset");
    }

    static void Position()
    {
        var g = new Rally(Athlete(),Athlete()) { Local=true };
        for (int turn=0;turn<4;turn++)
        {
            int server = g.Server;
            var p = g.Players[server];
            float homeZ=p.Z, away=Math.Sign(p.X);
            g.SecondPressed = false;
            for (int j=0;j<200;j++)
            {
                g.SecondX=away;
                g.Step(Tick,away,0,false,Shot.Drive);
            }
            Check(Math.Abs(p.X*away-(Rally.Singles-.38f))<.001f,"Sideline");
            for(int j=0;j<200;j++)
            {
                g.SecondX=-away;
                g.Step(Tick,-away,0,false,Shot.Drive);
            }
            Check(Math.Abs(p.X*away-.38f)<.001f && p.Z==homeZ,"Centre mark");
            g.SecondX=away;
            g.SecondPressed=server==1;
            g.SecondShot=Shot.Topspin;
            g.Step(Tick,away,0,server==0,Shot.Topspin);
            while(g.Toss<Rally.PlantTime)
            {
                g.SecondShot=Shot.KickSlice;
                g.Step(Tick,away,0,true,Shot.KickSlice);
            }
            float planted=p.X;
            Check(planted*away>.5f,"Opening step");
            while(g.State==Rally.Phase.Toss)
            {
                g.SecondPressed=server==1 && g.Toss<g.IdealRelease;
                g.SecondX=-away;
                g.Step(Tick,-away,0,g.Toss<g.IdealRelease,Shot.Topspin);
            }
            Check(p.X==planted && g.ServeChoice==Shot.KickSlice && g.Timing>.95f,"Plant and timing");
            Check(Math.Abs(g.TargetX+away*3.75f)<.01f,"Aim after plant");
            g.SecondPressed=false;
            WaitForServe(g);
        }
        Console.WriteLine("Both servers and both halves passed.");
    }

    static void Anticipation()
    {
        var g = new Rally(Athlete(),Athlete()) { Local=true };
        float earliest = 0, deepest = 0;
        for (int i=0;i<400 && g.Hits<2;i++)
        {
            g.SecondPressed=true;
            g.SecondShot=Shot.Drive;
            g.Step(Tick,0,0,g.State==Rally.Phase.Ready || g.Toss<g.IdealRelease,Shot.Drive);
            var p=g.Players[1];
            if (g.Hits==1 && p.Motion>0)
            {
                earliest=Math.Min(earliest,p.MotionTime);
                deepest=Math.Max(deepest,Math.Abs(GroundstrokeTurn.Sample(p).Shoulders));
            }
        }
        Check(g.Hits==2 && earliest<-.9f && deepest>70,"Full return preparation");
        Console.WriteLine("Return starts at phase {0:F2}, peak coil {1:F1}",earliest,deepest);
    }

    static Rally Incoming()
    {
        var game = new Rally(Athlete(),Athlete()) { Local = true };
        game.Step(Tick,0,0,true,Shot.Drive);
        for (int i=0; i<300 && game.Hits==0; ++i)
            game.Step(Tick,0,0,game.Toss < game.IdealRelease,Shot.Drive);
        Check(game.Hits == 1, "Incoming feed");
        game.SecondShot = Shot.Drive;
        return game;
    }

    static void Movement()
    {
        var g = Incoming();
        var p = g.Players[1];
        p.X = 4.9f;
        g.SecondX = -1;
        for (int i=0; i<49; ++i) g.Step(Tick,0,0,false,Shot.Drive);
        Check(p.Motion < 0 && p.HeldTime == 0, "Running before the press");
        float free = -p.VelocityX, previous = free;
        g.SecondPressed = true;
        float first = 0, middle = 0;
        for (int i=0; i<58; ++i)
        {
            g.Step(Tick,0,0,false,Shot.Drive);
            if (i==0)
            {
                Check(p.Motion>0 && Math.Abs(GroundstrokeTurn.Sample(p).Shoulders)>0,"Turn on first held tick");
                first = -p.VelocityX;
            }
            if (i==28) middle = -p.VelocityX;
            Check(Math.Abs(previous+p.VelocityX) <= 19.1f*Tick, "Speed discontinuity");
            previous = -p.VelocityX;
        }
        Console.WriteLine("Run / press / 240ms / 480ms: {0:F2}, {1:F2}, {2:F2}, {3:F2} m/s",
            free, first, middle, previous);
        Check(free>7 && first>.96f*free && first>middle && middle>previous && previous>1, "Progressive deceleration");
        g.SecondPressed = false;
        for (int i=0; i<22; ++i) g.Step(Tick,0,0,false,Shot.Drive);
        Check(p.Motion<0 && p.StrokeSide==0, "Release cancels the load");
    }

    static float ReturnSpeed(int delay)
    {
        var game=Incoming();
        game.Players[1].X=-3.1f;
        game.Players[1].Z=10.7f;
        for (int i=0; i<230 && game.Hits==1; ++i)
        {
            game.SecondPressed = i>=delay;
            game.Step(Tick,0,0,false,Shot.Drive);
        }
        Check(game.Hits==2, "Timing test return");
        Console.WriteLine("Delay {0}, load {1:F2}, speed {2:F1} km/h",delay,game.Players[1].Preparation,game.LastSpeed);
        return game.LastSpeed;
    }

    static void StepThrough()
    {
        var p = Athlete();
        p.Motion=2;
        p.Backhand=0;
        var coil=At(p,-.5f);
        var contact=At(p,0);
        var finish=At(p,.42f);
        var recover=At(p,.68f);
        Check(coil.FrontLift>.8f && coil.RearLift==0, "Step out");
        Check(contact.Single && contact.StepIn==1 && contact.StepThrough==0 &&
            contact.Extension==1 && contact.FrontLift==0, "Plant and extend");
        Check(finish.RearLift>.8f && finish.Extension==1 && finish.Shoulders>contact.Shoulders,
            "Swing drives the trailing step");
        Check(recover.StepThrough==1 && recover.RearLift==0 && recover.Recover==1, "Feet level");
        p.Backhand=1;
        Check(!At(p,0).Single, "Two-handed stance stays independent");
    }

    static int Main()
    {
        try
        {
            Motion(1,0); Motion(2,0); Motion(2,1); Position(); Anticipation(); Movement(); StepThrough();
            Check(ReturnSpeed(0)>ReturnSpeed(81), "Rushed swing should lose pace");
            return 0;
        }
        catch(Exception ex) { Console.WriteLine(ex.Message); return 1; }
    }
}
