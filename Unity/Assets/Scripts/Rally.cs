using System;

namespace BreakPoint
{
    // Metres and seconds. +Z points from the human baseline toward the CPU.
    // This assembly-free simulation is also exercised by tests/SimulationTest.cs.
    public sealed class Rally
    {
        public enum Phase
        {
            Ready,
            Toss,
            InPlay,
            Point,
            Finished
        }

        public enum Stroke
        {
            Drive,
            Slice,
            Lob,
            Drop,
            Topspin,
            KickSlice
        }

        public readonly Player[] Players;
        public readonly int[] Score = new int[2];
        public Phase State { get; private set; }
        public int Server { get; private set; }
        public int Receiver { get; private set; }
        public int Hits { get; private set; }

        public int Difficulty = 1, Surface, Target = 7;
        public bool Local;
        public int Best, LastWinner;
        public int[] Games = new int[2];
        public bool ShortSet;
        public bool Breaker
        {
            get
            {
                return ShortSet && Games[0] == 2 && Games[1] == 2;
            }
        }

        public bool Fault;
        public bool Over
        {
            get
            {
                return State == Phase.Finished;
            }
        }

        public string DisplayScore(int i)
        {
            if (!ShortSet || Breaker)
                return Score[i].ToString();
            int a = Score[i], b = Score[1 - i];
            return a >= 3 && b >= 3 ? (a > b ? "AD" : "40") : a == 0 ? "0" : a == 1 ? "15" : a == 2 ? "30" : "40";
        }

        public int PointServer { get; private set; }

        public const float Singles = 4.115f, Baseline = 11.885f, ServiceLine = 6.4f;
        const float PrintRadius = .014f;
        public float LandingX { get; private set; }
        public float LandingZ { get; private set; }
        public bool BallVisible { get { return loose || State == Phase.Toss || State == Phase.InPlay; } }
        bool loose;
        BallMotion ball;

        // A small contact patch approximates compression. Painted boundaries count as in.
        internal static bool InCourt(float x, float z, int receiver, bool serve, int side)
        {
            float direction = receiver == 1 ? 1 : -1;
            float along = direction*z;
            if (along < 0) return false;
            float dx = Math.Max(0, Math.Abs(x)-Singles);
            if (serve) dx = Math.Max(dx, direction*side*x-.026f);
            float dz = Math.Max(0, along-(serve ? ServiceLine : Baseline));
            return dx*dx + dz*dz <= PrintRadius*PrintRadius;
        }

        public float WindUp
        {
            get
            {
                return Players[Server].Delivery == 0 ? .408f : Players[Server].Delivery == 1 ? .715f : .552f;
            }
        }

        public float IdealRelease
        {
            get
            {
                return Players[Server].Delivery == 0 ? .76f : Players[Server].Delivery == 1 ? .64f : .71f;
            }
        }

        public int[] Aces = new int[2], Winners = new int[2];
        public float TargetX, TargetZ, LastSpeed;
        public int Bounce
        {
            get
            {
                return bounces;
            }
        }

        public float Toss
        {
            get
            {
                return Limit(Clock / WindUp, 0, 1);
            }
        }

        public float Timing
        {
            get
            {
                return tossQuality;
            }
        }

        public bool Released
        {
            get
            {
                return released;
            }
        }

        public bool IsServe
        {
            get
            {
                return service;
            }
        }

        public const float Radius = BallMotion.Radius;
        public Stroke LastStroke;
        public bool LateReturn { get; private set; }
        public bool RisingDrive { get; private set; }
        bool shortBall;
        float attackZ;
        public Stroke ServeChoice { get; private set; }
        public float TopRpm { get { return ball.Wx/BallMotion.Rpm; } }
        public float SideRpm { get { return ball.Wy/BallMotion.Rpm; } }
        public float RollRpm { get { return ball.Wz/BallMotion.Rpm; } }
        public bool Serving(int player)
        {
            return Server == player && (State == Phase.Ready || State == Phase.Toss);
        }

        static Stroke ServeType(Stroke shot)
        {
            return shot == Stroke.Lob || shot == Stroke.Drop ? Stroke.Drive : shot;
        }
        public float SecondX, SecondZ;
        public bool SecondPressed;
        public Stroke SecondShot;
        public float X { get { return ball.X; } private set { ball.X = value; } }
        public float Y { get { return ball.Y; } private set { ball.Y = value; } }
        public float Z { get { return ball.Z; } private set { ball.Z = value; } }
        public float Clock { get; private set; }

