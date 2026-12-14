using System;
using System.IO;
using BreakPoint;
using Shot = BreakPoint.Rally.Stroke;

class ReturnTests
{
    const float Tick = 1f/120;
    static readonly string[] roster = File.ReadAllLines("Unity/Assets/Resources/Ratings.txt");

    static void Check(bool ok, string reason)
    {
        if (!ok) throw new Exception(reason);
    }

    static Rally Match(int level, int court, int profile)
    {
        var a = Player.Parse(roster[profile]);
        var b = Player.Parse(roster[7-profile]);
        PlayingStyles.Apply(a, profile%3);
        PlayingStyles.Apply(b, (profile+1)%3);
        return new Rally(a,b) { Difficulty = level, Surface = court };
    }

    static void Serve(Rally g, int aim, Shot stroke)
    {
        g.Step(Tick,0,0,true,stroke);
        for (int n=0; n<300 && g.Hits==0; n++)
            g.Step(Tick,aim,0,g.Toss < g.IdealRelease,stroke);
        Check(g.Hits==1,"Serve contact");
    }

    static void ServeMatrix()
    {
        int total=0, good=0;
        for (int level=0; level<4; level++)
        foreach (Shot shot in new[]{Shot.Drive,Shot.Topspin,Shot.Slice,Shot.KickSlice})
        for (int aim=-1; aim<=1; aim++)
        {
            int returned=0;
            for (int court=0; court<3; court++)
            for (int profile=0; profile<8; profile++)
            for (int spot=-1; spot<=1; spot++)
            {
                var g=Match(level,court,profile);
                for (int t=0; t<125; t++) g.Step(Tick,spot,0,false,shot);
                Serve(g,aim,shot);
                total++;
                for (int t=0; t<320 && g.State==Rally.Phase.InPlay && g.Hits==1; t++)
                    g.Step(Tick,0,0,false,Shot.Drive);
                Check(!g.Fault,"In-box serve expected");
                if (g.Hits<2) continue;
                for (int t=0; t<400 && g.State==Rally.Phase.InPlay && g.Bounce==0; t++)
                    g.Step(Tick,0,0,false,Shot.Drive);
                if (!g.Fault && g.Bounce==1) returned++;
            }
            if (level==1 && shot==Shot.Drive)
                Console.WriteLine("Flat serve, aim {0}, CPU returns in play {1}/72",aim,returned);
            Check(returned>=(aim<0 ? 30 : 60),"CPU return coverage "+level+" "+shot+" "+aim);
            good+=returned;
        }
        Console.WriteLine("{0} legal replies from {1} serves",good,total);
    }

    static void LateBall(int level,int court)
    {
        var near=Player.Parse(roster[0]);
        var far=Player.Parse(roster[1]);
        PlayingStyles.Apply(near,0);
        PlayingStyles.Apply(far,1);
        var g=new Rally(near,far){Difficulty=level, Surface=court};
        Serve(g,0,Shot.Drive);
        float peak=0, landing=0, blockSpeed=0, turn=0;
        for (int t=0; t<900 && g.Hits<4 && g.State==Rally.Phase.InPlay; t++)
        {
            int hits=g.Hits;
            bool pressed=hits==2 && g.Z-near.Z<1.5f;
            float dx=g.TargetX-Math.Sign(g.TargetX)*.5f-near.X;
            float move=hits==2 && !pressed && Math.Abs(dx)>.12f ? Math.Sign(dx) : 0;
            float vy=g.VY;
            int bounce=g.Bounce;
            g.Step(Tick,move,0,pressed,Shot.Drive);
            if (g.Hits==3)
            {
                Check(g.LateReturn,"Expected late contact");
                peak=Math.Max(peak,g.Y);
                if (g.Bounce==1) landing=g.LandingZ;
                blockSpeed=g.LastSpeed;
                if (far.MotionTime<0) turn=Math.Max(turn,Math.Abs(GroundstrokeTurn.Sample(far).Shoulders));
            }
            if (g.Hits==4)
            {
                Check(bounce==1 && vy>0 && g.RisingDrive && g.LastStroke==Shot.Drive,"Attack on rise");
                Check(far.Z<9 && turn>65 && far.Preparation>.9f,"Advance and coil before attacking");
                Check(g.LastSpeed>1.65f*blockSpeed && g.TargetX*near.X<0,"Drive into open court");
            }
        }
        Check(g.Hits==4 && !g.Fault,"Four-shot sequence");
        Check(peak>2.65f && landing>4 && landing<7 && blockSpeed<70,"Short, slow, high");
        if (level==1) Console.WriteLine("Surface {0} block {1:F0} km/h, peak {2:F2} m, depth {3:F2} m, drive {4:F0} km/h",
            court,blockSpeed,peak,landing,g.LastSpeed);
    }

    static void Limits()
    {
        foreach (bool within in new[]{false,true})
        {
            var g=Match(1,0,0);
            g.Local=true;
            Serve(g,0,Shot.Drive);
            var p=g.Players[1];
            p.X=within ? -2.4f : 2.4f;
            for (int t=0; t<300 && g.State==Rally.Phase.InPlay && g.Hits==1; t++)
            {
                g.SecondPressed=g.Z>p.Z+.12f;
                g.Step(Tick,0,0,false,Shot.Drive);
            }
            if (within) Check(g.Hits==2 && g.LateReturn && p.HitDepth<0,"Behind-body block");
            else Check(g.Hits==1 && g.Score[0]==1,"Unreachable ball stays an ace");
        }
    }

    static int Main()
    {
        try
        {
            ServeMatrix();
            for (int level=0; level<4; level++)
            for (int surface=0; surface<3; surface++) LateBall(level,surface);
            Limits();
            return 0;
        }
        catch (Exception ex) { Console.WriteLine(ex.Message); return 1; }
    }
}
