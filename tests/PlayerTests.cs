using System;
using System.Collections.Generic;
using System.IO;
using BreakPoint;

class PlayerTests
{
    static void Require(bool value, string message)
    {
        if (!value) throw new Exception(message);
    }

    static void Main()
    {
        string[] roster = File.ReadAllLines("Unity/Assets/Resources/Ratings.txt");
        var samples = new HashSet<int>();
        foreach (string row in roster)
        {
            Player p = Player.Parse(row);
            IPlayer athlete = p;
            string name = athlete.Name;
            int speed = p.Speed;
            for (int style = 0; style < 3; style++)
            {
                PlayingStyles.Apply(p, style);
                Require(name == athlete.Name && speed == p.Speed, "A technique changed the rating profile.");
                p.Motion = -1;
                for (int i = 0; i <= 12; i++)
                {
                    p.Stride = i / 12f;
                    samples.Add((int)athlete.Pose.Frame);
                }
                for (int motion = 0; motion <= 2; motion++)
                for (int variant = 0; variant < 3; variant++)
                for (int i = 0; i <= 16; i++)
                {
                    p.Motion = motion;
                    p.MotionTime = i / 8f - 1;
                    p.Slice = variant == 1 && motion != 0;
                    p.Overhead = variant == 2 && motion != 0;
                    float frame = athlete.Pose.Frame;
                    Require(frame >= 0 && frame < 187, "Shot sampled running frames.");
                    samples.Add((int)frame);
                }
            }
        }
        Require(samples.Count == 226, "An animation is unreachable.");
        bool rejected = false;
        try { Player.Parse("Bad|101|90|90|90|90"); }
        catch (FormatException) { rejected = true; }
        Require(rejected, "Out-of-range rating accepted.");
        Console.WriteLine("Passed {0} profiles and {1} distinct pose samples.", roster.Length, samples.Count);
    }
}
