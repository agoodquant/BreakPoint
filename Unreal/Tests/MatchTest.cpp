#include "MatchSuite.h"

int main()
{
    try
    {
        HarbourChecks::CheckMatchFlow();
        HarbourChecks::CheckMotion();
        HarbourChecks::CheckReturnCoverage();
        HarbourChecks::CheckPlayingStyles();
        return 0;
    }
    catch (const HarbourChecks::Failure& error)
    {
        std::fprintf(stderr,"FAILED %s\n",error.Reason);
        return 1;
    }
}
