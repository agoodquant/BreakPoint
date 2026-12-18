#pragma once
#include "../Source/BreakPoint/BaselineLens.h"

namespace HarbourTest
{
// Project in the same 16:9 composition as the Windows match. X and Y
// are fractions of the screen, Z is distance along the lens in metres.
struct CourtProjection
{
    using Vec=Harbour::Vec;
    Vec Eye,Forward,Right,Up;
    float Focal;

    explicit CourtProjection(const Harbour::BaselineLens& lens)
    {
        Eye=lens.Eye;
        Forward=(lens.Focus-Eye).Unit();
        Right=Vec{Forward.z,0,-Forward.x}.Unit();
        Up=Forward.Cross(Right);
        Focal=.5f/std::tan(lens.Fov*Harbour::Pi/360);
    }
    Vec operator()(Vec position) const
    {
        const Vec ray=position-Eye;
        const float depth=ray.Dot(Forward);
        return {.5f+Focal*ray.Dot(Right)/depth,.5f-Focal*16/9*ray.Dot(Up)/depth,depth};
    }
};

// The net strap is stationary. Its apparent change of velocity isolates
// camera movement from the motion of the players and the ball.
struct PanTrace
{
    Harbour::Vec Last{},Velocity{};
    float Peak{};

    float Measure(const CourtProjection& screen,int tick)
    {
        const auto projected=screen({0,.915f,0});
        const Harbour::Vec net{1920*projected.x,1080*projected.y,0};
        const auto move=net-Last;
        // Samples are two ticks apart. A camera cut discards the first
        // two samples until both velocity differences belong to this point.
        const float change=tick<4 ? 0.f : (move-Velocity).Length();
        Peak=std::max(Peak,change);
        Last=net;
        Velocity=move;
        return change;
    }
};
}
