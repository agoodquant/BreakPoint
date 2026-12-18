#pragma once
#include "PlayingStyle.h"
#include "ReceivingPosition.h"

namespace Harbour
{
// Integrate a requested speed or a target position. The interception
// search runs this same integrator on a copy so a predicted step obeys
// the same traction and stopping distance as an actual player.
struct PlayerMovement
{
    static constexpr float Acceleration = 19.f;
    static constexpr float PlantBraking = 26.f;

    // A key has no analog range. Near an incoming ball, cap the
    // speed along the approach axis so the runner takes short adjustment steps.
    // Keep a walk-through speed for deliberate run-arounds. Never steer a key.
    static float ApproachSpeed(float velocity, float gap, float space)
    {
        if (velocity * gap <= 0) return velocity;
        // Keep an adjustment step while aligned. Crossing the inside hip
        // deliberately restores the shuffle to run around a backhand.
        const float through=std::clamp((space-std::abs(gap)-.32f)*5.f,0.f,1.f);
        const float stepSpeed=1.18f+through*1.35f;
        constexpr float braking = 15.45f;
        float distance = std::max(0.f, std::abs(gap) - space);
        float cap = std::sqrt(stepSpeed*stepSpeed + 2*braking*distance);
        return std::clamp(velocity, -cap, cap);
    }

    static float Spacing(const Player& p, int sideOfBody)
    {
        return sideOfBody < 0 && p.Backhand == 0 ? .86f : .75f;
    }

    static float RunSpeed(const Player& p, float factor)
    {
        return (5.4f + .102f * (p.Speed - 75)) * factor;
    }

    static void Move(Player& p, float dx, float dz, float dt, float factor, bool planting=false)
    {
        float distance = std::sqrt(dx*dx + dz*dz);
        float speed = std::min(RunSpeed(p,factor), std::min(distance * 12,
            std::sqrt(2 * Acceleration * distance)));
        float scale = speed / std::max(.0001f, distance);
        Stride(p, dx*scale, dz*scale, dt, planting);
    }

    static void Stride(Player& p, float vx, float vz, float dt, bool planting)
    {
        // Extra grip applies only while shedding momentum into a held shot.
        // Leave a braking lane along the boundary. Clamping only the
        // position can stop a full stride in one tick near a fence.
        auto slow=[](float pos,float requested,float nearEdge,float farEdge)
        {
            const float room=requested>0 ? farEdge-pos : pos-nearEdge;
            const float limit=std::sqrt(2.f*(Acceleration*.72f)*std::max(0.f,room));
            return std::clamp(requested,-limit,limit);
        };
        vx=slow(p.X,vx,-6.65f,6.65f);
        vz=p.Z>0 ? slow(p.Z,vz,1.4f,ReceivingPosition::RearLimit)
                 : slow(p.Z,vz,-ReceivingPosition::RearLimit,-1.4f);
        float ax = vx - p.VelocityX, az = vz - p.VelocityZ;
        bool braking = ax*p.VelocityX + az*p.VelocityZ < 0;
        float accel = planting && braking ? PlantBraking : Acceleration;
        // Distinguish an explosive first push from top speed. This fades
        // on a sprint and does not interfere with the keyboard brake.
        if (!braking && !planting)
        {
            const float start=1-Ease(.55f,4.2f,std::hypot(p.VelocityX,p.VelocityZ));
            accel*=1.f+.009f*(PlayingStyle::Of(p).FirstStep-92)*start;
        }
        float change = std::fmin(1.f, accel * dt / std::fmax(.0001f, (float)std::sqrt(ax*ax + az*az)));
        p.VelocityX += ax * change;
        p.VelocityZ += az * change;
        float x = p.X, z = p.Z;
        p.X = std::clamp(x + dt*p.VelocityX, -6.65f, 6.65f);
        p.Z = Sign(z) * std::clamp(std::abs(z + dt*p.VelocityZ), 1.4f, ReceivingPosition::RearLimit);
        p.VelocityX = (p.X-x)/dt;
        p.VelocityZ = (p.Z-z)/dt;
        p.StartStride(p.VelocityX,p.VelocityZ);
        float advance = (float)std::sqrt((p.X-x)*(p.X-x) + (p.Z-z)*(p.Z-z));
        p.Run = std::clamp(advance / (5 * dt), 0.f, 1.f);
        p.Fatigue = std::clamp(p.Fatigue + advance * .018f - dt * .025f, 0.f, 1.f);
        p.Stride=std::fmod(p.Stride+advance/p.StrideLength(advance/dt),1.f);
    }
};
}
