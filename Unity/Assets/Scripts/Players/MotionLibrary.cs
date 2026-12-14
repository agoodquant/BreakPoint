using System;

namespace BreakPoint
{
    // Geometry layout is written by tools/motions.js. Each shot spans preparation,
    // contact (sample 8) and recovery. Running cycles include the wrap sample.
    public static class MotionLibrary
    {
        const int ShotLength = 17;
        const int RunLength = 13;
        const int ShotCount = 11;
        public const int FrameCount = ShotLength * ShotCount + 3 * RunLength;
        public static int Clip(int motion, int delivery, int forehand, int backhand, bool slice, bool overhead)
        {
            if (overhead)
                return 10;
            if (motion == 0)
                return delivery;
            if (slice)
                return motion == 1 ? 8 : 9;
            return motion == 1 ? 3 + forehand : 6 + backhand;
        }

        public static PlayerPose Run(Player p)
        {
            float start = ShotCount * ShotLength + RunLength * p.Footwork;
            return new PlayerPose(start + Clamp(p.Stride, 0, 1) * (RunLength - 1), p.Run, 0, 0);
        }

        public static PlayerPose Sample(Player p)
        {
            if (p.Motion < 0) return Run(p);
            int clip = Clip(p.Motion, p.Delivery, p.Forehand, p.Backhand, p.Slice, p.Overhead);
            float frame = clip * ShotLength + 8 * (1 + Clamp(p.MotionTime, -1, 1));
            float reach = p.Motion == 0 || p.Overhead ? 0 : Math.Max(0, 1 - Math.Abs(p.MotionTime) * 3.1f);
            float lateral = (p.Motion == 1 ? 1 : -1) * Clamp(p.HitWidth - .8f, -.54f, .36f);
            return new PlayerPose(frame, 1, lateral * reach, Clamp(p.HitHeight - 1.05f, -.65f, .6f) * reach);
        }

        static float Clamp(float value, float low, float high)
        {
            return Math.Max(low, Math.Min(high, value));
        }
    }
}
