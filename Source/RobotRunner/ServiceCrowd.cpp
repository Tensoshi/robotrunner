#include "ServiceCrowd.h"
#include "RunnerGameMode.h"
#include "RunnerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "MassCommonFragments.h"
#include "MassEntityTemplateRegistry.h"
#include "MassEntityManager.h"
#include "MassExecutionContext.h"
#include "MassEntityConfigAsset.h"
#include "MassSpawnLocationProcessor.h"
#include "MassSignalSubsystem.h"
#include "MassStateTreeExecutionContext.h"
#include "MassStateTreeFragments.h"
#include "ZoneGraphSubsystem.h"
#include "Materials/MaterialInterface.h"

void UServiceRobotTrait::BuildTemplate(FMassEntityTemplateBuildContext& Build, const UWorld&) const
{
    Build.AddFragment<FTransformFragment>();
    Build.AddFragment<FServiceRobotFragment>();
    Build.AddFragment<FAgentRadiusFragment>();
}
void UServiceSpawnGenerator::Generate(UObject& Owner, TConstArrayView<FMassSpawnedEntityType> Types,
    int32 Count, FFinishedGeneratingSpawnDataSignature& Finished) const
{
    TArray<FMassEntitySpawnDataGeneratorResult> Results;
    BuildResultsFromEntityTypes(Count, Types, Results);
    auto* Zones = Owner.GetWorld()->GetSubsystem<UZoneGraphSubsystem>();
    TArray<FZoneGraphLaneHandle> Lanes;
    FZoneGraphTagFilter Filter;
    Filter.AnyTags = FZoneGraphTagMask(1);
    if (Zones) Zones->FindOverlappingLanes(FBox(FVector(1100, 4500, -100), FVector(3200, 6600, 500)), Filter, Lanes);
    for (auto& Result : Results)
    {
        Result.SpawnData.InitializeAs<FMassTransformsSpawnData>();
        auto& Data = Result.SpawnData.GetMutable<FMassTransformsSpawnData>();
        Data.bRandomize = false;
        Result.SpawnDataProcessor = UMassSpawnLocationProcessor::StaticClass();
        for (int32 I = 0; I < Result.NumEntities && !Lanes.IsEmpty(); ++I)
        {
            const int32 LaneIndex = I % Lanes.Num();
            float Length = 0.f;
            Zones->GetLaneLength(Lanes[LaneIndex], Length);
            const int32 LaneCount = (Result.NumEntities - 1 - LaneIndex) / Lanes.Num() + 1;
            FZoneGraphLaneLocation Location;
            Zones->CalculateLocationAlongLane(Lanes[LaneIndex], Length * ((I / Lanes.Num()) + 0.3f) / LaneCount, Location);
            Data.Transforms.Add(FTransform(Location.Direction.Rotation(), Location.Position));
        }
        if (Lanes.IsEmpty()) Result.NumEntities = 0;
    }
    Finished.Execute(Results);
}
AServiceCrowdSpawner::AServiceCrowdSpawner()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Count = 6;
    bAutoSpawnOnBeginPlay = true;
    auto Make = [this](const TCHAR* Name, const TCHAR* Shape, const TCHAR* Material)
    {
        auto* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        C->SetupAttachment(RootComponent);
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape));
        C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Material));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        return C;
    };
    Bodies = Make(TEXT("Bodies"), TEXT("/Game/Models/SM_Box.SM_Box"), TEXT("/Game/Materials/M_Robot.M_Robot"));
    Heads = Make(TEXT("Heads"), TEXT("/Game/Models/SM_Box.SM_Box"), TEXT("/Game/Materials/M_Robot.M_Robot"));
    Visors = Make(TEXT("Visors"), TEXT("/Game/Models/SM_Box.SM_Box"), TEXT("/Game/Materials/M_ExitLight.M_ExitLight"));
    LeftWheels = Make(TEXT("LeftWheels"), TEXT("/Game/Models/SM_Cylinder.SM_Cylinder"), TEXT("/Game/Materials/M_Metal.M_Metal"));
    RightWheels = Make(TEXT("RightWheels"), TEXT("/Game/Models/SM_Cylinder.SM_Cylinder"), TEXT("/Game/Materials/M_Metal.M_Metal"));
    Cargo = Make(TEXT("Cargo"), TEXT("/Game/Models/SM_Box.SM_Box"), TEXT("/Game/Materials/M_Crate.M_Crate"));
    Heads->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Metal.M_Metal")));
    FMassSpawnDataGenerator Generator;
    Generator.GeneratorInstance = CreateDefaultSubobject<UServiceSpawnGenerator>(TEXT("ZoneGraphSpawn"));
    SpawnDataGenerators.Add(Generator);
}
void AServiceCrowdSpawner::BeginPlay()
{
    if (ServiceConfig)
    {
        EntityTypes.Reset();
        FMassSpawnedEntityType Type;
        Type.EntityConfig = ServiceConfig;
        EntityTypes.Add(Type);
    }
    Super::BeginPlay();
}
int32 AServiceCrowdSpawner::AddVisual()
{
    const FTransform Empty(FVector(0, 0, -10000));
    const int32 Index = Bodies->AddInstance(Empty, true);
    Heads->AddInstance(Empty, true); Visors->AddInstance(Empty, true);
    LeftWheels->AddInstance(Empty, true); RightWheels->AddInstance(Empty, true); Cargo->AddInstance(Empty,true);
    return Index;
}
void AServiceCrowdSpawner::UpdateVisual(int32 Index, const FTransform& World, float Wheel, bool Carrying)
{
    auto Set = [Index, &World](UInstancedStaticMeshComponent* Mesh, FVector Position, FVector Scale, FRotator Rotation = FRotator(0, 0, 0))
    {
        FTransform Local(Rotation, Position, Scale);
        Mesh->UpdateInstanceTransform(Index, Local * World, true, true, false);
    };
    Set(Bodies, FVector(0,0,37), FVector(0.72f,0.65f,0.32f));
    Set(Heads, FVector(0,0,60), FVector(0.94f,0.78f,0.10f));
    Set(Visors, FVector(37,0,42), FVector(0.035f,0.24f,0.06f));
    Set(Cargo, FVector(0,0,Carrying?91.f:-10000.f), FVector(0.60f,0.50f,0.52f));
    const FRotator Spin = (FRotator(0, 0, 90).Quaternion() * FRotator(0, Wheel, 0).Quaternion()).Rotator();
    Set(LeftWheels, FVector(0, -31, 24), FVector(0.44f, 0.44f, 0.12f), Spin);
    Set(RightWheels, FVector(0, 31, 24), FVector(0.44f, 0.44f, 0.12f), Spin);
}
UServiceRobotProcessor::UServiceRobotProcessor() : Query(*this)
{
    bAutoRegisterWithProcessingPhases = true;
    bRequiresGameThreadExecution = true;
    ExecutionFlags = (int32)EProcessorExecutionFlags::All;
    ProcessingPhase = EMassProcessingPhase::PrePhysics;
}
void UServiceRobotProcessor::ConfigureQueries()
{
    Query.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadWrite);
    Query.AddRequirement<FServiceRobotFragment>(EMassFragmentAccess::ReadWrite);
    Query.AddRequirement<FMassStateTreeInstanceFragment>(EMassFragmentAccess::ReadOnly);
}
void UServiceRobotProcessor::Execute(FMassEntityManager& Manager, FMassExecutionContext& Context)
{
    auto* World = Manager.GetWorld();
    auto* Zones = World->GetSubsystem<UZoneGraphSubsystem>();
    auto* Signals = World->GetSubsystem<UMassSignalSubsystem>();
    AServiceCrowdSpawner* Spawner = nullptr;
    for (TActorIterator<AServiceCrowdSpawner> It(World); It; ++It) { Spawner = *It; break; }
    const auto* Mode = World->GetAuthGameMode<ARunnerGameMode>();
    auto* Player = UGameplayStatics::GetPlayerPawn(World, 0);
    if (!Zones || !Signals || !Spawner || !Mode) return;
    const float Delta = Context.GetDeltaTimeSeconds();
    const float Now = World->GetTimeSeconds();
    Spawner->LiveEntities = 0; Spawner->ActiveStateTrees = 0; Spawner->TotalDistance = 0;
    Spawner->StopTransitions = 0; Spawner->PlayerAvoidanceSeconds = 0;
    Query.ForEachEntityChunk(Manager, Context, [&](FMassExecutionContext& Chunk)
    {
        auto Transforms = Chunk.GetMutableFragmentView<FTransformFragment>();
        auto Robots = Chunk.GetMutableFragmentView<FServiceRobotFragment>();
        const auto Trees = Chunk.GetFragmentView<FMassStateTreeInstanceFragment>();
        TArray<FVector> Positions;
        for (const auto& T : Transforms) Positions.Add(T.GetTransform().GetLocation());
        for (int32 I = 0; I < Chunk.GetNumEntities(); ++I)
        {
            auto& R = Robots[I];
            auto& T = Transforms[I].GetMutableTransform();
            ++Spawner->LiveEntities;
            if (Trees[I].InstanceHandle.IsValid()) ++Spawner->ActiveStateTrees;
            if (R.VisualIndex == INDEX_NONE) R.VisualIndex = Spawner->AddVisual();
            if (!R.Lane.IsValid())
            {
                float Dist = 0;
                FZoneGraphTagFilter Filter; Filter.AnyTags = FZoneGraphTagMask(1);
                Zones->FindNearestLane(FBox::BuildAABB(T.GetLocation(), FVector(500, 500, 300)), Filter, R.Lane, Dist);
            }
            if (!Mode->bRoundFinished && R.Lane.IsValid() && R.bMoving)
            {
                float Length = 0; Zones->GetLaneLength(R.Lane.LaneHandle, Length);
                if (R.Lane.DistanceAlongLane >= Length - 2.f)
                {
                    R.bAtEnd = true;
                    R.bMoving = false;
                    Signals->SignalEntity(UE::Mass::Signals::NewStateTreeTaskRequired, Chunk.GetEntity(I));
                }
                else
                {
                    const FVector Old = T.GetLocation();
                    FVector Right = FVector::CrossProduct(FVector::UpVector, R.Lane.Direction).GetSafeNormal();
                    float WantedSide = 0.f;
                    bool NearPlayer = false;
                    if (Player && FMath::Abs(Player->GetActorLocation().Z - Old.Z) < 220.f)
                    {
                        const FVector ToPlayer = Player->GetActorLocation() - R.Lane.Position;
                        if (ToPlayer.Size2D() < 280.f && FVector::DotProduct(ToPlayer, R.Lane.Direction) > -100.f)
                        {
                            const float Side = FVector::DotProduct(ToPlayer, Right);
                            WantedSide = Side >= 0.f ? -125.f : 125.f;
                            NearPlayer = true;
                        }
                    }
                    R.SideOffset = FMath::FInterpConstantTo(R.SideOffset, WantedSide, Delta, 210.f);
                    FZoneGraphLaneLocation Next;
                    Zones->CalculateLocationAlongLane(R.Lane.LaneHandle,
                        FMath::Min(Length, R.Lane.DistanceAlongLane + 125.f * Delta), Next);
                    FVector Position = Next.Position + Right * R.SideOffset;
                    bool Clear = true;
                    if (Player && FMath::Abs(Player->GetActorLocation().Z - Position.Z) < 220.f &&
                        FVector::Dist2D(Position, Player->GetActorLocation()) < 100.f) Clear = false;
                    for (int32 J = 0; J < Positions.Num(); ++J)
                        if (J != I && FVector::Dist2D(Position, Positions[J]) < 78.f) Clear = false;
                    if (Clear)
                    {
                        R.Lane = Next;
                        T.SetLocation(Position);
                        T.SetRotation(FMath::RInterpTo(T.Rotator(), Next.Direction.Rotation(), Delta, 6.f).Quaternion());
                        const float Travel = FVector::Dist2D(Old, Position);
                        R.DistanceTravelled += Travel;
                        R.WheelAngle += Travel * 2.5f;
                    }
                    if (NearPlayer) R.AvoidanceTime += Delta;
                }
            }
            Spawner->TotalDistance += R.DistanceTravelled;
            Spawner->StopTransitions += R.Stops;
            Spawner->PlayerAvoidanceSeconds += R.AvoidanceTime;
            Spawner->UpdateVisual(R.VisualIndex, T, R.WheelAngle, R.bCarrying);
        }
    });
}
bool FServiceMoveTask::Link(FStateTreeLinker& Linker) { Linker.LinkExternalData(RobotHandle); return true; }
EStateTreeRunStatus FServiceMoveTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
    auto& Robot = Context.GetExternalData(RobotHandle);
    if (Robot.bAtEnd && Robot.Lane.IsValid())
    {
        auto* Zones = Context.GetWorld()->GetSubsystem<UZoneGraphSubsystem>();
        FZoneGraphLinkedLane Next;
        if (Zones && Zones->GetFirstLinkedLane(Robot.Lane.LaneHandle, EZoneLaneLinkType::Outgoing,
            EZoneLaneLinkFlags::None, EZoneLaneLinkFlags::None, Next))
            Zones->CalculateLocationAlongLane(Next.DestLane, 0.f, Robot.Lane);
    }
    Robot.bAtEnd = false; Robot.bMoving = true;
    return EStateTreeRunStatus::Running;
}
EStateTreeRunStatus FServiceMoveTask::Tick(FStateTreeExecutionContext& Context, float) const
{
    return Context.GetExternalData(RobotHandle).bAtEnd ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}
bool FServiceStopTask::Link(FStateTreeLinker& Linker)
{
    Linker.LinkExternalData(RobotHandle); Linker.LinkExternalData(SignalHandle); return true;
}
EStateTreeRunStatus FServiceStopTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
    auto& Robot = Context.GetExternalData(RobotHandle);
    Robot.bMoving = false;
    ++Robot.Stops;
    Robot.StopUntil = Context.GetWorld()->GetTimeSeconds() + 1.5f;
    auto& Signals = Context.GetExternalData(SignalHandle);
    const auto& Mass = static_cast<FMassStateTreeExecutionContext&>(Context);
    Signals.DelaySignalEntity(UE::Mass::Signals::StandTaskFinished, Mass.GetEntity(), 1.5f);
    return EStateTreeRunStatus::Running;
}
EStateTreeRunStatus FServiceStopTask::Tick(FStateTreeExecutionContext& Context, float) const
{
    auto& Robot = Context.GetExternalData(RobotHandle);
    if (Context.GetWorld()->GetTimeSeconds() < Robot.StopUntil) return EStateTreeRunStatus::Running;
    Robot.bCarrying = !Robot.bCarrying;
    return EStateTreeRunStatus::Succeeded;
}
