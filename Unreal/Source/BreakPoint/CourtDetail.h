#pragma once
#include "DistanceMesh.h"
#include "CourtWear.h"

namespace Harbour
{
inline void AtCourtDistance(const BodyMesh& full,BodyMesh& low,float density=1.f)
{
    DistanceMesh::Reduce(full,low,[density](const BodyVertex& v,Vec& p)
    {
        const int j=int(v.Segment);
        if (j==11 || j==14)
            p=v.PositionB*116.f; // fingers and palms
        else
        {
            p=v.PositionA;
            p.y*=j<10 ? .44f : .32f;
            p=p*(j<10 ? 44.f : 55.f);
        }
        p=p*density;
        return j;
    });
    low.Arms=full.Arms;
    low.BindMuscles();
}
inline void AtCourtDistance(const CourtWear& full,CourtWear& low,float density=1.f)
{
    DistanceMesh::Reduce(full,low,[density](const CourtWear::Vertex& v,Vec& p)
    {
        // Do not merge the folded inner hem with the outer knit.
        // The elastic changes shape with the grip. A cluster spanning
        // both layers can draw a triangle through the moving wrist.
        if (v.Stitch>=0) p={float(v.Stitch),0,0};
        else p=v.Point*(density*(v.Joint==6 || v.Joint==9 ? 74.f : 62.f));
        return v.Joint;
    });
}
}
