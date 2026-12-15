#include "GuardBrainTasks.h"
#include "GuardController.h"
#include "GuardRobot.h"
#include "RunnerCharacter.h"
#include "Camera/CameraComponent.h"
#include "SecurityObjects.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "EngineUtils.h"

UBTTask_GuardLoop::UBTTask_GuardLoop()
{
    NodeName = TEXT("Patrol / investigate / chase / attack");
    bNotifyTick = true;
    bCreateNodeInstance = true;
}
EBTNodeResult::Type UBTTask_GuardLoop::ExecuteTask(UBehaviorTreeComponent&, uint8*)
{
    Elapsed = 0.f;
    return EBTNodeResult::InProgress;
}
void UBTTask_GuardLoop::TickTask(UBehaviorTreeComponent& Owner, uint8*, float Delta)
{
    auto* Guard = Cast<AGuardController>(Owner.GetAIOwner());
    if (!Guard) { FinishLatentTask(Owner, EBTNodeResult::Failed); return; }
    Elapsed += Delta;
    if (Elapsed >= 0.1f) { Elapsed = 0.f; Guard->RunBrainStep(); }
    if (Guard->bNeedsCover) FinishLatentTask(Owner, EBTNodeResult::Succeeded);
}
UBTTask_FindCover::UBTTask_FindCover()
{
    NodeName = TEXT("EQS - nearest reachable cover");
    bCreateNodeInstance = true;
}
EBTNodeResult::Type UBTTask_FindCover::ExecuteTask(UBehaviorTreeComponent& Owner, uint8*)
{
    auto* Guard = Cast<AGuardController>(Owner.GetAIOwner());
    auto* Robot = Guard ? Cast<AGuardRobot>(Guard->GetPawn()) : nullptr;
    if (!Guard || !Guard->bNeedsCover || !Robot || !Robot->CoverQuery) return EBTNodeResult::Failed;
    Tree = &Owner;
    QueryId = FEnvQueryRequest(Robot->CoverQuery, Guard).Execute(EEnvQueryRunMode::SingleResult, this, &UBTTask_FindCover::Finished);
    if (QueryId == INDEX_NONE) { Guard->bNeedsCover = false; return EBTNodeResult::Failed; }
    return EBTNodeResult::InProgress;
}
void UBTTask_FindCover::Finished(TSharedPtr<FEnvQueryResult> Result)
{
    if (!Tree.IsValid()) return;
    auto* Guard = Cast<AGuardController>(Tree->GetAIOwner());
    const bool Found = Guard && Result.IsValid() && Result->IsSuccessful() && Result->Items.Num() > 0;
    if (Guard)
    {
        if (Found) Guard->CoverLocation = Result->GetItemAsLocation(0);
        else Guard->bNeedsCover = false;
    }
    FinishLatentTask(*Tree, Found ? EBTNodeResult::Succeeded : EBTNodeResult::Failed);
}
EBTNodeResult::Type UBTTask_FindCover::AbortTask(UBehaviorTreeComponent& Owner, uint8*)
{
    Tree.Reset();
    if (auto* Manager = UEnvQueryManager::GetCurrent(Owner.GetWorld())) Manager->AbortQuery(QueryId);
    return EBTNodeResult::Aborted;
}
UBTTask_UseCover::UBTTask_UseCover() { NodeName = TEXT("Hide from banana / emerge when aim turns away"); bNotifyTick = true; }
EBTNodeResult::Type UBTTask_UseCover::ExecuteTask(UBehaviorTreeComponent& Owner, uint8*)
{
    if (auto* Guard = Cast<AGuardController>(Owner.GetAIOwner()))
    { Guard->StartCover(); return EBTNodeResult::InProgress; }
    return EBTNodeResult::Failed;
}
void UBTTask_UseCover::TickTask(UBehaviorTreeComponent& Owner, uint8*, float)
{
    if (auto* Guard = Cast<AGuardController>(Owner.GetAIOwner()))
        if (Guard->StepCover()) { Guard->FinishCover(); FinishLatentTask(Owner, EBTNodeResult::Succeeded); }
}
EBTNodeResult::Type UBTTask_UseCover::AbortTask(UBehaviorTreeComponent& Owner, uint8*)
{
    if (auto* Guard = Cast<AGuardController>(Owner.GetAIOwner())) Guard->FinishCover();
    return EBTNodeResult::Aborted;
}
UEnvQueryGenerator_RunnerCover::UEnvQueryGenerator_RunnerCover()
{
    ItemType = UEnvQueryItemType_Point::StaticClass();
    OptionName = TEXT("Warehouse cover points");
}
void UEnvQueryGenerator_RunnerCover::GenerateItems(FEnvQueryInstance& Query) const
{
    const auto* Guard = Cast<AGuardController>(Query.Owner.Get());
    if (!Guard || !Guard->bNeedsCover || !IsValid(Guard->GetThreat())) return;
    for (TActorIterator<ACoverPoint> It(Query.World); It; ++It)
        Query.AddItemData<UEnvQueryItemType_Point>(It->GetActorLocation());
}
UEnvQueryTest_RunnerCover::UEnvQueryTest_RunnerCover()
{
    ValidItemType = UEnvQueryItemType_Point::StaticClass();
    TestPurpose = EEnvTestPurpose::FilterAndScore;
    FilterType = EEnvTestFilterType::Range;
    FloatValueMin.DefaultValue = 0.01f;
    FloatValueMax.DefaultValue = 1.f;
    ScoringEquation = EEnvTestScoreEquation::Linear;
}
void UEnvQueryTest_RunnerCover::RunTest(FEnvQueryInstance& Query) const
{
    auto* Guard = Cast<AGuardController>(Query.Owner.Get());
    auto* Robot = Guard ? Cast<AGuardRobot>(Guard->GetPawn()) : nullptr;
    auto* Player = Guard ? Guard->GetThreat() : nullptr;
    if (!Robot || !Player) return;
    const FVector Eye = IsValid(Player->Camera) ? Player->Camera->GetComponentLocation() : Player->GetPawnViewLocation();
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(Player);
    for (TActorIterator<AGuardRobot> Other(Query.World); Other; ++Other) Params.AddIgnoredActor(*Other);
    const auto IsHidden = [&](const FVector& Ground)
    {
        const FVector Side = FVector::CrossProduct(FVector::UpVector, Ground - Eye).GetSafeNormal();
        for (const float Height : {30.f, 80.f, 130.f})
        {
            // Include the protruding baton and a margin for the final stopping distance.
            const float Edge = Height == 80.f ? 105.f : 75.f;
            for (const float Offset : {0.f, -45.f, 45.f, -Edge, Edge})
            {
                const FVector Sample = Ground + FVector(0, 0, Height) + Side * Offset;
                if (!Query.World->LineTraceTestByChannel(Eye, Sample, ECC_Visibility, Params)) return false;
            }
        }
        return true;
    };
    // Проверяем укрытие от игрока и путь робота к каждой точке.
    for (FEnvQueryInstance::ItemIterator It(this, Query); It; ++It)
    {
        const FVector Ground = GetItemLocation(Query, It.GetIndex());
        const float Distance = FVector::Dist2D(Ground, Robot->GetActorLocation());
        auto* Path = Distance < 1800.f && IsHidden(Ground) ? UNavigationSystemV1::FindPathToLocationSynchronously(Query.World,
            Robot->GetActorLocation(), Ground, Robot) : nullptr;
        // Неполный путь не подходит; среди доступных точек выше оценка у короткого маршрута.
        const bool Reachable = Path && Path->IsValid() && !Path->IsPartial();
        const float Score = Reachable && Distance > 120.f ? FMath::Clamp(1.f - Path->GetPathLength() / 3000.f, 0.02f, 1.f) : 0.f;
        It.SetScore(TestPurpose, FilterType, Score, 0.01f, 1.f);
    }
}
