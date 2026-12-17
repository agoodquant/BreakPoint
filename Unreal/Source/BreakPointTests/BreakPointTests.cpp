#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

IMPLEMENT_MODULE(FDefaultModuleImpl,BreakPointTests)

#if WITH_DEV_AUTOMATION_TESTS
#include "../../Tests/MatchSuite.h"

namespace
{
bool Verify(FAutomationTestBase& Test,const TCHAR* Group,void (*Run)())
{
    HarbourChecks::Root=std::filesystem::path(*FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()));
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SUITE %s start"),Group);
    try
    {
        Run();
    }
    catch (const HarbourChecks::Failure& Broken)
    {
        Test.AddError(UTF8_TO_TCHAR(Broken.Reason));
        return false;
    }
    catch (const std::exception& Unexpected)
    {
        Test.AddError(UTF8_TO_TCHAR(Unexpected.what()));
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SUITE %s PASS"),Group);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarbourStyles,"BreakPoint.Match.PlayingStyles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarbourStyles::RunTest(const FString&)
{
    return Verify(*this,TEXT("PlayingStyles"),HarbourChecks::CheckPlayingStyles);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarbourRules,"BreakPoint.Match.RulesAndMenus",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarbourRules::RunTest(const FString&)
{
    return Verify(*this,TEXT("RulesAndMenus"),HarbourChecks::CheckMatchFlow);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarbourStrokes,"BreakPoint.Match.MotionAndPhysics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarbourStrokes::RunTest(const FString&)
{
    return Verify(*this,TEXT("MotionAndPhysics"),HarbourChecks::CheckMotion);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarbourReceiving,"BreakPoint.Match.ReturnsAndFootwork",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarbourReceiving::RunTest(const FString&)
{
    return Verify(*this,TEXT("ReturnsAndFootwork"),HarbourChecks::CheckReturnCoverage);
}
#endif
