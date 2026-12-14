namespace BreakPoint
{
    // Technique is a user choice, independent of the selected rating profile.
    public static class PlayingStyles
    {
        public static string Label(int index)
        {
            switch (index)
            {
                case 0:
                    return "High toss  /  One hand";
                case 1:
                    return "Kick  /  Topspin";
                case 2:
                    return "Compact  /  Whip";
                default:
                    throw new System.ArgumentOutOfRangeException("index");
            }
        }

        public static void Apply(Player player, int index)
        {
            if (index < 0 || index > 2)
                throw new System.ArgumentOutOfRangeException("index");
            player.Delivery = (index + 1) % 3;
            player.Forehand = index;
            player.Backhand = index == 0 ? 0 : 1;
            player.Footwork = index;
        }
    }
}