        public string Call = "";
        readonly Random contactError = new Random(7727);
        readonly Random random = new Random(391);
        int side, bounces;
        float expectedTime, expectedX, expectedY, expectedZ;
        float depth, reaction, aim, tossQuality, age, attack;
        public float VX { get { return ball.Vx; } }
        public float VY { get { return ball.Vy; } }
        public float VZ { get { return ball.Vz; } }

        public float Flight
        {
            get
            {
                return age;
            }
        }

        bool released, service, drop;
        public Rally(Player near, Player far)
        {
            Players = new[]
            {
                near,
                far
            };
            ResetPoint();
        }

        static float Limit(float value, float low, float high)
        {
            return Math.Max(low, Math.Min(high, value));
        }

        void Change(Phase phase)
        {
            State = phase;
            Clock = 0;
        }

        void ResetPoint()
        {
            int total = Score[0] + Score[1];
            Server = ShortSet && !Breaker ? (Games[0] + Games[1]) % 2 : ((total + 1) / 2) % 2;
            PointServer = Server;
            side = total % 2 == 0 ? 1 : -1;
            Hits = bounces = 0;
            LateReturn = RisingDrive = shortBall = false;
            service = false;
            LandingX = LandingZ = 0;
            ServeChoice = Stroke.Drive;
            Fault = false;
            Call = "";
            for (int i = 0; i < 2; i++)
            {
                Player p = Players[i];
                int s = i == 0 ? 1 : -1;
                p.X = s * side * (i == Server ? 1.16f : 2.1f);
                p.Z = -s * (i == Server ? 12.21f : 11.6f);
                p.Motion = -1;
                p.Run = 0;
                p.VelocityX = p.VelocityZ = p.HeldTime = 0;
                p.StrokeSide = 0;
                p.Preparation = 1;
                p.Stride = 0;
                p.Slice = p.Overhead = false;
                p.HitHeight = 1.05f;
                p.HitWidth = .8f;
                p.Fatigue = 0;
                p.LastAim = 0;
                p.Repeats = 0;
            }

            if (!loose) PrepareBall();
            released = false;
            tossQuality = .68f;
            Change(Phase.Ready);
        }

        void PrepareBall()
        {
            loose = false;
            bounces = 0;
            ball = new BallMotion { X = Players[Server].X, Z = Players[Server].Z, Y = 1.14f };
        }

        void Point(int winner)
        {
            loose = true;
            Score[winner]++;
            LastWinner = winner;
            if (Hits == 1 && winner == Server)
                Aces[winner]++;
            else if (!Fault)
                Winners[winner]++;
            bool regular = ShortSet && !Breaker;
            bool wonGame = Score[winner] >= (regular ? 4 : Target) && Score[winner] - Score[1 - winner] >= 2;
            bool done = wonGame;
            string result = " wins the point";
            if (ShortSet && wonGame)
            {
                Games[winner]++;
                // Keep the final point totals visible when the match ends.
                done = Games[winner] >= 3;
                if (!done)
                {
                    Score[0] = Score[1] = 0;
                    result = " wins the game";
                }
            }

            Call = (Fault ? "OUT    /    " : "") + Players[winner].Name + (done ? " wins the match" : result);
            Change(done ? Phase.Finished : Phase.Point);
        }

        // Missing the ideal strike zone costs control before it costs the point.
        // The ball remains live only while the racket can physically reach it.
        static float Rushed(Player player, bool jammed)
        {
            float timing = Limit((.32f - player.HeldTime)/.235f, 0, 1);
            float behind = Limit((.18f - player.HitDepth)/.65f, 0, 1);
            float stretch = Limit((player.HitWidth - 1.16f)/.36f, 0, 1);
            float loss = Math.Max(timing, Math.Max(behind, stretch));
            return jammed ? 1 : loss*loss*(3-2*loss);
        }

