using System.IO;
using UnityEngine;

namespace BreakPoint
{
    internal sealed class ProfessionalRig
    {
        readonly SkinnedMeshRenderer portrait;
        const int Markers = 18;
        readonly Transform root = new GameObject("Court Pro").transform;
        readonly Transform[] bones = new Transform[17];
        readonly Vector3[] samples = new Vector3[(MotionLibrary.FrameCount + 1) * Markers];
        readonly Vector3[] pose = new Vector3[Markers];
        readonly Vector3[] planted = new Vector3[2];

        public ProfessionalRig(Material template, bool opponent = false)
        {
            if (opponent)
            {
                root.name = "Far court";
                root.rotation = Quaternion.Euler(0, 180, 0);
            }
            if (opponent || !BlenderAthlete.Attach(root, bones, template))
                AthleteSkin.Attach(root, bones, template, opponent);
            else
                portrait = root.GetComponent<SkinnedMeshRenderer>();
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

        // Work in racket-hand space. Mirroring the root also mirrors the step.
        void BackhandFeet(GroundstrokeTurn turn)
        {
            float load = Mathf.Clamp01(turn.Weight + turn.StepIn) * turn.Recover;
            var front = new Vector3(.035f, .087f + .094f * turn.FrontLift, .295f);
            var back = new Vector3(-.35f, .087f + .108f * turn.RearLift,
                Mathf.Lerp(-.225f, front.z, turn.StepThrough));
            pose[9] = Vector3.Lerp(pose[9], front, turn.StepIn * turn.Recover);
            pose[6] = Vector3.Lerp(pose[6], back, load);
            float split = .21f * turn.Recover * (1-turn.Recover);
            pose[6].y += split;
            pose[9].y += split;
        }

        // Keep the stride animating under a held unit turn before the final plant.
        void RunningFeet(Player p)
        {
            float blend = p.Run * Mathf.InverseLerp(-.18f, -.53f, p.MotionTime);
            if (blend <= 0) return;
            var run = MotionLibrary.Run(p);
            int a = Mathf.FloorToInt(run.Frame);
            int b = Mathf.Min(a+1, MotionLibrary.FrameCount-1);
            for (int i = 6; i <= 9; i += 3)
            {
                var step = Vector3.Lerp(samples[(a+1)*Markers+i], samples[(b+1)*Markers+i], run.Frame-a);
                pose[i] = Vector3.Lerp(pose[i], step, blend);
            }
        }

        void Leg(int side, Vector3 shift, bool reset, GroundstrokeTurn turn)
        {
            int index = side < 0 ? 4 : 7;
            int slot = side < 0 ? 0 : 1;
            Vector3 ankle = pose[index + 2];
            Vector3 world = root.TransformPoint(ankle);
            if (reset || turn.Single || ankle.y > .105f || (world - planted[slot]).sqrMagnitude > .018f)
                planted[slot] = world;
            else
                ankle = root.InverseTransformPoint(planted[slot]);
            ankle.y = Mathf.Max(.085f, ankle.y);
            float pivot = side == turn.Side ? turn.Drive : turn.Load * .28f;
            ankle.y += .026f * pivot;
            Limb(index, pose[index] + shift, ankle, .44f, new Vector3(side * .32f, -.1f, 1));
            float yaw = side * 14 + turn.Pelvis * pivot;
            if (turn.Single)
            {
                yaw = side > 0 ? Mathf.Lerp(14, -27 + 32*turn.StepThrough, turn.StepIn * turn.Recover)
                    : Mathf.Lerp(-14, -57 + 46*turn.StepThrough, turn.Weight);
            }
            Place(index + 2, ankle, Quaternion.Euler(14 * pivot, yaw, 0));
        }

        // Intersect the shoulder reach sphere and the racket's sweet-spot
        // sphere. Choose the point that leads the strings with the hand.
        static Vector3 ExtendedGrip(Vector3 shoulder, Vector3 target)
        {
            const float arm = .646f, racket = .46f;
            Vector3 line = target - shoulder;
            float distance = Mathf.Clamp(line.magnitude, arm-racket, arm+racket);
            float along = (arm*arm + distance*distance - racket*racket) / (2*distance);
            float offset = Mathf.Sqrt(Mathf.Max(0, arm*arm - along*along));
            Vector3 lead = Vector3.ProjectOnPlane(new Vector3(.18f, .12f, 1), line).normalized;
            return shoulder + line.normalized * along + lead * offset;
        }

        void Strike(Player p, Vector3 shift, GroundstrokeTurn turn)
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
                if (turn.Single)
                {
                    grip = ExtendedGrip(shoulder, target);
                    aim = (target-grip).normalized;
                    float sweep = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.01f, .55f, p.MotionTime));
                    Vector3 high = new Vector3(.91f, .48f, .18f).normalized;
                    Vector3 drive = Vector3.Slerp((grip-shoulder).normalized, high, sweep);
                    if (p.MotionTime >= 0)
                    {
                        hand = Vector3.Lerp(hand, shoulder + drive * .646f, turn.Extension);
                        axis = Vector3.Slerp(axis, Vector3.Slerp(aim,
                            new Vector3(.64f,.76f,.11f).normalized, sweep), turn.Extension);
                        blend = 0;
                    }
                }
                hand = Vector3.Lerp(hand, grip, blend);
                axis = Vector3.Slerp(axis, aim, blend);
            }
            if (turn.Side != 0)
            {
                hand = shoulder + Vector3.ClampMagnitude(hand - shoulder, .665f);
                if (p.Motion == 2 && p.Backhand == 1 && !p.Slice)
                {
                    // Keep the second hand above the dominant one throughout the drive.
                    Vector3 support = hand + .082f * axis;
                    Vector3 left = pose[10] + shift;
                    Vector3 correction = left + Vector3.ClampMagnitude(support - left, .66f) - support;
                    hand += turn.Weight * correction;
                    pose[12] = Vector3.Lerp(pose[12], hand + .082f * axis - shift, turn.Weight);
                }
            }
            var elbowPlane = Quaternion.Euler(0, turn.Shoulders * .55f, 0);
            Limb(13, shoulder, hand, .325f, elbowPlane * new Vector3(.84f, -1, -.49f));
            Vector3 normal = Vector3.ProjectOnPlane(Vector3.forward, axis);
            if (normal.sqrMagnitude < .001f)
                normal = Vector3.ProjectOnPlane(Vector3.right, axis);
            var gripRotation = Quaternion.LookRotation(normal, axis);
            Place(15, hand, gripRotation);
            Place(16, hand, gripRotation);
        }

        // Rotate both sockets around the spine. The hand lags during the unwind,
        // then the contact solver brings the strings to the ball.
        void TurnBody(Player p, GroundstrokeTurn turn, Quaternion pelvis, Quaternion chest)
        {
            Vector3 previousShoulder = pose[13];
            pose[4] = pose[0] + pelvis * new Vector3(-.095f, 0, 0);
            pose[7] = pose[0] + pelvis * new Vector3(.095f, 0, 0);
            pose[10] = pose[1] + chest * new Vector3(-.205f, .25f, 0);
            pose[13] = pose[1] + chest * new Vector3(.205f, .25f, 0);
            float lag = Mathf.SmoothStep(0, 1, Mathf.Clamp01(-p.MotionTime * 4));
            var carried = (pose[13] - previousShoulder) * (.6f * lag);
            pose[15] += carried;
            pose[16] += carried;

            if (p.Motion == 1)
            {
                // Track with the free arm on takeback, then draw it in to clear the swing.
                Vector3 guide = pose[10] + new Vector3(.48f, -.055f, .31f);
                pose[12] = Vector3.Lerp(pose[12], guide, turn.Load);
                Vector3 tuck = pose[10] + chest * new Vector3(-.14f, -.25f, .31f);
                pose[12] = Vector3.Lerp(pose[12], tuck, turn.Drive);
            }
            else if (p.Backhand == 0 || p.Slice)
            {
                Vector3 guide = Vector3.Lerp(pose[15], pose[16], .36f);
                pose[12] = Vector3.Lerp(pose[12], guide, turn.Load);
                float finish = Mathf.SmoothStep(0, 1, Mathf.Clamp01(p.MotionTime * 3));
                Vector3 spread = pose[10] + new Vector3(-.44f, -.085f, -.32f);
                pose[12] = Vector3.Lerp(pose[12], spread, finish * turn.Weight);
            }
        }

        public void Show(Player p, Vector3 ball, bool setup)
        {
            root.position = new Vector3(p.X, 0, p.Z);
            root.localScale = new Vector3(p.Hand, 1, 1);
            Sample(p.Pose);
            if (portrait)
            {
                pose[3] -= new Vector3(0, .039f, .042f);
                pose[2] -= new Vector3(0, .021f, .022f);
                float cycle = Mathf.Repeat(Time.time + .32f * Mathf.Sin(.92f * Time.time), 4.2f);
                float close = Mathf.Clamp01(1 - Mathf.Abs(cycle - 2.6f) / .092f);
                portrait.SetBlendShapeWeight(0, 100 * Mathf.SmoothStep(0, 1, close));
                if (setup)
                {
                    Vector3 ready = new Vector3(-.32f, .305f, .13f).normalized;
                    pose[16] = pose[15] + .46f * ready;
                    pose[12] = pose[15] + .228f * ready + new Vector3(-.056f, .018f, .018f);
                }
            }
            Vector3 angles = pose[17] * Mathf.Rad2Deg;
            float load = p.Motion < 0 ? 0 : Mathf.Sin(p.MotionTime * Mathf.PI);
            Vector3 shift = new Vector3((p.Motion == 2 ? 1 : -1) * .046f * load,
                .005f * Mathf.Sin(Time.time * 2.7f), .052f * load);
            GroundstrokeTurn turn = GroundstrokeTurn.Sample(p);
            bool ground = turn.Side != 0;
            float hips = ground ? turn.Pelvis : -angles.x * .48f;
            var pelvis = Quaternion.Euler(0, hips, 0);
            var chest = Quaternion.Euler(angles.y, -angles.x, -angles.z);
            if (ground)
            {
                shift = new Vector3(turn.Side * (.085f * turn.Load - .045f * turn.Drive),
                    -.022f * turn.Load, .106f * turn.Drive - .05f * turn.Load);
                chest = Quaternion.Euler(angles.y, 0, -angles.z) * Quaternion.Euler(0, turn.Shoulders, 0);
                TurnBody(p, turn, pelvis, chest);
                if (turn.Single)
                {
                    BackhandFeet(turn);
                    float plant = turn.StepIn * turn.Recover;
                    shift.x = -.105f * plant;
                    shift.z = (.105f + .112f * turn.StepThrough) * plant;
                    shift.y += .21f * turn.Recover * (1-turn.Recover) - .035f * plant * (1-turn.StepThrough);
                }
                RunningFeet(p);
            }
            Place(0, pose[0] + shift, pelvis);
            Place(1, pose[1] + shift, chest);
            Vector3 gaze = root.InverseTransformPoint(ball) - pose[3];
            float yaw = setup ? 12f + 5 * Mathf.Sin(.72f * Time.time) : Mathf.Clamp(Mathf.Atan2(gaze.x, Mathf.Max(.2f, gaze.z)) * Mathf.Rad2Deg, -55, 55);
            float pitch = setup ? 2 + 1.7f * Mathf.Sin(Time.time * 1.38f) : Mathf.Clamp(-Mathf.Atan2(gaze.y, Mathf.Max(.5f, gaze.z)) * Mathf.Rad2Deg, -45, 28);
            var head = Quaternion.Euler(pitch, yaw, -angles.z * .36f);
            Place(2, pose[2] + shift, Quaternion.Slerp(chest, head, .6f));
            Place(3, pose[3] + shift, head);
            Leg(-1, shift, setup, turn);
            Leg(1, shift, setup, turn);
            Strike(p, shift, turn);
            Vector3 support = pose[10] + Vector3.ClampMagnitude(pose[12] - pose[10], .676f) + shift;
            var elbow = Quaternion.Euler(0, turn.Shoulders * .55f, 0) * new Vector3(-.84f, -1, -.49f);
            Limb(10, pose[10] + shift, support, .33f, elbow);
            Place(12, support, setup && portrait
                ? Quaternion.FromToRotation(Vector3.down, new Vector3(1, -.33f, -.21f))
                : bones[11].localRotation);

        }
    }
}
