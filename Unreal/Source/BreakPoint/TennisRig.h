#pragma once
#include "Flight.h"

namespace Harbour
{
// Right, height, depth in metres. The renderer alone converts to UE centimetres.
struct Vec
{
    float x{}, y{}, z{};
    bool operator==(const Vec&) const=default;
    Vec operator+(Vec v) const { return {x+v.x,y+v.y,z+v.z}; }
    Vec operator-(Vec v) const { return {x-v.x,y-v.y,z-v.z}; }
    Vec operator*(float s) const { return {x*s,y*s,z*s}; }
    float Dot(Vec v) const { return x*v.x+y*v.y+z*v.z; }
    Vec Cross(Vec v) const { return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x}; }
    float Length() const { return std::sqrt(Dot(*this)); }
    Vec Unit() const { return *this*(1.f/std::max(.00001f,Length())); }
};
inline Vec Mix(Vec a,Vec b,float t) {return a+(b-a)*t;}
inline float Ease(float a,float b,float t)
{
    float v=std::clamp((t-a)/(b-a),0.f,1.f);
    return v*v*(3-2*v);
}
struct Frame
{
    Vec right{1,0,0},up{0,1,0},front{0,0,1};
    bool operator==(const Frame&) const=default;
    Vec Apply(Vec p) const { return right*p.x+up*p.y+front*p.z; }
    static Frame Torso(float yaw,float lean=0)
    {
        float s=std::sin(yaw),c=std::cos(yaw),l=std::sin(lean),m=std::cos(lean);
        return {{c,0,-s},{s*l,m,c*l},{s*m,-l,c*m}};
    }
    // Minimal twist from bind-up, so the elbow does not flip when the
    // forearm crosses the forward axis during a swing.
    static Frame Segment(Vec axis,float rest)
    {
        Vec y=axis.Unit();
        if (y.y<-.9999f) return {{1,0,0},axis*(1.f/rest),{0,0,-1}};
        Vec x=Vec{1,0,0}-(y+Vec{0,1,0})*(y.x/(1+y.y));
        return {x,axis*(1.f/rest),x.Cross(y)};
    }
    static Frame Along(Vec axis)
    {
        Vec y=axis.Unit();
        Vec x=y.Cross(std::abs(y.z)>.99f ? Vec{1,0,0}:Vec{0,0,1}).Unit();
        return {x,y,x.Cross(y)};
    }
};

// Measured in the model's local metres. The tennis frame is rigid
// relative to the grip. Keep the solver and viewer on the same point.
struct RacketGeometry
{
    static constexpr float Centre=.46f;
    static constexpr float HalfWidth=.135f;
    static constexpr float HalfLength=.177f;
    static constexpr float Rim=.012f;
    static constexpr float Butt=-.056f;
    static constexpr float Radius=.0205f;
    static constexpr float Heel=Butt+.0042f,Bevel=Butt+.0119f,Shaft=.017f;
    static constexpr float TrimRadius=.018f,TrimBase=.105f,TrimTop=.129f;
    // Include the moulded heel and the finishing tape under both hands.
    static float HandleRadius(float y)
    {
        if (y<Bevel) return Shaft+(Radius-Shaft)*std::min(1.f,(Bevel-y)/(Bevel-Heel));
        if (y>TrimBase-.001f) return Shaft+(TrimRadius-Shaft)*Ease(TrimBase-.001f,TrimBase,y);
        return Shaft;
    }
};

struct Rig
{
    Vec clips[227][18], bind[17];
};

}