        void Hit(int i, float steer, Stroke stroke, bool serve)
        {
            int dir = i == 0 ? 1 : -1;
            Player p = Players[i];
            bool returningServe = !serve && service;
            bool jammed = !serve && (X-p.X)*dir*p.Hand*p.StrokeSide < -.12f;
            if (jammed) p.StrokeSide = -p.StrokeSide;
            p.Motion = serve ? 0 : p.StrokeSide > 0 ? 1 : 2;
            p.Slice = stroke == Stroke.Slice || stroke == Stroke.Drop;
            p.Overhead = !serve && !service && bounces == 0 && Y > 1.89f;
            p.HitHeight = Y;
            p.HitWidth = Math.Abs(X - p.X);
            p.HitDepth = (Z - p.Z) * dir;
            float loss = serve ? 0 : Rushed(p, jammed);
            LateReturn = loss > .42f;
            RisingDrive = shortBall && bounces == 1 && VY > 0 && Y >= .68f &&
                stroke == Stroke.Drive && loss < .2f && p.Preparation >= .8f;
            p.MotionTime = 0;
            p.StrokeSide = 0;
            p.HeldTime = 0;
            service = serve;
            if (serve)
            {
                Y = 2.64f;
                X = p.X + dir * p.Hand * .17f;
                Z = p.Z + dir * .255f;
            }

            float quality = i == 0 || Local ? tossQuality : .65f + Difficulty * .092f;
            LastStroke = stroke;
            ShotPhysics contact = ShotPhysics.Select(stroke, serve);
            if (!serve)
            {
                bool same = Math.Abs(p.LastAim - steer) < .27f;
                p.Repeats = same ? p.Repeats + 1 : 0;
                p.LastAim = steer;
            }

            float target = serve ? -dir * side * 2.1f + steer * 1.65f : steer * (3.32f + (p.Control - 80) * .025f);
            drop = stroke == Stroke.Drop;
            depth = dir * (serve ? 5.8f : drop ? 2.9f : stroke == Stroke.Slice ? 8.1f : 10.24f);
            float speed = serve ? 21 + .228f * (p.Serve - 80) + quality * 4 : 16.2f + .19f * (p.Power - 80) + (Math.Abs(p.Z) < 7 ? (p.Net - 80) * .16f : 2.1f);
            speed *= contact.Pace;
            if (!serve && !p.Overhead && (stroke == Stroke.Drive || stroke == Stroke.Topspin))
                speed *= .79f + .21f * p.Preparation;
            if (!serve && p.Motion == 1 && p.Forehand == 0)
                speed *= 1.048f;
            if (p.Overhead)
                speed *= 1.175f;
            if (p.Motion == 2 && p.Backhand == 1)
                target *= .974f;
            // An early release with a full-width aim can miss the service box.
            if (serve && (i == 0 || Local))
                target += steer * Math.Max(0, .75f-quality) * 1.6f;
            bool ai = i == 1 && !Local;
            attack = ai && !serve ? Limit((2.3f - Math.Abs(X)) * .39f + Players[0].Repeats * .14f, 0, 1) : 0;
            if (ai && !serve)
            {
                speed *= 1 + (Difficulty - .9f) * .064f + attack * .097f * Difficulty;
                if (stroke == Stroke.Drive)
                    target = Limit(target * (1.015f + .034f * Difficulty), -4.01f, 4.01f);
            }

            if (!serve && ai && Math.Abs(target) > 3.1f)
            {
                // Lower-rated opponents miss the sideline more often under pressure.
                float dispersion = (.9f - .19f * Difficulty) + .012f * (97 - p.Control) + .27f * p.Fatigue;
                target *= Difficulty == 3 ? .948f : Difficulty == 2 ? .97f : Difficulty == 1 ? .99f : 1;
                target += (float)(random.NextDouble() - .5) * dispersion * 1.48f;
            }

            // Use a crosscourt safety margin against pace, especially on the stretch.
            if (ai && returningServe)
            {
                float margin = Limit(3.1f - Math.Max(0, p.HitWidth-.8f), 2.45f, 3.1f);
                target = Limit(target, -margin, margin);
            }
            if (!serve)
                speed *= 1 - p.Fatigue * .112f;
            if (!serve)
            {
                // Contact far from the sweet spot and tired legs increase angular error.
                float stretch = Limit((p.HitWidth - .75f) / .58f, 0, 1);
                float uncertainty = .075f + .59f * stretch + p.Fatigue * .47f + (100-p.Control)*.003f;
                target += (float)(contactError.NextDouble()*2-1)*uncertainty;
                depth += (float)(contactError.NextDouble()*2-1)*uncertainty*1.8f;
            }
            if (RisingDrive) speed *= 1.19f;
            // A late block redirects incoming pace with little spin or directional control.
            // Vary the initial impulse only. The same flight and bounce solver still applies.
            if (loss > 0)
            {
                target += (X*.17f - target) * (.83f * loss);
                // Higher contact and incoming pace carry a block deeper. A stretch
                // or a ball already behind the hip leaves it closer to the net.
                float carry = 5.55f + .045f*(Math.Abs(VZ)-12) + .42f*(Y-.85f)
                    - .58f*Math.Max(0, p.HitWidth-.82f) + .46f*Math.Min(0, p.HitDepth);
                depth += (dir*Limit(carry, 4.65f, 6.5f) - depth)*loss;
            }
            TargetX = target;
            TargetZ = depth;
            float duration = Math.Max(.32f, Math.Abs(depth - Z) / speed);
            // Serve speed is the launch speed. Ground strokes keep the assisted timing window.
            if (serve) duration *= .79f;
            else if (stroke == Stroke.Drive || stroke == Stroke.Topspin) duration *= .93f;
            float clearance = RisingDrive ? 1.12f : contact.NetHeight;
            if (loss > 0)
            {
                duration += (1.56f + .07f*(Y-.85f) - duration)*loss;
                clearance += (2.24f-clearance)*loss;
            }
            float spin = contact.Top + (360-contact.Top)*loss;
            ball.Launch(target, depth, duration, clearance, dir*spin, -p.Hand*contact.Side*(1-loss));
            LastSpeed = (float)Math.Sqrt(VX*VX + VY*VY + VZ*VZ) * 3.6f;
            age = 0;
            bounces = 0;
            Receiver = 1 - i;
            PredictReturn();
            Hits++;
            Best = Math.Max(Best, Hits);
            reaction = .338f - Difficulty * .074f + (float)random.NextDouble() * .197f;
            if (shortBall) reaction = Math.Min(reaction, .23f);
            if (serve) reaction = .17f - .015f*Difficulty + .05f*(float)random.NextDouble();
            if (i == 0 && !serve && p.Repeats > 0)
                reaction -= Math.Min(.14f, p.Repeats * .042f);
            if (i == 0 && !serve && Math.Abs(steer) < .25f)
                reaction *= .44f;
            float targetSide = Players[0].X > 0 ? -1 : 1;
            if (Math.Abs(Players[0].X) < .36f)
                targetSide = random.Next(2) == 0 ? -1 : 1;
            aim = (float)(random.NextDouble() < .43 + .136 * Difficulty ? targetSide : random.NextDouble() * 2 - 1);
            Change(Phase.InPlay);
        }

