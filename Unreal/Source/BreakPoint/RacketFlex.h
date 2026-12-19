#pragma once
#include "StringBed.h"
#include "StringImpact.h"

namespace Harbour
{
// World-space presentation only. The launch position, trajectory and the
// referee all continue to use the original instantaneous impact solution.
struct BallPocket
{
    Vec Shift{},Axis{};
    float Compression{};

    // Apply in the spinning ball's own basis, keeping the felt, seam and
    // fibres attached. The back stays rounded, the face against the strings
    // flattens and the equator expands. Transform the normals by the inverse
    // transpose of the same deformation.
    void Shape(Vec axis,Vec& point,Vec& normal) const
    {
        const float along=point.Dot(axis);
        const float cap=std::clamp(-along/BallMotion::Radius,0.f,1.f);
        const float bulge=1+.19f*Compression;
        const float squash=1-.46f*Compression;
        const float lip=.54f*Compression*cap*cap*cap;
        const float slope=std::max(.065f,squash-4*lip);
        point=point*bulge+axis*(along*(squash-bulge)+BallMotion::Radius*cap*lip);
        normal=(normal+axis*(normal.Dot(axis)*(bulge/slope-1))).Unit();
    }
};

// Local racket coordinates are across the strings, along the shaft and out
// through the striking face. All lengths here and on the court are metres.
struct RacketFlex
{
    using Hoop=RacketGeometry;
    BallPocket Ball;
    float Bend{},Pocket{},Slide{},OffsetX{},OffsetY{};

    static RacketFlex Sample(const StringImpact& hit,const Player& p,const Pose& pose,
                             const BallMotion& ball,bool far)
    {
        RacketFlex load;
        const float scale=p.Scale();
        const float end=far ? -1.f : 1.f;
        auto world=[&](Vec v){ return Vec{v.x*end*p.Hand,v.y,v.z*end}; };
        const auto& f=pose.bone[16];
        const Vec centre=world(pose.StringCentre())*scale+Vec{p.X,0,p.Z};
        const Vec offset=Vec{ball.X,ball.Y,ball.Z}-centre;
        const float pressure=hit.Pressure();
        const float recovery=std::max(0.f,hit.Age-hit.Span());
        const float amplitude=hit.Strength/scale;
        // Flex at the throat, then a small decaying vibration of the hoop.
        const float recoil=std::sin(2*Pi*116.f*recovery)*std::exp(-109.f*recovery);
        load.Bend=amplitude*(-.00148f*pressure+.00105f*recoil);
        load.Pocket=-hit.Depth()*pressure/scale;
        const float snap=std::sin(2*Pi*188.f*recovery)*std::exp(-319.f*recovery);
        load.Slide=hit.Brush*(-.00346f*pressure+.00115f*snap)/scale;
        if (std::abs(hit.Age)>.036f) return load;

        const Vec axis=world(f.front);
        const float gap=offset.Dot(axis);
        const float time=std::abs(hit.Age);
        const Vec tangent=offset-axis*gap;
        const Vec vertical=Vec{0,1,0}-axis*axis.y;
        const Vec slip=vertical*(-3.64f*hit.Age*hit.Brush);
        const Vec track=Mix(slip,tangent,Ease(.00022f,.0051f,time));
        const float x=track.Dot(world(f.right))/scale;
        const float y=track.Dot(world(f.up))/scale;
        load.OffsetX=std::clamp(x,-.051f,.051f);
        load.OffsetY=std::clamp(y,-.063f,.063f);
        const float size=BallMotion::Radius;
        const float travel=hit.Depth()+size*hit.Flatten()+.00148f*hit.Strength;
        const float surface=size+StringBed::Gauge*scale;
        float separation=surface-pressure*travel;
        if (time>hit.Span())
        {
            // Return to free flight over the shoulder of the pulse. A
            // very soft volley can have almost no separating speed at
            // first. Keep the cover outside the strings until it clears.
            const float after=time-hit.Span();
            const float velocity=travel*(hit.Age<0 ? 2.36f : 1.47f)/hit.Span();
            const float blend=Ease(0.f,hit.Age<0 ? .0055f : .014f,after);
            const float rate=gap/time;
            const float flow=after*(rate+(velocity-rate)/(1+after*1114.f));
            const float guard=surface+velocity*after/(1+after*1867.f);
            const float projected=surface+flow;
            const float room=std::max(0.f,projected+blend*(gap-projected)-guard);
            const float v=std::min(1.f,room/.003f);
            const float clear=guard+room*v*(2-v);
            const float radius=x*x/(Hoop::HalfWidth*Hoop::HalfWidth)+y*y/(Hoop::HalfLength*Hoop::HalfLength);
            const float weight=(1-Ease(1.04f,1.61f,radius))*(1-Ease(.025f,.036f,time));
            separation=gap+(clear-gap)*weight;
        }
        load.Ball={axis*(separation-gap)+(track-tangent),axis,pressure*hit.Flatten()};
        return load;
    }

    bool Active() const { return Bend!=0 || Pocket!=0 || Slide!=0; }

    // Leave the handle fixed. The frame bends like a shallow cantilever.
    // Both families of strings share the pocket and slide back on release,
    // with zero displacement relative to the rim at each tie-off.
    void Deform(Vec local,const Frame& f,bool cord,Vec& point,Vec& normal) const
    {
        if (local.y<=.117f) return;
        constexpr float span=Hoop::Centre-.117f;
        const float reach=(local.y-.117f)/span;
        float dz=Bend*reach*reach;
        float dx=0,dy=2*Bend*reach/span;
        if (cord && (Pocket!=0 || Slide!=0))
        {
            const float x=local.x,y=local.y-Hoop::Centre;
            constexpr float w=1/(Hoop::HalfWidth*Hoop::HalfWidth);
            constexpr float h=1/(Hoop::HalfLength*Hoop::HalfLength);
            const float edge=std::max(0.f,1-x*x*w-y*y*h);
            const float u=x-OffsetX,v=y-OffsetY;
            const float d=1/(1+3.7f*(u*u*w+v*v*h));
            const float weight=edge*edge*d;
            dz+=Pocket*weight;
            dx-=Pocket*w*d*(4*x*edge+7.4f*u*weight);
            dy-=Pocket*h*d*(4*y*edge+7.4f*v*weight);
            point=point+(f.right*f.right.y+f.up*f.up.y)*(Slide*weight);
        }
        point=point+f.front*dz;
        normal=normal-(f.right*dx+f.up*dy)*normal.Dot(f.front);
    }
};
}
