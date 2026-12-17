#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../../Tests/ContactChecks.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreakPointContactAudit,"BreakPoint.Motion.ContactAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBreakPointContactAudit::RunTest(const FString&)
{
    const auto Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("Match/Player.bin"));
    std::string Report;
    int Result=1;
    {
        HarbourTest::NumericReport Capture(Report);
        Result=HarbourTest::CheckContacts(std::filesystem::path(*Path),3);
    }
    const FString ReportFile=FPaths::ProjectSavedDir()/TEXT("MatchTests/Contact.txt");
    const bool Written=FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(Report.c_str()),*ReportFile,
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if (!Written || Report.empty() || Result!=0)
    {
        AddError(FString::Printf(TEXT("Match contact verification failed (%d). See %s"),Result,*ReportFile));
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SUITE ContactAudit PASS"));
    return true;
}
#endif
