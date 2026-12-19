namespace BreakPoint
{
    // Player one serves with J + I. Player two retains 2 + 4.
    public struct ShotInput
    {
        public readonly Rally.Stroke Shot;
        public readonly bool Held;

        public ShotInput(bool serving, bool flat, bool top, bool drop, bool lob, bool slice, bool secondPlayer = false)
        {
            Held = flat || top || slice || (!serving && (drop || lob));
            Shot = serving && top && (secondPlayer ? lob : slice) ? Rally.Stroke.KickSlice :
                slice ? Rally.Stroke.Slice :
                top ? Rally.Stroke.Topspin :
                !serving && drop ? Rally.Stroke.Drop :
                !serving && lob ? Rally.Stroke.Lob : Rally.Stroke.Drive;
        }
    }
}