        float ReturnDepth()
        {
            int dir = Receiver == 0 ? 1 : -1;
            var p = Players[Receiver];
            if (shortBall) return attackZ;
            if (!service && Math.Abs(p.Z) < 6.2f && Math.Abs(depth) > 7) return p.Z;
            return -dir * Math.Min(12.75f, Math.Abs(depth) + (drop ? 1.2f : service ? 4.9f : 1.7f));
        }

        // Run once per strike on a copy so the unit turn can start before the bounce.
        void PredictReturn()
        {
            shortBall = false;
            var path = ball;
            int dir = Receiver == 0 ? 1 : -1;
            float intercept = ReturnDepth() + dir * .46f;
            const float tick = 1f/120;
            int contacts = 0;
            float peak = 0;
            for (int i = 1; i <= 480; i++)
            {
                float x, z;
                if (contacts == 0) peak = Math.Max(peak, path.Y);
                if (path.Advance(tick, Surface, out x, out z))
                {
                    contacts++;
                    // Read the actual bounce of a slow, high, short ball. Plan the
                    // strike roughly a quarter second up the rising side of the bounce.
                    if (contacts == 1 && !service && Math.Abs(z) < 8.25f && peak > 2.05f &&
                        Math.Abs(path.Vz) < 10.5f && path.Vy > 3.8f)
                    {
                        shortBall = true;
                        float rise = Math.Min(.265f, path.Vy * .04f);
                        intercept = z + path.Vz * rise;
                        attackZ = intercept - dir*.48f;
                    }
                }
                expectedTime = tick*i;
                if (dir*(path.Z-intercept) <= 0 || contacts == 2 || path.Rolling) break;
            }
            expectedX = path.X;
            expectedY = path.Y;
            expectedZ = path.Z;
        }

