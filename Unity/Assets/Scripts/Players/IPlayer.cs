namespace BreakPoint
{
    // Renderers can sample a player without writing into the live simulation.
    public interface IPlayer
    {
        string Name { get; }

        float X { get; }

        float Z { get; }

        PlayerPose Pose { get; }
    }

    public struct PlayerPose
    {
        public readonly float Frame, Weight, ContactX, ContactY;
        public PlayerPose(float frame, float weight, float contactX, float contactY)
        {
            Frame = frame;
            Weight = weight;
            ContactX = contactX;
            ContactY = contactY;
        }
    }
}
