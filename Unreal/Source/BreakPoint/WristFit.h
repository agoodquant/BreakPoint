#pragma once
#include "BodyPose.h"
#include <array>

namespace Harbour
{
// A ribbed sweatband follows the surface of the forearm, whose centre
// need not coincide with the wrist joint. Fit in the final elbow frame
// after the fingers have settled on the handle and the muscles have moved.
struct WristFit
{
    static constexpr int Around=36,Rows=12;
    static constexpr float Start=.0005f,Width=.080f;
    static constexpr int Stitch(int i,int j) {return j*Around+i;}
    static constexpr float Height(int j) {return Start+Width*j/Rows;}

    // Several slopes along the arm let the elastic follow the taper.
    // Each direction bounds the skin between the rows, not just at a
    // single cross section. Reduce the influence of the palm and elbow
    // smoothly as they approach or leave the edges of the band.
    static constexpr int Sides=16;
    static constexpr float Slopes[]={-.14f,.076f,.282f};
    template<int Count>
    static const std::array<Vec,Count>& Directions()
    {
        static const auto ring=[]
        {
            std::array<Vec,Count> result;
            for (int i=0;i<Count;++i)
            {
                const float angle=2*Pi*i/Count;
                result[i]={std::sin(angle),0.f,std::cos(angle)};
            }
            return result;
        }();
        return ring;
    }
    // A pair of unit-circle coordinates keeps a continuous course
    // across the seam, including the last triangle back to spoke zero.
    // The third coordinate runs along the forearm in material space.
    static Vec Thread(int stitch)
    {
        const Vec spoke=Directions<Around>()[stitch%Around];
        return {spoke.x,spoke.z,float(stitch/Around)/Rows};
    }

    struct Envelope
    {
        float Bounds[Sides][std::size(Slopes)]{};
        void Include(Vec p)
        {
            const float fall=std::max(0.f,std::abs(p.y-.044f)-.044f);
            if (fall>.061f) return;
            const auto& dirs=Directions<Sides>();
            for (int k=0;k<Sides;++k)
            {
                const float edge=p.Dot(dirs[k])-fall;
                for (size_t m=0;m<std::size(Slopes);++m)
                    Bounds[k][m]=std::max(Bounds[k][m],edge-(p.y-.05f)*Slopes[m]);
            }
        }

        void Ring(int row,float* radii) const
        {
            const float h=Height(row);
            const auto& dirs=Directions<Sides>();
            const auto& spokes=Directions<Around>();
            float support[Sides];
            for (int k=0;k<Sides;++k)
            {
                float edge=.073f;
                for (size_t m=0;m<std::size(Slopes);++m)
                    edge=std::min(edge,Bounds[k][m]+(h-.05f)*Slopes[m]);
                // Offset the supporting planes, not the individual rays.
                // This leaves the same thickness over the radial styloid
                // as on the flatter underside of a turning wrist.
                support[k]=std::max(.018f,edge)+.0054f;
            }
            // Off-centre arms need more cloth on one side. Intersect the
            // rays with the measured supports and soften the knit over
            // the gaps between directions.
            for (int i=0;i<Around;++i)
            {
                float r=.079f;
                for (int k=0;k<Sides;++k)
                {
                    const float dot=spokes[i].Dot(dirs[k]);
                    if (r*dot>support[k]) r=support[k]/dot;
                }
                radii[i]=r;
            }
        }
    };

    struct Band
    {
        Vec Points[Around*(Rows+1)];
        void Build(const Envelope& skin)
        {
            const auto& spokes=Directions<Around>();
            for (int j=0;j<=Rows;++j)
            {
                float r[Around];
                skin.Ring(j,r);
                for (int i=0;i<Around;++i)
                {
                    const float surface=.84f*r[i]+.08f*(r[(i+1)%Around]+r[(i+Around-1)%Around]);
                    // Turn the edges under the elastic so a bent palm never
                    // exposes a hollow cylinder alongside the hand.
                    const float seam=j==0 ? -.0175f : j==Rows ? -.0125f :
                                     (j==1 || j==Rows-1) ? .00081f : 0.f;
                    const float radius=surface+.00044f*(i%2)+seam;
                    Points[Stitch(i,j)]=Vec{0,Height(j),0}+spokes[i]*radius;
                }
            }
        }
        void Sample(int stitch,Vec& point,Vec& normal) const
        {
            point=Points[stitch];
            const int i=stitch%Around,j=stitch/Around;
            const Vec across=Points[Stitch((i+1)%Around,j)]-Points[Stitch((i+Around-1)%Around,j)];
            const Vec along=Points[Stitch(i,std::min(Rows,j+1))]-Points[Stitch(i,std::max(0,j-1))];
            normal=(across.Cross(along)*100.f).Unit();
        }
    };
    Band Bands[2];

    template<class Mesh,class Read>
    void Measure(const BodyPose& pose,const Mesh& mesh,Read read)
    {
        for (int side:{0,1})
        {
            Envelope skin;
            const int joint=11+3*side;
            const auto& frame=pose.Parts[joint].Normal;
            const auto origin=pose.Parts[joint+1].Origin;
            for (int i:mesh.Wrist[side])
            {
                const auto d=read(i)-origin;
                skin.Include({d.Dot(frame.right),d.Dot(frame.up),d.Dot(frame.front)});
            }
            Bands[side].Build(skin);
        }
    }
};
}