        // A press commits the player to a side. The load can start early and
        // wait for the ball. A rushed swing gets a shorter, less powerful turn.
        void PrepareStroke(Player p, int dir, bool slice, float dt)
        {
            float seconds = expectedTime - age;
            if (p.HeldTime == 0)
            {
                float lateral = expectedX - p.X - p.VelocityX * Math.Min(.14f, Math.Max(0, seconds));
                p.StrokeSide = lateral * dir * p.Hand >= 0 ? 1 : -1;
                p.Preparation = Limit(seconds / .44f, .18f, 1);
            }
            p.HeldTime += dt;
            float duration = Limit(seconds + p.HeldTime, .13f, .56f);
            float load = Limit(p.HeldTime / (.49f*duration), 0, 1);
            float unwind = Limit(1 - seconds / (.51f*duration), 0, 1);
            float approach = Limit(1 - seconds/.085f, 0, 1);
            p.Motion = p.StrokeSide == 1 ? 1 : 2;
            p.Slice = slice;
            p.HitHeight = expectedY + (Y-expectedY)*approach;
            p.Overhead = !service && bounces == 0 && p.HitHeight > 1.89f && Math.Abs(expectedZ) < Math.Abs(depth);
            p.HitWidth = Math.Abs(expectedX + (X-expectedX)*approach - p.X);
            p.HitDepth = .46f;
            p.MotionTime = -1 + .49f*load + .51f*unwind*load;
        }

        static void CancelStroke(Player p, float dt)
        {
            if (p.StrokeSide == 0) return;
            p.HeldTime = 0;
            p.MotionTime -= dt / .16f;
            if (p.MotionTime > -1) return;
            p.Motion = -1;
            p.StrokeSide = 0;
        }

        void AdvanceBall(float dt)
        {
            age += dt;
            float px, pz;
            float oldX = X, oldY = Y, oldZ = Z;
            if (ball.Advance(dt, Surface, out px, out pz))
            {
                bounces++;
                if (!loose && bounces == 1)
                {
                    LandingX = px;
                    LandingZ = pz;
                    if (!InCourt(px, pz, Receiver, service, side))
                    {
                        Fault = true;
                        Point(Receiver);
                    }
                }
                else if (!loose) Point(1-Receiver);
            }
            bool net = ball.HitNet(oldX, oldY, oldZ);
            if ((ball.HitFence() || ball.Rolling || net) && !loose)
            {
                Fault = bounces == 0;
                Point(Fault ? Receiver : 1-Receiver);
            }
        }

        static void Move(Player p, float dx, float dz, float dt, float factor)
        {
            float distance = (float)Math.Sqrt(dx * dx + dz * dz);
            // Bound acceleration in the court plane, including direction changes.
            // Brake into a target with a stopping distance of v² / (2a).
            const float accel = 19f;
            float topSpeed = (5.4f + .102f * (p.Speed - 75)) * factor;
            float speed = Math.Min(topSpeed, Math.Min(distance * 12,
                (float)Math.Sqrt(2 * accel * distance)));
            float scale = speed / Math.Max(.0001f, distance);
            float ax = dx*scale - p.VelocityX, az = dz*scale - p.VelocityZ;
            float change = Math.Min(1, accel * dt / Math.Max(.0001f, (float)Math.Sqrt(ax*ax + az*az)));
            p.VelocityX += ax * change;
            p.VelocityZ += az * change;
            float x = p.X, z = p.Z;
            p.X = Limit(x + dt*p.VelocityX, -6.65f, 6.65f);
            p.Z = Math.Sign(z) * Limit(Math.Abs(z + dt*p.VelocityZ), 1.4f, 13.4f);
            p.VelocityX = (p.X-x)/dt;
            p.VelocityZ = (p.Z-z)/dt;
            float advance = (float)Math.Sqrt((p.X-x)*(p.X-x) + (p.Z-z)*(p.Z-z));
            p.Run = Limit(advance / (5 * dt), 0, 1);
            p.Fatigue = Limit(p.Fatigue + advance * .018f - dt * .025f, 0, 1);
            p.Stride = (p.Stride + advance * (p.Footwork == 2 ? .46f : p.Footwork == 1 ? .32f : .39f)) % 1;
        }

