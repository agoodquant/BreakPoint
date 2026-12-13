using System;
using System.IO;
using BreakPoint;

class SimulationTest
{
    static int Main()
    {
        string[] lines = File.ReadAllLines("Unity/Assets/Resources/Ratings.txt");
        if (lines.Length != 80) throw new Exception("Roster changed");
        int longest=0;
        for (int i=0;i<lines.Length;i++) {
            var game=new Rally(Rally.Player.Parse(lines[i]), Rally.Player.Parse(lines[(i+1)%lines.Length]));
            for(int n=0;n<150000 && game.State!=Rally.Phase.Finished;n++) {
                game.Step(1f/120f, game.Hits%4<2 ? -1:1, 0, true, (Rally.Stroke)(i%4));
                if (float.IsNaN(game.X+game.Y+game.Z)) throw new Exception("Trajectory invalid");
                longest=Math.Max(longest,game.Hits);
            }
            if (game.State!=Rally.Phase.Finished || Math.Abs(game.Score[0]-game.Score[1])<2)
                throw new Exception("Scoring failure: "+i);
        }
        Console.WriteLine("Completed 80 matches. Longest rally: "+longest);
        return 0;
    }
}
