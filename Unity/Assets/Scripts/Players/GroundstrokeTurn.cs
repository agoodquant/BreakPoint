using System;

namespace BreakPoint
{
    // Normalized stroke time runs from -1 at takeback through 0 at impact to 1 at recovery.
    // Angles are local degrees. Handedness and court end are handled by the rig root.
    internal struct GroundstrokeTurn
    {
        public float Pelvis, Shoulders, Load, Drive, Weight, Side;

        public bool Single;
        public float StepIn, StepThrough, FrontLift, RearLift, Extension, Recover;

        static float Ease(float begin, float end, float t)
        {
            float x = Math.Max(0, Math.Min(1, (t-begin)/(end-begin)));
            return x*x*(3-2*x);
        }

        public static GroundstrokeTurn Sample(Player p)
        {
            if (p.Motion < 1 || p.Overhead) return new GroundstrokeTurn();
            float t = p.MotionTime;
            bool forehand = p.Motion == 1;
            bool two = !forehand && !p.Slice && p.Backhand == 1;
            float side = forehand ? 1 : -1;
            bool single = !forehand && !two && !p.Slice;
            float intensity = (p.Slice ? .79f : 1) * (.46f + .54f * p.Preparation);
            float step = Ease(-.83f, -.24f, t);
            float trail = Ease(.14f, .63f, t);
            float recover = 1-Ease(.72f, 1, t);
            float release = 1-Ease(.47f, 1, t);
            float load = Ease(-1, -.51f, t);
            float hips = Ease(-.55f, .17f, t);
            float chest = Ease(-.32f, forehand ? .25f : two ? .33f : .46f, t);
            float takeback = forehand ? 78 : two ? 88 : 94;
            float finish = forehand ? 73 : two ? 65 : 30;
            float hipStart = forehand ? 36 : 45;
            float hipEnd = forehand ? 39 : two ? 35 : 18;
            return new GroundstrokeTurn
            {
                Side = side,
                Single = single,
                StepIn = step,
                StepThrough = trail,
                FrontLift = 4*step*(1-step),
                RearLift = 4*trail*(1-trail),
                Recover = recover,
                Extension = Ease(-.29f, -.025f, t) * (1-Ease(.46f, .84f, t)),
                Weight = load * release,
                Load = load * (1-hips),
                Drive = hips * release,
                Pelvis = side * intensity * (hipStart * load - (hipStart+hipEnd) * hips) * release,
                Shoulders = side * intensity * (takeback * load - (takeback+finish) * chest) * release
            };
        }
    }
}