        // Each player's left/right keys refer to screen space at either end of the court.
        public const float PlantTime = .30f;
        void PositionServer(float axis, float dt, float strength)
        {
            var p = Players[Server];
            int half = (Server == 0 ? 1 : -1) * side;
            float previous = p.X;
            float next = previous + Limit(axis, -1, 1) * 2.8f * dt * strength;
            p.X = half * Limit(half * next, .38f, Singles - .38f);
            float step = Math.Abs(p.X - previous);
            p.Stride = (p.Stride + step * .84f) % 1;
            p.Run = Math.Min(1, step/(dt*2.8f));
            if (!loose) X = p.X;
        }

        public void Step(float dt, float horizontal, float forward, bool pressing, Stroke shot)
        {
            if (dt <= 0)
                return;
            Clock += dt;
            if (loose) AdvanceBall(dt);
            if (State == Phase.Finished) return;
            for (int i = 0; i < 2; i++)
            {
                var p = Players[i];
                if (p.StrokeSide != 0)
                {
                    if (State != Phase.InPlay) CancelStroke(p, dt);
                    continue;
                }
                if (p.Motion >= 0)
                {
                    p.MotionTime += dt / (p.Motion == 2 && p.Backhand == 0 && !p.Slice && !p.Overhead ? .72f : .53f);
                    if (p.MotionTime > 1)
                        p.Motion = -1;
                }
            }

            if (State == Phase.Point)
            {
                if (Clock > 2.1f)
                    ResetPoint();
                return;
            }

            if (State == Phase.Ready)
            {
                if (Server == 0 || Local) PositionServer(Server == 0 ? horizontal : SecondX, dt, 1);
                if (Server == 1 ? (Local ? SecondPressed : Clock > .85f) : pressing)
                {
                    ServeChoice = Server == 0 ? ServeType(shot) : Local ? ServeType(SecondShot) :
                        Players[1].Delivery == 2 ? Stroke.Topspin : random.Next(4) == 0 ? Stroke.Slice : Stroke.Drive;
                    PrepareBall();
                    Change(Phase.Toss);
                }
                return;
            }

            if (State == Phase.Toss)
            {
                var p = Players[Server];
                float u = Toss;
                if (Server == 0 || Local)
                    PositionServer(Server == 0 ? horizontal : SecondX, dt, Math.Max(0, 1-u/PlantTime));
                if (Server == 0 && !Local)
                {
                    // Shade toward the wide angle opened by the server's stance.
                    var receiver = Players[1];
                    float readyX = -side * (2.385f + .105f * Math.Abs(p.X));
                    Move(receiver, readyX - receiver.X, 11.54f - receiver.Z, dt, .62f);
                }
                p.Motion = 0;
                p.MotionTime = u - 1;
                Y = 1.1f + 1.54f * u + (float)Math.Sin(Math.PI * u) * (p.Delivery == 0 ? .58f : p.Delivery == 1 ? 1.08f : .81f);
                Z = p.Z + (Server == 0 ? 1 : -1)*.255f*u;
                X = p.X + (Server == 0 ? 1 : -1) * p.Hand * (-.24f + .41f * u);
                bool held = Server == 1 ? SecondPressed : pressing;
                // A two-key serve can be entered across frames. Keep it latched through release.
                bool canMix = ServeChoice == Stroke.Topspin || (Server == 0 && ServeChoice == Stroke.Slice);
                if (!released && held && canMix &&
                    (Server == 0 ? shot : SecondShot) == Stroke.KickSlice)
                    ServeChoice = Stroke.KickSlice;
                if (!held && !released)
                {
                    released = true;
                    tossQuality = Limit(1 - Math.Abs(u - IdealRelease), .4f, 1);
                }

                if (u >= 1)
                    Hit(Server, Server == 0 ? horizontal : Local ? SecondX : 0, ServeChoice, true);
                return;
            }

            AdvanceBall(dt);
            if (State != Phase.InPlay) return;

            for (int i = 0; i < 2; i++)
            {
                Player p = Players[i];
                int dir = i == 0 ? 1 : -1;
                bool human = i == 0 || Local;
                bool held = i == 0 ? pressing : SecondPressed;
                bool assist = Receiver == i && (human ? held : age >= reaction);
                if (!InCourt(TargetX, TargetZ, Receiver, service, side) && bounces == 0 && Math.Abs(p.Z) > Math.Abs(depth) - .5f)
                    assist = false;
                if (assist)
                {
                    // Better opponents use the free-running window before committing.
                    if (!human && shortBall && expectedTime-age > .68f && p.StrokeSide == 0)
                    {
                        Move(p, expectedX-p.X, attackZ-p.Z, dt, .99f + .05f*Difficulty);
                        continue;
                    }
                    if (!human && !shortBall && !service && expectedTime-age > .64f - .045f * Difficulty &&
                        Math.Abs(expectedX-p.X) > 1.6f && p.StrokeSide == 0)
                    {
                        Move(p, expectedX-p.X, ReturnDepth()-p.Z, dt, .79f + .115f * Difficulty);
                        continue;
                    }
                    Stroke requested = i == 0 ? shot : SecondShot;
                    PrepareStroke(p, dir, human && (requested == Stroke.Slice || requested == Stroke.Drop), dt);
                    float spacing = p.Motion == 2 && p.Backhand == 0 ? .86f : .75f;
                    float x = expectedX - dir * p.Hand * p.StrokeSide * spacing;
                    float run = human ? 1.14f : service ? .97f + Difficulty * .069f : .72f + Difficulty * .14f;
                    float slow = Limit(p.HeldTime / .48f, 0, 1);
                    float footwork = 1 - (human ? .63f : .39f) * slow*slow*(3 - 2*slow);
                    float energy = Limit(1 - Hits * .022f - p.Fatigue * .27f, .49f, 1);
                    Move(p, x - p.X, ReturnDepth() - p.Z, dt, run * footwork * energy);
                }
                else
                {
                    CancelStroke(p, dt);
                    // Hold the return position during the split step. Recovering to
                    // the centre here used to take the receiver away from the serve.
                    if (!human && Receiver == i && service)
                    {
                        Move(p, 0, 0, dt, 0);
                        continue;
                    }
                    if (!human || held)
                        Move(p, -p.X, -dir * 10.7f - p.Z, dt, p.Footwork == 2 ? .59f : .47f);
                    else
                        Move(p, (i == 0 ? horizontal : SecondX) * 6, (i == 0 ? forward : SecondZ) * 6, dt, 1.14f);
                    continue;
                }
                float before = (Z - p.Z) * dir;
                if ((service || (shortBall && !human)) && bounces == 0)
                    continue;
                float front = p.Motion == 2 && p.Backhand == 0 && !p.Slice && !p.Overhead ? .62f : .47f;
                if (before < -.77f || before > front || Y < .25f || Y > 2.56f)
                    continue;
                float reach = (human ? 1.36f : 1.07f + Difficulty * .055f) + (p.Footwork == 1 ? .072f : 0) + (p.Backhand == 0 && p.Motion == 2 ? .098f : 0);
                // A late reach can still block the ball. Limit combined lateral
                // and rearward reach so impossible saves stay impossible.
                if (human) reach += .11f;
                float behind = Math.Min(0, before);
                if ((X-p.X)*(X-p.X) + behind*behind > reach*reach)
                    continue;
                if (!human && !service && !shortBall && Math.Abs(X - p.X) > .95f && random.NextDouble() < .13 - Difficulty * .041)
                {
                    reaction = 100;
                    continue;
                }

                if (!human && shortBall)
                {
                    float openCourt = Players[0].X > 0 ? -1 : 1;
                    Hit(i, openCourt * .81f, Stroke.Drive, false);
                    break;
                }
                Stroke choice = service ? (Difficulty >= 2 ? Stroke.Drive : Stroke.Topspin) : Players[0].Z > -6 && random.NextDouble() < .72 ? Stroke.Lob : random.NextDouble() < .095 + .026 * Difficulty ? Stroke.Drop : random.NextDouble() < .19 ? Stroke.Slice : random.Next(4) == 0 ? Stroke.Topspin : Stroke.Drive;
                Hit(i, i == 0 ? horizontal : Local ? SecondX : aim, i == 0 ? shot : Local ? SecondShot : choice, false);
                break;
            }
        }
    }
}
