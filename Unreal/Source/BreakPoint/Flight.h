#pragma once
#include <cmath>
#include <algorithm>

namespace Harbour
{
constexpr float Pi=3.14159265358979323846f;
inline int Sign(float v) {return (v>0)-(v<0);}
enum class Phase
{
    Ready,
    Toss,
    InPlay,
    Point,
    Finished,
    Retry
};

enum class Stroke
{
    Drive,
    Slice,
    Lob,
    Drop,
    Topspin,
    KickSlice
};

// SI units. Spin is the angular velocity vector in rad/s; X is forward roll toward +Z.
struct BallMotion
{
    static constexpr float Gravity = 9.81f, Mass = .0577f, Radius = .0335f;
    static constexpr float Rpm = Pi / 30;
    static constexpr float Air = 1.21f * Pi * Radius * Radius / (2 * Mass);
    static constexpr float Drag = .507f;
    float X{}, Y{}, Z{}, Vx{}, Vy{}, Vz{}, Wx{}, Wy{}, Wz{};
    bool Rolling{};

    static float Length(float x, float y, float z)
    {
        return (float)std::sqrt(x*x + y*y + z*z);
    }

    void Acceleration(float x, float y, float z, float& ax, float& ay, float& az)
    {
        float speed = Length(x, y, z);
        float cx = Wy*z - Wz*y, cy = Wz*x - Wx*z, cz = Wx*y - Wy*x;
        // Saturating lift fit from the spin parameter R * perpendicular spin / speed.
        float spin = Radius * Length(cx, cy, cz) / std::fmax(.01f, speed * speed);
        float lift = Air * Radius * .78f / (1 + 1.65f * spin);
        float drag = Air * Drag * speed;
        ax = -drag*x + lift*cx;
        ay = -Gravity - drag*y + lift*cy;
        az = -drag*z + lift*cz;
    }

    // Midpoint integration, shared by the launch predictor and the live simulation.
    void Fly(float dt)
    {
        float ax, ay, az;
        Acceleration(Vx, Vy, Vz, ax, ay, az);
        float x = Vx + .5f*dt*ax, y = Vy + .5f*dt*ay, z = Vz + .5f*dt*az;
        Acceleration(x, y, z, ax, ay, az);
        X += dt*x; Y += dt*y; Z += dt*z;
        Vx += dt*ax; Vy += dt*ay; Vz += dt*az;
        float decay = 1 - .095f*dt;
        Wx *= decay; Wy *= decay; Wz *= decay;
    }

