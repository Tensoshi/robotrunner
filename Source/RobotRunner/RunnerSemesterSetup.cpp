#include "RunnerSemesterSetup.h"
#if WITH_EDITOR
#include "Editor.h"
#include "GuardBrainTasks.h"
#include "SecurityObjects.h"
#include "ServiceCrowd.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryOption.h"
#include "MassEntityConfigAsset.h"
#include "MassStateTreeSchema.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeState.h"
#include "StateTreeCompiler.h"
#include "StateTreeCompilerLog.h"
#include "ZoneGraphSubsystem.h"
#include "ZoneGraphBuilder.h"
#include "ZoneGraphSettings.h"
#include "ZoneGraphData.h"
#include "ZoneShapeActor.h"
#include "ZoneShapeComponent.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "UObject/UnrealType.h"

namespace
{
template<class T> T* Asset(const TCHAR* PackageName, const TCHAR* Name)
{
    if (FPackageName::DoesPackageExist(PackageName))
        if (auto* Existing = LoadObject<T>(nullptr, *(FString(PackageName) + TEXT(".") + Name))) return Existing;
    auto* Package = CreatePackage(PackageName);
    auto* Result = FindObject<T>(Package, Name);
    if (!Result)
    {
        Result = NewObject<T>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
        FAssetRegistryModule::AssetCreated(Result);
    }
    return Result;
}
bool Save(UObject* Object)
{
    Object->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    Args.SaveFlags = SAVE_None;
    Object->GetOutermost()->FullyLoad();
    const FString File = FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(Object->GetOutermost(), Object, *File, Args);
}
}
#endif
bool URunnerSemesterSetup::BuildAIAssets()
{
#if WITH_EDITOR
    auto* Query = Asset<UEnvQuery>(TEXT("/Game/AI/EQS_WarehouseCover"), TEXT("EQS_WarehouseCover"));
    Query->GetOptionsMutable().Reset();
    auto* Option = NewObject<UEnvQueryOption>(Query);
    Option->Generator = NewObject<UEnvQueryGenerator_RunnerCover>(Option);
    Option->Tests.Add(NewObject<UEnvQueryTest_RunnerCover>(Option));
    Query->GetOptionsMutable().Add(Option);
    auto* Tree = Asset<UBehaviorTree>(TEXT("/Game/AI/BT_WarehouseGuard"), TEXT("BT_WarehouseGuard"));
    Tree->BlackboardAsset = Asset<UBlackboardData>(TEXT("/Game/AI/BB_WarehouseGuard"), TEXT("BB_WarehouseGuard"));
    // Сначала пробуем FindCover -> UseCover, иначе выполняем GuardLoop.
    auto* Root = NewObject<UBTComposite_Selector>(Tree);
    auto* Cover = NewObject<UBTComposite_Sequence>(Tree);
    FBTCompositeChild CoverBranch;
    CoverBranch.ChildComposite = Cover;
    Root->Children.Add(CoverBranch);
    FBTCompositeChild QueryNode; QueryNode.ChildTask = NewObject<UBTTask_FindCover>(Tree);
    FBTCompositeChild UseNode; UseNode.ChildTask = NewObject<UBTTask_UseCover>(Tree);
    Cover->Children.Add(QueryNode); Cover->Children.Add(UseNode);
    FBTCompositeChild Loop; Loop.ChildTask = NewObject<UBTTask_GuardLoop>(Tree);
    Root->Children.Add(Loop);
    Tree->BTGraph = nullptr;
    Tree->RootNode = Root;
    auto* Dock = Asset<URunnerDockDefinition>(TEXT("/Game/AI/SO_RechargeDock"), TEXT("SO_RechargeDock"));
    auto* StateTree = Asset<UStateTree>(TEXT("/Game/AI/ST_ServiceRobots"), TEXT("ST_ServiceRobots"));
    auto* Data = NewObject<UStateTreeEditorData>(StateTree, NAME_None, RF_Transactional);
    StateTree->EditorData = Data;
    Data->Schema = NewObject<UMassStateTreeSchema>(Data);
    auto& StateRoot = Data->AddRootState();
    auto& Move = StateRoot.AddChildState(TEXT("Carry parcel along delivery lane"));
    auto& Stop = StateRoot.AddChildState(TEXT("Load or unload at station"));
    Move.AddTask<FServiceMoveTask>();
    Stop.AddTask<FServiceStopTask>();
    Move.AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, &Stop);
    Stop.AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, &Move);
    FStateTreeCompilerLog Log;
    FStateTreeCompiler Compiler(Log);
    if (!Compiler.Compile(*StateTree)) { Log.DumpToLog(LogTemp); return false; }
    auto* Config = Asset<UMassEntityConfigAsset>(TEXT("/Game/AI/MEC_ServiceRobot"), TEXT("MEC_ServiceRobot"));
    if (Config->GetConfig().IsEmpty())
    {
        Config->GetMutableConfig().AddTrait(*NewObject<UServiceRobotTrait>(Config));
        auto* Trait = NewObject<UServiceTreeTrait>(Config);
        Trait->SetTree(StateTree);
        Config->GetMutableConfig().AddTrait(*Trait);
    }
    return Save(Query) && Save(Tree->BlackboardAsset) && Save(Tree) && Save(Dock) && Save(StateTree) && Save(Config);
