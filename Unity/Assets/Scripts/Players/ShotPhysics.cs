using System;

namespace BreakPoint
{
    // Arcade tuning. Spin is in rpm. Curve is lateral acceleration in drag-adjusted time.
    internal struct ShotPhysics
    {
        public readonly float Pace, Top, Side, Down, Curve, Rebound, Retain, NetHeight;

        ShotPhysics(float pace, float top, float side, float down, float curve,
            float rebound, float retain, float netHeight)
        {
            Pace = pace;
            Top = top;
            Side = side;
            Down = down;
            Curve = curve;
            Rebound = rebound;
            Retain = retain;
            NetHeight = netHeight;
        }

        public static ShotPhysics Select(Rally.Stroke shot, bool serve)
        {
            if (serve)
            {
                switch (shot)
                {
                    case Rally.Stroke.Topspin: return new ShotPhysics(.84f, 3450, 300, 12.5f, -3, 1.21f, .93f, 1.39f);
                    case Rally.Stroke.Slice: return new ShotPhysics(.92f, 410, 2950, 7.5f, -22, .83f, 1.04f, 1.16f);
                    case Rally.Stroke.KickSlice: return new ShotPhysics(.87f, 2650, 2090, 11.6f, -16, 1.14f, .98f, 1.32f);
                    default: return new ShotPhysics(1.09f, 640, 100, 6.6f, -1, 1, 1, 1.12f);
                }
            }
            switch (shot)
            {
                case Rally.Stroke.Topspin: return new ShotPhysics(.91f, 3150, 0, 15.1f, 0, 1.13f, 1.05f, 1.85f);
                case Rally.Stroke.Slice: return new ShotPhysics(.85f, -2200, 480, 9, -3, .79f, .97f, 1.26f);
                case Rally.Stroke.Drop: return new ShotPhysics(.69f, -2700, 110, 10, -1, .79f, .46f, 1.24f);
                case Rally.Stroke.Lob: return new ShotPhysics(.56f, 1550, 0, 13, 0, 1, .88f, 4.25f);
                default: return new ShotPhysics(1.04f, 920, 0, 12, 0, .96f, 1, 1.3f);
            }
        }

        // Solve a downward acceleration that clears the net even on a low pickup.
        public float Acceleration(float height, float time, float fraction, float drag)
        {
            float t = (float)(Math.Pow(1 + drag * time, fraction) - 1) / (drag * time);
            float lift = NetHeight - height * (1 - t) - Rally.Radius * t;
            return Math.Max(Down, 2 * lift / (time * time * t * (1 - t)));
        }
    }
}
