using System;

namespace BreakPoint
{
    // One player's mutable match state. A roster entry always creates a fresh instance.
    public sealed class Player : IPlayer
    {
        public string Name { get; private set; }
        public int Serve { get; private set; }
        public int Power { get; private set; }
        public int Speed { get; private set; }
        public int Control { get; private set; }
        public int Net { get; private set; }
        public float X { get; internal set; }
        public float Z { get; internal set; }

        public PlayerPose Pose
        {
            get
            {
                return MotionLibrary.Sample(this);
            }
        }

        internal float VelocityX, VelocityZ, HeldTime;
        internal float Preparation = 1;
        internal int StrokeSide;
        public float MotionTime, Stride, Run;
        public int Motion = -1;
        public int Delivery = 1, Forehand, Backhand = 1, Hand = 1, Footwork;
        public bool Slice, Overhead;
        public float HitDepth = .46f, HitHeight = 1.05f, HitWidth = .8f, Fatigue, LastAim;
        public int Repeats;
        public static Player Parse(string line)
        {
            if (line == null)
                throw new ArgumentNullException("line");
            string[] fields = line.Trim().Split('|');
            if (fields.Length != 6 || string.IsNullOrWhiteSpace(fields[0]))
                throw new FormatException("Each player needs a name and five ratings.");
            return new Player
            {
                Name = fields[0].Trim(),
                Serve = Rating(fields[1]),
                Power = Rating(fields[2]),
                Speed = Rating(fields[3]),
                Control = Rating(fields[4]),
                Net = Rating(fields[5])
            };
        }

        static int Rating(string text)
        {
            int value;
            if (!int.TryParse(text, out value) || value < 0 || value > 100)
                throw new FormatException("Player ratings must be whole numbers from 0 to 100.");
            return value;
        }
    }
}
