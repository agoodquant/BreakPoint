#pragma once
#include "DistanceMesh.h"
#include "CourtWear.h"

namespace Harbour
{
inline void AtCourtDistance(const BodyMesh& full,BodyMesh& low)
{
    DistanceMesh::Reduce(full,low,[](const BodyVertex& v,Vec& p)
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
        return j;
    });
}
inline void AtCourtDistance(const CourtWear& full,CourtWear& low)
{
    DistanceMesh::Reduce(full,low,[](const CourtWear::Vertex& v,Vec& p)
    {
        p=v.Point*(v.Joint==6 || v.Joint==9 ? 74.f : 62.f);
        return v.Joint;
    });
}
}
