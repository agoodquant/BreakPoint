namespace BreakPoint
{
    // Both keyboards share the same priority and serve chord rules.
    public struct ShotInput
    {
        public readonly Rally.Stroke Shot;
        public readonly bool Held;

        public ShotInput(bool serving, bool flat, bool top, bool drop, bool lob, bool slice)
        {
            Held = flat || top || slice || (!serving && (drop || lob));
            Shot = serving && top && lob ? Rally.Stroke.KickSlice :
                slice ? Rally.Stroke.Slice :
                top ? Rally.Stroke.Topspin :
                !serving && drop ? Rally.Stroke.Drop :
                !serving && lob ? Rally.Stroke.Lob : Rally.Stroke.Drive;
        }
    }
}
