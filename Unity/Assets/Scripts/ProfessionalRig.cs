using System.IO;
using UnityEngine;

namespace BreakPoint
{
    internal sealed class ProfessionalRig
    {
        const int Markers = 18;
        readonly Transform root = new GameObject("Court Pro").transform;
        readonly Transform[] bones = new Transform[17];
        readonly Vector3[] samples = new Vector3[(MotionLibrary.FrameCount + 1) * Markers];
        readonly Vector3[] pose = new Vector3[Markers];
        readonly Vector3[] planted = new Vector3[2];

        public ProfessionalRig(Material template)
        {
            AthleteSkin.Attach(root, bones, template);
            using var data = new BinaryReader(new MemoryStream(Resources.Load<TextAsset>("JointClips").bytes));
            for (int i = 0; i < samples.Length; ++i)
                samples[i] = new Vector3(data.ReadSingle(), data.ReadSingle(), data.ReadSingle());
        }

        void Sample(PlayerPose motion)
        {
            int a = Mathf.FloorToInt(motion.Frame);
            int b = Mathf.Min(a + 1, MotionLibrary.FrameCount - 1);
            for (int i = 0; i < Markers; ++i)
            {
                Vector3 point = Vector3.Lerp(samples[(a + 1) * Markers + i],
                    samples[(b + 1) * Markers + i], motion.Frame - a);
                pose[i] = Vector3.Lerp(samples[i], point, motion.Weight);
            }
        }

        void Place(int index, Vector3 point, Quaternion rotation)
        {
            bones[index].SetLocalPositionAndRotation(point, rotation);
        }

        void Segment(int index, Vector3 start, Vector3 end, float length)
        {
            Vector3 axis = end - start;
            Place(index, start, Quaternion.FromToRotation(Vector3.down, axis));
            bones[index].localScale = new Vector3(1, axis.magnitude / length, 1);
        }

        // Solve two equal-length links in the original bend plane.
        void Limb(int index, Vector3 start, Vector3 end, float length, Vector3 pole)
        {
            Vector3 axis = end - start;
            Vector3 direction = Vector3.ProjectOnPlane(pole, axis).normalized;
            float height = Mathf.Sqrt(Mathf.Max(0, length * length - axis.sqrMagnitude * .25f));
            Vector3 middle = (start + end) * .5f + direction * height;
            Segment(index, start, middle, length);
            Segment(index + 1, middle, end, length);
        }

        void Leg(int side, Vector3 shift, bool reset)
        {
            int index = side < 0 ? 4 : 7;
            int slot = side < 0 ? 0 : 1;
            Vector3 ankle = pose[index + 2];
            Vector3 world = root.TransformPoint(ankle);
            if (reset || ankle.y > .105f || (world - planted[slot]).sqrMagnitude > .018f)
                planted[slot] = world;
            else
                ankle = root.InverseTransformPoint(planted[slot]);
            ankle.y = Mathf.Max(.085f, ankle.y);
            Limb(index, pose[index] + shift, ankle, .44f, new Vector3(side * .32f, -.1f, 1));
            Place(index + 2, ankle, Quaternion.Euler(0, side * 14, 0));
        }

        void Strike(Player p, Vector3 shift)
        {
            Vector3 shoulder = pose[13] + shift;
            Vector3 hand = pose[15] + shift;
            Vector3 axis = (pose[16] - pose[15]).normalized;
            if (p.Motion >= 0)
            {
                float blend = Mathf.SmoothStep(1, 0, Mathf.Abs(p.MotionTime) * 3);
                Vector3 target = p.Motion == 0 ? new Vector3(.17f, 2.64f, .255f) :
                    new Vector3(p.HitWidth * (p.Motion == 1 ? 1 : -1), p.HitHeight, p.HitDepth);
                Vector3 reach = target - shoulder;
                // Turn the racket toward distant contacts before extending the arm.
                float extension = Mathf.InverseLerp(.63f, 1.09f, reach.magnitude);
                Vector3 aim = Vector3.Slerp(axis, reach.normalized, extension);
                Vector3 grip = shoulder + Vector3.ClampMagnitude(reach - aim * .46f, .669f);
                hand = Vector3.Lerp(hand, grip, blend);
                axis = Vector3.Slerp(axis, aim, blend);
            }
            Limb(13, shoulder, hand, .325f, new Vector3(.84f, -1, -.49f));
            Vector3 normal = Vector3.ProjectOnPlane(Vector3.forward, axis);
            if (normal.sqrMagnitude < .001f)
                normal = Vector3.ProjectOnPlane(Vector3.right, axis);
            var gripRotation = Quaternion.LookRotation(normal, axis);
            Place(15, hand, gripRotation);
            Place(16, hand, gripRotation);
        }

        public void Show(Player p, Vector3 ball, bool setup)
        {
            root.position = new Vector3(p.X, 0, p.Z);
            root.localScale = new Vector3(p.Hand, 1, 1);
            Sample(p.Pose);
            Vector3 angles = pose[17] * Mathf.Rad2Deg;
            float load = p.Motion < 0 ? 0 : Mathf.Sin(p.MotionTime * Mathf.PI);
            Vector3 shift = new Vector3((p.Motion == 2 ? 1 : -1) * .046f * load,
                .005f * Mathf.Sin(Time.time * 2.7f), .052f * load);
            Place(0, pose[0] + shift, Quaternion.Euler(0, -angles.x * .48f, 0));
            var chest = Quaternion.Euler(angles.y, -angles.x, -angles.z);
            Place(1, pose[1] + shift, chest);
            Vector3 gaze = root.InverseTransformPoint(ball) - pose[3];
            float yaw = setup ? 9 : Mathf.Clamp(Mathf.Atan2(gaze.x, Mathf.Max(.2f, gaze.z)) * Mathf.Rad2Deg, -55, 55);
            float pitch = setup ? -3 : Mathf.Clamp(-Mathf.Atan2(gaze.y, Mathf.Max(.5f, gaze.z)) * Mathf.Rad2Deg, -45, 28);
            var head = Quaternion.Euler(pitch, yaw, -angles.z * .36f);
            Place(2, pose[2] + shift, Quaternion.Slerp(chest, head, .6f));
            Place(3, pose[3] + shift, head);
            Leg(-1, shift, setup);
            Leg(1, shift, setup);
            Limb(10, pose[10] + shift, pose[12] + shift, .33f, new Vector3(-.84f, -1, -.49f));
            Place(12, pose[12] + shift, bones[11].localRotation);
            Strike(p, shift);
        }
    }
}