    // Estimate a racket impulse once. After launch there is no steering or forced landing.
    void Launch(float x, float z, float seconds, float clearance, float top, float side)
    {
        Rolling = false;
        Wx = top*Rpm; Wy = side*Rpm; Wz = 0;
        float dx = x-X, dz = z-Z;
        float distance = Length(dx, 0, dz);
        float k = Air*Drag*distance;
        float compensation = (float)(std::exp(k)-1)/std::fmax(.001f,k);
        for (int attempt = 0; attempt < 4; attempt++)
        {
            Vx = dx * compensation / seconds;
            Vz = dz * compensation / seconds;
            Vy = (Radius-Y)/seconds + .5f*Gravity*seconds;
            float net = 0;
            const int steps = 48;
            for (int pass = 0; pass < 6; pass++)
            {
                BallMotion test = *this;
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
            seconds *= std::fmin(1.42f,1.02f + (clearance-net)*.45f);
        }
    }

    // Thin shell inertia, with a Coulomb limit on tangential impulse.
    void Bounce(int surface)
    {
        float incoming = std::fmax(0.f,-Vy);
        float restitution = surface == 1 ? .825f : surface == 2 ? .665f : .778f;
        restitution -= std::fmin(.21f, std::fmax(0.f,incoming-7)*.018f);
        float slipX = Vx + Wz*Radius, slipZ = Vz - Wx*Radius;
        float slip = Length(slipX,0,slipZ);
        float friction = surface == 1 ? .82f : surface == 2 ? .42f : .61f;
        float impulse = std::fmin(.4f, friction*(1+restitution)*incoming/std::fmax(.001f,slip));
        float fx = -slipX*impulse, fz = -slipZ*impulse;
        Vx += fx; Vz += fz;
        Wx -= 1.5f*fz/Radius; Wz += 1.5f*fx/Radius;
        Wy *= .7f;
        Vy = restitution*incoming;
        Rolling = Vy < .53f;
        if (Rolling) Vy = 0;
    }

    // Return the centre at the instant of impact, independent of the end-of-tick position.
    bool Advance(float dt,int surface,float& px,float& pz,BallMotion* incident=nullptr,float* instant=nullptr)
    {
        px = pz = 0;
        if (Rolling)
        {
            float speed = Length(Vx,0,Vz);
            float resistance = surface == 1 ? 1.7f : surface == 2 ? 2.2f : 1.15f;
            float ratio = std::fmax(0.f,1-dt*resistance/std::fmax(.001f,speed));
            Vx *= ratio; Vz *= ratio;
            X += Vx*dt; Z += Vz*dt;
            Wx = Vz/Radius; Wz = -Vx/Radius; Wy *= 1 - 3*dt;
            return false;
        }
        BallMotion previous = *this;
        Fly(dt);
        if (Y > Radius || Vy >= 0) return false;
        // Refine the crossing within the tick, then use the remainder for the rebound.
        float lo = 0, hi = dt;
        for (int j = 0; j < 12; j++)
        {
            float mid = (lo+hi)*.5f;
            *this = previous;
            Fly(mid);
            if (Y > Radius) lo = mid;
            else hi = mid;
        }
        *this = previous;
        Fly(hi);
        Y = Radius;
        px = X; pz = Z;
        if (incident) *incident=*this;
        if (instant) *instant=hi;
        Bounce(surface);
        if (!Rolling) Fly(dt-hi);
        return true;
    }

    enum class NetImpact { Clear, Tape, Stopped };
    // The cord can redirect a grazing contact over the net. A deeper impact
    // in the mesh returns the ball to the hitter's side and removes most energy.
    NetImpact CrossNet(float oldX, float oldY, float oldZ)
    {
        if (oldZ*Z > 0 || oldZ == Z) return NetImpact::Clear;
        float t = oldZ/(oldZ-Z);
        float x = oldX + (X-oldX)*t;
        float height = oldY + (Y-oldY)*t;
        float tape = .914f + .155f*x*x/40.83f;
        if (std::abs(x) > 6.38f || height > tape + Radius) return NetImpact::Clear;
        if (height>tape+.003f && std::abs(Vz)>2.f)
        {
            const float overlap=(tape+Radius-height)/Radius;
            Vz*=1.f-.71f*overlap;
            Vx*=1.f-.39f*overlap;
            Vy=std::max(Vy,.26f)+overlap*std::min(2.9f,.145f*std::abs(Vz));
            Y=tape+Radius+Vy*std::max(.0f,1.f-t)/120.f;
            Z=std::copysign(std::max(Radius,std::abs(Z)),Vz);
            Wx*=.62f; Wy*=.81f;
            return NetImpact::Tape;
        }
        Z = (oldZ > 0 ? 1 : -1)*(Radius+.008f);
        Vz *= -.105f;
        Vx *= .32f;
        Vy *= .42f;
        Wx *= .2f; Wy *= .2f; Wz *= .2f;
        return NetImpact::Stopped;
    }

    bool HitNet(float oldX,float oldY,float oldZ)
    {
        return CrossNet(oldX,oldY,oldZ)!=NetImpact::Clear;
    }

    static bool Reflect(float& p, float& v, float limit)
    {
        if (std::abs(p) <= limit) return false;
        float sign = float(Sign(p));
        p = sign*(limit - (std::abs(p)-limit)*.43f);
        v = -sign*std::abs(v)*.43f;
        return true;
    }

    bool HitFence()
    {
        bool x = Reflect(X, Vx, 11.85f-Radius);
        bool z = Reflect(Z, Vz, 18.85f-Radius);
        if (x || z)
        {
            Wx *= .42f; Wy *= .42f; Wz *= .42f;
            Vy *= .78f;
        }
        return x || z;
    }
};

// Launch preferences only. Court impact and aerodynamics are handled by BallMotion.
struct ShotPhysics
{
    float Pace, Top, Side, NetHeight;

    ShotPhysics(float pace, float top, float side, float netHeight)
    {
        Pace = pace;
        Top = top;
        Side = side;
        NetHeight = netHeight;
    }

    static ShotPhysics Select(Stroke shot, bool serve)
    {
        if (serve)
        {
            switch (shot)
            {
                case Stroke::Topspin: return ShotPhysics(.84f, 3450, 300, 1.39f);
                case Stroke::Slice: return ShotPhysics(.92f, 410, 2950, 1.16f);
                case Stroke::KickSlice: return ShotPhysics(.87f, 2650, 2090, 1.32f);
                default: return ShotPhysics(1.09f, 640, 100, 1.12f);
            }
        }
        switch (shot)
        {
            case Stroke::Topspin: return ShotPhysics(.91f, 3150, 0, 1.85f);
            case Stroke::Slice: return ShotPhysics(.85f, -2200, 480, 1.26f);
            case Stroke::Drop: return ShotPhysics(.69f, -2700, 110, 1.24f);
            case Stroke::Lob: return ShotPhysics(.56f, 1550, 0, 4.25f);
            default: return ShotPhysics(1.04f, 920, 0, 1.3f);
        }
    }
};

}