#else
    return false;
#endif
}
bool URunnerSemesterSetup::BuildServiceLanes()
{
#if WITH_EDITOR
    auto* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (!World) return false;
    auto* Settings = GetMutableDefault<UZoneGraphSettings>();
    auto* ProfilesProperty = FindFProperty<FArrayProperty>(Settings->GetClass(), TEXT("LaneProfiles"));
    auto& Profiles = *ProfilesProperty->ContainerPtrToValuePtr<TArray<FZoneLaneProfile>>(Settings);
    FZoneLaneProfile Profile;
    Profile.Name = TEXT("Cargo carts - 3.6m");
    Profile.ID = FGuid(0x8A293BB1, 0x47334FC0, 0xADCBCA51, 0xE81A4436);
    FZoneLaneDesc Lane; Lane.Width = 360.f; Lane.Tags = FZoneGraphTagMask(1);
    Profile.Lanes.Add(Lane);
    Profiles.RemoveAll([&](const FZoneLaneProfile& P) { return P.ID == Profile.ID; });
    Profiles.Add(Profile);
    auto* TagsProperty = FindFProperty<FStructProperty>(Settings->GetClass(), TEXT("Tags"));
    auto* Tag = TagsProperty->ContainerPtrToValuePtr<FZoneGraphTagInfo>(Settings, 0);
    Tag->Name = TEXT("CargoMovement"); Tag->Color = FColor(70, 210, 170); Tag->Tag = FZoneGraphTag(0);
    Settings->TryUpdateDefaultConfigFile();
    TArray<AActor*> OldShapes;
    for (TActorIterator<AZoneShape> It(World); It; ++It) OldShapes.Add(*It);
    for (auto* Shape : OldShapes) World->DestroyActor(Shape);
    const TArray<TArray<FVector>> Routes = {
        {FVector(1800,5260,5),FVector(2100,5260,5),FVector(2400,5260,5)},
        {FVector(2400,5260,5),FVector(2400,5500,5),FVector(2400,5770,5)},
        {FVector(2400,5770,5),FVector(2100,5770,5),FVector(1800,5770,5)},
        {FVector(1800,5770,5),FVector(1800,5500,5),FVector(1800,5260,5)}
    };
    for (int32 I = 0; I < Routes.Num(); ++I)
    {
        auto* Actor = World->SpawnActor<AZoneShape>();
        Actor->SetActorLabel(FString::Printf(TEXT("ServiceLane_%02d"), I+1));
        Actor->SetFolderPath(TEXT("06_ServiceCrowd/ZoneShapes"));
        auto* Shape = const_cast<UZoneShapeComponent*>(Actor->GetShape());
        Shape->SetCommonLaneProfile(FZoneLaneProfileRef(Profile));
        Shape->SetTags(FZoneGraphTagMask(1));
        auto& Points = Shape->GetMutablePoints(); Points.Reset();
        for (int32 J = 0; J < Routes[I].Num(); ++J)
        {
            FZoneShapePoint Point(Routes[I][J]);
            Point.Type = FZoneShapePointType::Bezier;
            FVector Direction = J == 0 ? Routes[I][1]-Routes[I][0] :
                (J == 2 ? Routes[I][2]-Routes[I][1] : Routes[I][2]-Routes[I][0]);
            Point.Rotation = Direction.Rotation(); Point.TangentLength = J == 1 ? 350.f : 200.f;
            Points.Add(Point);
        }
        Shape->UpdateShape();
        Actor->MarkPackageDirty();
    }
    TArray<AZoneGraphData*> Graphs;
    for (TActorIterator<AZoneGraphData> It(World); It; ++It) Graphs.Add(*It);
    if (Graphs.IsEmpty()) Graphs.Add(World->SpawnActor<AZoneGraphData>());
    auto* Zones = World->GetSubsystem<UZoneGraphSubsystem>();
    Zones->GetBuilder().BuildAll(Graphs, true);
    for (auto* Graph : Graphs) Graph->MarkPackageDirty();
    return Graphs.Num() > 0 && Graphs[0]->GetStorage().Lanes.Num() >= 4;
#else
    return false;
#endif
}

float URunnerSemesterSetup::CompletePathLength(UObject* WorldContextObject, FVector Start, FVector End)
{
#if WITH_EDITOR
    auto* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
    auto* Path = World ? UNavigationSystemV1::FindPathToLocationSynchronously(World, Start, End) : nullptr;
    return Path && Path->IsValid() && !Path->IsPartial() ? Path->GetPathLength() : -1.f;
#else
    return -1.f;
#endif
}
