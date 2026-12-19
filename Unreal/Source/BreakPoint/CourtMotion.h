#pragma once
#include "Flight.h"
#include "ImpactPrint.h"
#include "StringImpact.h"

namespace Harbour
{
// Quaternion in court coordinates. Recording it at 120 Hz lets a paused
// replay or direct seek show the same seam orientation as the original hit.
struct BallRotation
{
    float X{},Y{},Z{},W=1;
    void Roll(const BallMotion& ball,float dt)
    {
        const float speed=BallMotion::Length(ball.Wx,ball.Wy,ball.Wz);
        if (speed<.0001f || dt<=0) return;
        const float s=std::sin(speed*dt*.5f)/speed,c=std::cos(speed*dt*.5f);
        const float a=s*ball.Wx,b=s*ball.Wy,d=s*ball.Wz;
        const float x=c*X+a*W+b*Z-d*Y;
        const float y=c*Y+b*W+d*X-a*Z;
        const float z=c*Z+d*W+a*Y-b*X;
        const float w=c*W-a*X-b*Y-d*Z;
        const float scale=1.f/std::sqrt(x*x+y*y+z*z+w*w);
        X=x*scale; Y=y*scale; Z=z*scale; W=w*scale;
    }
};

struct NetStrike
{
    float Side{},Height{},Impulse{},Age=2.f;
    bool Tape=false;
    static constexpr float Duration=1.17f;

    bool Active() const {return Age<Duration && std::abs(Impulse)>.001f;}
    void Hit(const BallMotion& ball,float x,float y,BallMotion::NetImpact strike)
    {
        Age=0;
        Side=x;
        Height=y;
        Tape=strike==BallMotion::NetImpact::Tape;
        float strength=std::clamp(std::abs(ball.Vz)/31.f,.18f,1.f);
        Impulse=Sign(ball.Vz)*strength*(Tape?.079f:.47f);
    }

    // Deflection along the incoming axis in metres. A concentrated impact
    // travels down the knots and a second, faster wave travels on the cord.
    float Movement(float width,float above) const
    {
        if (!Active()) return 0;
        float x=std::abs(Side-width),y=std::abs(Height-above);
        float radius=std::sqrt(x*x+y*y);
        float meshTime=Age-radius*.092f;
        float ropeTime=Age-x*.041f;
        float edge=std::clamp((6.38f-std::abs(width))*2.6f,0.f,1.f);
        float band=std::clamp((above-.52f)/.36f,0.f,1.f);
        float strap=.25f+.75f*std::clamp(std::abs(width)*2.f,0.f,1.f);
        float mesh=meshTime>0 ? std::sin(24.f*meshTime)*std::exp(-7.5f*meshTime-radius*3.25f) : 0.f;
        float cord=ropeTime>0 ? std::sin(48.f*ropeTime)*std::exp(-6.4f*ropeTime-x*1.26f) : 0.f;
        float tail=std::clamp((Duration-Age)*5.f,0.f,1.f);
        return Impulse*edge*strap*tail*((1.f-.94f*band)*mesh+band*cord*(Tape?1.f:.082f));
    }
};

struct CourtContact
{
    float X{},Z{},Vx{},Vz{},Energy{},Age=2;
    float Fraction=1.f;
    bool Judged=false;
    float Margin{},EdgeX{},EdgeZ{};
    ImpactPrint Print;
    LineReview::Limits Court{};
    BallRotation Seam;
    float CentreX() const {return X+Print.At(.5f).X;}
    float CentreZ() const {return Z+Print.At(.5f).Z;}
    void Set(float x,float z,const BallMotion& ball)
    {
        X=x; Z=z; Vx=ball.Vx; Vz=ball.Vz;
        Fraction=1.f;
        Print={};
        Court={};
        Seam={};
        Judged=false;
        Margin=EdgeX=EdgeZ=0;
        Energy=std::clamp(-ball.Vy*.106f,0.f,1.f);
        Age=0;
    }
    float Compression() const
    {
        const float crush=Print.Dwell>0 ? Print.Flattening() : Energy*.182f;
        return std::max(0.f,1-Age/.0083f)*crush;
    }
};

// A shoe scuff is captured in physical time just like a bounce, so every
// instant of a replay shows the same print and the same grains in flight.
struct ShoeMark
{
    float X{},Z{},Vx{},Vz{},Age=10.f,Energy{};
    // Displacement of a grounded pad from the start of a clay skid.
    float TrailX{},TrailZ{},TravelTime{};
    void Start(float x,float z,float vx,float vz)
    {
        const float speed=std::max(.01f,BallMotion::Length(vx,0,vz));
        const float offset=.209f/speed;
        X=x+vx*offset;
        Z=z+vz*offset;
        Vx=vx;
        Vz=vz;
        Energy=std::clamp(speed/8.f,.41f,1.f);
        TrailX=TrailZ=TravelTime=Age=0;
    }
};
struct CourtMotion
{
    ShoeMark Shoes[2];
    NetStrike Net;
    BallRotation Rotation;
    CourtContact Landing;
    StringImpact Strings;
    void Rebound(const BallMotion& incident,const BallMotion& leaving,BallRotation start,float instant,float dt)
    {
        Landing.Set(incident.X,incident.Z,incident);
        Landing.Fraction=dt>0 ? std::clamp(instant/dt,0.f,1.f) : 1.f;
        Landing.Print=ImpactPrint::From(incident,leaving);
        start.Roll(incident,instant);
        Rotation=start;
        Rotation.Roll(leaving,std::max(0.f,dt-instant));
        // Freeze the seam halfway through the ground contact. Rotation in a
        // live frame advances only to its actual end, never into the future.
        Landing.Seam=start;
        Landing.Seam.Roll(incident,Landing.Print.Dwell*.375f);
        Landing.Seam.Roll(leaving,Landing.Print.Dwell*.125f);
    }
    void Tick(const BallMotion& ball,float dt)
    {
        Rotation.Roll(ball,dt);
        for (auto& print:Shoes) print.Age+=dt;
        Net.Age+=dt;
        Landing.Age+=dt;
        Strings.Age+=dt;
    }
};
}
