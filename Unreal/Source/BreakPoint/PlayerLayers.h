#pragma once
#include "ClubAssets.h"

namespace Harbour
{
// The original body, apparel and accessories share material sections. Build
// compact draw lists once per athlete so a replaced face or shirt costs no
// vertex transforms or uploads, even in a mixed original/MetaHuman match.
struct PlayerLayers
{
    bool Away, Head, Kit, Body=false;

    bool Visible(int part,const SkinVertex& v) const
    {
        if (!Head) return true;
        if (Body && v.primary==3) return false;
        if (Body && (part==0 || part==13 || v.primary==5 || v.primary==6 || v.primary==8 ||
                     v.primary==9 || v.primary==11 || v.primary==14)) return false;
        switch (part)
        {
        case 0:
            // Keep the upper-arm skin that reaches beyond each cuff. The
            // hidden shoulder cap can pierce the sleeve on a cross-body reach.
            if (Kit && (v.primary==10 || v.primary==13) && v.point.y>.395f) return false;
            return v.primary!=2 && v.primary!=3;
        case 1: case 2: case 3: return false; // original eyes
        case 5: return Away || (v.point.y<=.769f && v.point.z>=.125f);
        case 10: return Away; // headband
        case 12: return !Kit;
        case 4: case 6: case 7: case 11:
            if (!Away && v.primary==3) return false;
            if (!Kit) return true;
            if (v.primary==1 || v.primary==10 || v.primary==13) return false;
            if (v.primary==4 || v.primary==7 || (part==4 && v.primary==0)) return false;
            return v.primary!=0 || (part!=6 && part!=7);
        default: return true;
        }
    }

    void Bind(int part,const Section& source,std::vector<int32_t>& vertices,std::vector<int32_t>& faces) const
    {
        vertices.clear();
        faces.clear();
        std::vector<int32_t> remap(source.vertices.size(),-1);
        int32_t next=0;
        for (size_t i=0;i<source.indices.size();i+=3)
        {
            const auto* tri=&source.indices[i];
            if (!Visible(part,source.vertices[tri[0]]) ||
                !Visible(part,source.vertices[tri[1]]) ||
                !Visible(part,source.vertices[tri[2]])) continue;
            // Reverse winding for the player's coordinate conversion.
            for (int j:{1,0,2})
            {
                const auto src=tri[j];
                if (remap[src]<0)
                {
                    remap[src]=next++;
                    vertices.push_back(src);
                }
                faces.push_back(remap[src]);
            }
        }
    }
};
}
