using System;

namespace BreakPoint
{
    // SI units. Spin is the angular velocity vector in rad/s; X is forward roll toward +Z.
    internal struct BallMotion
    {
        internal const float Gravity = 9.81f, Mass = .0577f, Radius = .0335f;
        internal const float Rpm = (float)Math.PI / 30;
        const float Air = 1.21f * (float)Math.PI * Radius * Radius / (2 * Mass);
        const float Drag = .507f;
        public float X, Y, Z, Vx, Vy, Vz, Wx, Wy, Wz;
        public bool Rolling;

        static float Length(float x, float y, float z)
        {
            return (float)Math.Sqrt(x*x + y*y + z*z);
        }

        void Acceleration(float x, float y, float z, out float ax, out float ay, out float az)
        {
            float speed = Length(x, y, z);
            float cx = Wy*z - Wz*y, cy = Wz*x - Wx*z, cz = Wx*y - Wy*x;
            // Saturating lift fit from the spin parameter R * perpendicular spin / speed.
            float spin = Radius * Length(cx, cy, cz) / Math.Max(.01f, speed * speed);
            float lift = Air * Radius * .78f / (1 + 1.65f * spin);
            float drag = Air * Drag * speed;
            ax = -drag*x + lift*cx;
            ay = -Gravity - drag*y + lift*cy;
            az = -drag*z + lift*cz;
        }

        // Midpoint integration, shared by the launch predictor and the live simulation.
        internal void Fly(float dt)
        {
            float ax, ay, az;
            Acceleration(Vx, Vy, Vz, out ax, out ay, out az);
            float x = Vx + .5f*dt*ax, y = Vy + .5f*dt*ay, z = Vz + .5f*dt*az;
            Acceleration(x, y, z, out ax, out ay, out az);
            X += dt*x; Y += dt*y; Z += dt*z;
            Vx += dt*ax; Vy += dt*ay; Vz += dt*az;
            float decay = 1 - .095f*dt;
            Wx *= decay; Wy *= decay; Wz *= decay;
        }

        // Estimate a racket impulse once. After launch there is no steering or forced landing.
        internal void Launch(float x, float z, float seconds, float clearance, float top, float side)
        {
            Rolling = false;
            Wx = top*Rpm; Wy = side*Rpm; Wz = 0;
            float dx = x-X, dz = z-Z;
            float distance = Length(dx, 0, dz);
            float k = Air*Drag*distance;
            float compensation = (float)(Math.Exp(k)-1)/Math.Max(.001f,k);
            for (int attempt = 0; attempt < 4; attempt++)
            {
                Vx = dx * compensation / seconds;
                Vz = dz * compensation / seconds;
                Vy = (Radius-Y)/seconds + .5f*Gravity*seconds;
                float net = 0;
                const int steps = 48;
                for (int pass = 0; pass < 6; pass++)
                {
                    BallMotion test = this;
                    for (int j = 0; j < steps; ++j)
                    {
                        float before = test.Z, height = test.Y;
                        test.Fly(seconds/steps);
                        if (before * test.Z <= 0 && before != test.Z)
                            net = height + (test.Y-height)*before/(before-test.Z);
                    }
                    Vx += (x-test.X)*compensation/seconds;
                    Vy += (Radius-test.Y)*compensation/seconds;
                    Vz += (z-test.Z)*compensation/seconds;
                }
                if (net >= clearance-.012f || seconds > 2.3f) break;
                seconds *= Math.Min(1.42f,1.02f + (clearance-net)*.45f);
            }
        }

        // Thin shell inertia, with a Coulomb limit on tangential impulse.
        void Bounce(int surface)
        {
            float incoming = Math.Max(0,-Vy);
            float restitution = surface == 1 ? .825f : surface == 2 ? .665f : .778f;
            restitution -= Math.Min(.21f, Math.Max(0,incoming-7)*.018f);
            float slipX = Vx + Wz*Radius, slipZ = Vz - Wx*Radius;
            float slip = Length(slipX,0,slipZ);
            float friction = surface == 1 ? .82f : surface == 2 ? .42f : .61f;
            float impulse = Math.Min(.4f, friction*(1+restitution)*incoming/Math.Max(.001f,slip));
            float fx = -slipX*impulse, fz = -slipZ*impulse;
            Vx += fx; Vz += fz;
            Wx -= 1.5f*fz/Radius; Wz += 1.5f*fx/Radius;
            Wy *= .7f;
            Vy = restitution*incoming;
            Rolling = Vy < .53f;
            if (Rolling) Vy = 0;
        }

        // Return the centre at the instant of impact, independent of the end-of-tick position.
        internal bool Advance(float dt, int surface, out float px, out float pz)
        {
            px = pz = 0;
            if (Rolling)
            {
                float speed = Length(Vx,0,Vz);
                float resistance = surface == 1 ? 1.7f : surface == 2 ? 2.2f : 1.15f;
                float ratio = Math.Max(0,1-dt*resistance/Math.Max(.001f,speed));
                Vx *= ratio; Vz *= ratio;
                X += Vx*dt; Z += Vz*dt;
                Wx = Vz/Radius; Wz = -Vx/Radius; Wy *= 1 - 3*dt;
                return false;
            }
            BallMotion previous = this;
            Fly(dt);
            if (Y > Radius || Vy >= 0) return false;
            // Refine the crossing within the tick, then use the remainder for the rebound.
            float lo = 0, hi = dt;
            for (int j = 0; j < 12; j++)
            {
                float mid = (lo+hi)*.5f;
                this = previous;
                Fly(mid);
                if (Y > Radius) lo = mid;
                else hi = mid;
            }
            this = previous;
            Fly(hi);
            Y = Radius;
            px = X; pz = Z;
            Bounce(surface);
            if (!Rolling) Fly(dt-hi);
            return true;
        }

        // A loose ball can come back off a board and reach the net from either side.
        internal bool HitNet(float oldX, float oldY, float oldZ)
        {
            if (oldZ*Z > 0 || oldZ == Z) return false;
            float t = oldZ/(oldZ-Z);
            float x = oldX + (X-oldX)*t;
            float height = oldY + (Y-oldY)*t;
            float tape = .914f + .155f*x*x/40.83f;
            if (Math.Abs(x) > 6.38f || height > tape + Radius) return false;
            Z = (oldZ > 0 ? 1 : -1)*(Radius+.008f);
            Vz *= -.105f;
            Vx *= .32f;
            Vy *= .42f;
            Wx *= .2f; Wy *= .2f; Wz *= .2f;
            return true;
        }

        static bool Reflect(ref float p, ref float v, float limit)
        {
            if (Math.Abs(p) <= limit) return false;
            float sign = Math.Sign(p);
            p = sign*(limit - (Math.Abs(p)-limit)*.43f);
            v = -sign*Math.Abs(v)*.43f;
            return true;
        }

        internal bool HitFence()
        {
            bool x = Reflect(ref X, ref Vx, 11.85f-Radius);
            bool z = Reflect(ref Z, ref Vz, 18.85f-Radius);
            if (x || z)
            {
                Wx *= .42f; Wy *= .42f; Wz *= .42f;
                Vy *= .78f;
            }
            return x || z;
        }
    }
}
