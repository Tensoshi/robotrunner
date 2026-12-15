#if WITH_EDITOR
#include "Editor.h"
#include "LevelEditor.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "PlayInEditorDataTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "../GuardRobot.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Automation entry point; game behavior is not changed by this command.
static FAutoConsoleCommand StartRobotPlayTest(
    TEXT("RobotRunner.TestPlay"), TEXT("Start a normal PIE session for a runtime check."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        if (!GEditor || GEditor->PlayWorld) return;
        auto& LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
        FRequestPlaySessionParams Params;
        Params.WorldType = EPlaySessionWorldType::PlayInEditor;
        Params.DestinationSlateViewport = LevelEditor.GetFirstActiveViewport();
        GEditor->RequestPlaySession(Params);
    }));

static FAutoConsoleCommand InputRobotPlayTest(
    TEXT("RobotRunner.TestKey"), TEXT("Inject one key event into the PIE input stack: Key Down/Up."),
    FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
    {
        if (!GEditor || !GEditor->PlayWorld || Args.Num() != 2) return;
        if (auto* PC = UGameplayStatics::GetPlayerController(GEditor->PlayWorld, 0))
        {
            const bool Down = Args[1].Equals(TEXT("Down"), ESearchCase::IgnoreCase);
            PC->InputKey(FInputKeyParams(FKey(*Args[0]), Down ? IE_Pressed : IE_Released, Down ? 1.0 : 0.0));
        }
    }));

static FAutoConsoleCommand AxisRobotPlayTest(
    TEXT("RobotRunner.TestAxis"), TEXT("Inject one axis sample into PIE: MouseX/MouseY amount."),
    FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
    {
        if (!GEditor || !GEditor->PlayWorld || Args.Num() != 2) return;
        double Value = 0.0;
        if (!LexTryParseString(Value, *Args[1]) || !FMath::IsFinite(Value)) return;
        if (auto* PC = UGameplayStatics::GetPlayerController(GEditor->PlayWorld, 0))
            PC->InputKey(FInputKeyParams(FKey(*Args[0]), Value, 1.f / 60.f, 1));
    }));
static FAutoConsoleCommand CheckRobotPaths(
    TEXT("RobotRunner.TestPaths"), TEXT("Save complete patrol path checks from the current PIE world."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        if (!GEditor || !GEditor->PlayWorld) return;
        FString Result = TEXT("[");
        bool First = true;
        for (TActorIterator<AGuardRobot> It(GEditor->PlayWorld); It; ++It)
        {
            const int32 Count = It->PatrolPoints.Num();
            const int32 Legs = It->bBackAndForth ? Count - 1 : Count;
            for (int32 I = 0; I < Legs; ++I)
            {
                auto* A = It->PatrolPoints[I];
                auto* B = It->PatrolPoints[(I + 1) % Count];
                if (!IsValid(A) || !IsValid(B)) continue;
                auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GEditor->PlayWorld,
                    A->GetActorLocation(), B->GetActorLocation(), *It);
                const bool Complete = Path && Path->IsValid() && !Path->IsPartial();
                if (!First) Result += TEXT(",");
                First = false;
                Result += FString::Printf(TEXT("{\"guard\":%d,\"from\":%d,\"to\":%d,\"complete\":%s,\"length\":%.2f}"),
                    It->GuardId, I, (I + 1) % Count, Complete ? TEXT("true") : TEXT("false"), Path ? Path->GetPathLength() : 0.0);
            }
        }
        Result += TEXT("]");
        FFileHelper::SaveStringToFile(Result, *(FPaths::ProjectSavedDir() / TEXT("RouteAudit.json")));
    }));
#endif
