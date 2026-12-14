namespace BreakPoint
{
    // Launch preferences only. Court impact and aerodynamics are handled by BallMotion.
    internal struct ShotPhysics
    {
        public readonly float Pace, Top, Side, NetHeight;

        ShotPhysics(float pace, float top, float side, float netHeight)
        {
            Pace = pace;
            Top = top;
            Side = side;
            NetHeight = netHeight;
        }

        public static ShotPhysics Select(Rally.Stroke shot, bool serve)
        {
            if (serve)
            {
                switch (shot)
                {
                    case Rally.Stroke.Topspin: return new ShotPhysics(.84f, 3450, 300, 1.39f);
                    case Rally.Stroke.Slice: return new ShotPhysics(.92f, 410, 2950, 1.16f);
                    case Rally.Stroke.KickSlice: return new ShotPhysics(.87f, 2650, 2090, 1.32f);
                    default: return new ShotPhysics(1.09f, 640, 100, 1.12f);
                }
            }
            switch (shot)
            {
                case Rally.Stroke.Topspin: return new ShotPhysics(.91f, 3150, 0, 1.85f);
                case Rally.Stroke.Slice: return new ShotPhysics(.85f, -2200, 480, 1.26f);
                case Rally.Stroke.Drop: return new ShotPhysics(.69f, -2700, 110, 1.24f);
                case Rally.Stroke.Lob: return new ShotPhysics(.56f, 1550, 0, 4.25f);
                default: return new ShotPhysics(1.04f, 920, 0, 1.3f);
            }
        }
    }
}
