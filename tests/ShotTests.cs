using System;
using BreakPoint;
using Shot = BreakPoint.Rally.Stroke;

class ShotTests
{
    const float Tick = 1f / 120;
    static void Check(bool result, string detail)
    {
        if (!result) throw new Exception(detail);
    }

    struct Trace
    {
        public float Speed, Net, Height, Break, Spin;
    }

    static Trace Measure(Shot shot, bool serve, int surface)
    {
        const string profile = "Demo|90|90|90|90|90";
        var g = new Rally(Player.Parse(profile), Player.Parse(profile)) { Local = true, Surface = surface };
        Shot start = serve ? shot : Shot.Drive;
        if (start == Shot.KickSlice) start = Shot.Topspin;
        g.Step(Tick, 0, 0, true, start);
        while (g.Hits == 0)
        {
            bool hold = g.Toss < g.IdealRelease;
            Shot key = shot == Shot.KickSlice && g.Toss > .2f && g.Toss < .55f ? shot : start;
            g.Step(Tick, 0, 0, hold, hold ? key : Shot.Drive);
        }
        if (!serve)
        {
            g.SecondPressed = true;
            g.SecondShot = shot;
            for (int n = 0; n < 300 && g.Hits < 2; ++n)
                g.Step(Tick, 0, 0, false, Shot.Drive);
            Check(g.Hits == 2, "Return");
        }
        Check(g.LastStroke == shot, "Shot latch " + shot);
        float fromX = g.X, fromZ = g.Z;
        var t = new Trace { Speed = g.LastSpeed, Spin = Math.Abs(g.TopRpm) };
        g.SecondPressed = false;
        for (int i = 0; i < 600 && g.State == Rally.Phase.InPlay; i++)
        {
            float lastZ = g.Z;
            g.Step(Tick, 0, 0, false, Shot.Drive);
            if (lastZ * g.Z <= 0) t.Net = g.Y;
            if (g.Bounce == 0)
            {
                float line = fromX + (g.TargetX - fromX) * (g.Z - fromZ) / (g.TargetZ - fromZ);
                t.Break = Math.Max(t.Break, Math.Abs(g.X - line));
            }
            else t.Height = Math.Max(t.Height, g.Y);
        }
        Check(t.Net > .95f && t.Height > .1f, "Flight " + shot);
        Console.WriteLine("{0} {1} {2}: {3:F1} km/h, net {4:F2}, bounce {5:F2}, curve {6:F2}",
            surface, serve ? "serve" : "return", shot, t.Speed, t.Net, t.Height, t.Break);
        return t;
    }

    static void Main()
    {
        Check(!new ShotInput(true,false,false,false,true,false).Held, "L alone");
        Check(new ShotInput(true,false,true,false,false,true).Shot == Shot.KickSlice, "J+I");
        Check(new ShotInput(true,false,true,false,true,false).Shot == Shot.Topspin, "J+L is just kick");
        Check(new ShotInput(true,false,true,false,true,false,secondPlayer: true).Shot == Shot.KickSlice, "2+4");
        Check(new ShotInput(false,false,false,true,false,false).Shot == Shot.Drop, "K");
        Check(new ShotInput(false,false,false,false,true,false).Shot == Shot.Lob, "L");
        Check(new ShotInput(true,false,false,false,false,true).Shot == Shot.Slice, "I");
        for (int court = 0; court < 3; ++court)
        {
            foreach (bool serve in new[] {true, false})
            {
                Trace flat = Measure(Shot.Drive, serve, court);
                Trace top = Measure(Shot.Topspin, serve, court);
                Trace slice = Measure(Shot.Slice, serve, court);
                Check(flat.Spin > 0 && top.Spin > flat.Spin && flat.Speed > top.Speed, "Spin / speed");
                Check(top.Net > flat.Net && top.Height > flat.Height && flat.Height > slice.Height, "Arc / bounce");
                if (serve)
                {
                    Trace mix = Measure(Shot.KickSlice, true, court);
                    Check(mix.Height > flat.Height && mix.Break > top.Break && slice.Break > mix.Break, "Combo");
                }
                else
                {
                    Trace lob = Measure(Shot.Lob, false, court);
                    Measure(Shot.Drop, false, court);
                    Check(lob.Net > top.Net, "Lob");
                }
            }
        }
    }
}
