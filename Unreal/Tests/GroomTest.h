#pragma once

void CheckCourtGroom()
{
    // Head maps, the close groom and the sparse stand-in all follow
    // the same fade. The crown should stay dense on both athletes.
    for (bool curl : {false,true})
    {
        const float temple=CourtGroom::Taper(3.75f,7.1f,.13f,curl);
        const float top=CourtGroom::Taper(1.f,5.56f,7.62f,curl);
        Check(temple>.91f && top<.001f && CourtGroom::Density(1.f,top)>.99f,
              "temple taper leaves the crown alone");
        for (bool far : {false,true})
        {
            float radius=0;
            for (int i=0;i<=160;++i)
            {
                const float fade=CourtGroom::Taper(3.42f,7.f,i*.0625f-2.f,curl);
                const float width=CourtGroom::Radius(fade,curl,far);
                Check(width>.013f && width>=radius && (i==0 || width-radius<.003f),
                      "guide thickness continuous above ears");
                radius=width;
            }
        }
        float previous=0;
        for (int i=0;i<=255;++i)
        {
            const float coverage=i/255.f;
            const float current=CourtGroom::Density(coverage,temple);
            Check(previous<=current && current<=coverage && current<=.54f,"monotone root coverage");
            previous=current;
        }
    }
    Check(CourtGroom::Steps(.48f,.449f,false)==2 &&
          CourtGroom::Steps(1.9f,.39f,false)==7 &&
          CourtGroom::Steps(3.2f,.39f,true)<=3,"curve budget preserves tight curls");
}
