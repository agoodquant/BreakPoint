#pragma once

void CheckCourtGroom()
{
    Check(CourtGroom::BrowShade(0,0)==0.f && CourtGroom::BrowShade(.03f,.05f)>.35f &&
          CourtGroom::BrowShade(.003f,.05f)<.19f && CourtGroom::BrowShade(.05f,0)<.41f &&
          CourtGroom::BrowShade(.03f,.05f)==CourtGroom::BrowShade(.06f,.1f),
          "brow shadow follows strand density independent of face tessellation");
    for (float y : {1.f,4.f,5.f,6.25f})
    {
        const float tail=CourtGroom::BrowTail(y);
        for (int step=0;step<=3;++step)
        {
            double previous=-1.;
            for (int i=-32;i<=32;++i)
            {
                const double height=CourtGroom::BrowClearance(i*.01,step,tail);
                Check(height>=previous && (step ? (height>=.012 && height<=.157) :
                      (height>=-.018 && height<=-.007)),"brow roots set beneath surface and tips outside");
                previous=height;
            }
        }
    }
    Check(CourtGroom::BrowTail(4.f)==0.f && CourtGroom::BrowTail(6.f)==1.f &&
          CourtGroom::BrowClearance(.3,3,1.f)<.111,"outer hairs lie close to the temple");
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
