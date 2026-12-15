#pragma once
#include "CoreMinimal.h"
#include "MassEntityTypes.h"
#include "MassEntityTraitBase.h"
#include "MassProcessor.h"
#include "MassEntityQuery.h"
#include "MassSpawner.h"
#include "MassStateTreeTrait.h"
#include "MassStateTreeTypes.h"
#include "StateTreeLinker.h"
#include "ZoneGraphTypes.h"
#include "ServiceCrowd.generated.h"

class UInstancedStaticMeshComponent;
class UMassSignalSubsystem;

USTRUCT()
struct ROBOTRUNNER_API FServiceRobotFragment : public FMassFragment
{
    GENERATED_BODY()
    FZoneGraphLaneLocation Lane;
    float SideOffset = 0.f;
    float WheelAngle = 0.f;
    float DistanceTravelled = 0.f;
    float StopUntil = 0.f;
    float AvoidanceTime = 0.f;
    int32 VisualIndex = INDEX_NONE;
    int32 Stops = 0;
    bool bMoving = false;
    bool bAtEnd = false;
    bool bCarrying = false;
};

UCLASS(meta=(DisplayName="Service robot movement and appearance"))
class ROBOTRUNNER_API UServiceRobotTrait : public UMassEntityTraitBase
{
    GENERATED_BODY()
protected:
    virtual void BuildTemplate(FMassEntityTemplateBuildContext&, const UWorld&) const override;
};
UCLASS()
class ROBOTRUNNER_API UServiceTreeTrait : public UMassStateTreeTrait
{
    GENERATED_BODY()
public:
    void SetTree(UStateTree* Tree) { StateTree = Tree; }
};
UCLASS()
class ROBOTRUNNER_API UServiceSpawnGenerator : public UMassEntitySpawnDataGeneratorBase
{
    GENERATED_BODY()
public:
    virtual void Generate(UObject&, TConstArrayView<FMassSpawnedEntityType>, int32, FFinishedGeneratingSpawnDataSignature&) const override;
};
UCLASS()
class ROBOTRUNNER_API AServiceCrowdSpawner : public AMassSpawner
{
    GENERATED_BODY()
public:
    AServiceCrowdSpawner();
    virtual void BeginPlay() override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mass") class UMassEntityConfigAsset* ServiceConfig;
    UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Bodies;
    UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Heads;
    UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Visors;
    UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* LeftWheels;
    UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* RightWheels;
    UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* Cargo;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 LiveEntities = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 ActiveStateTrees = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 StopTransitions = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float TotalDistance = 0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float PlayerAvoidanceSeconds = 0.f;
    int32 AddVisual();
    void UpdateVisual(int32 Index, const FTransform&, float WheelAngle, bool Carrying);
};
UCLASS()
class ROBOTRUNNER_API UServiceRobotProcessor : public UMassProcessor
{
    GENERATED_BODY()
public:
    UServiceRobotProcessor();
protected:
    virtual void ConfigureQueries() override;
    virtual void Execute(FMassEntityManager&, FMassExecutionContext&) override;
    FMassEntityQuery Query;
};

USTRUCT()
struct ROBOTRUNNER_API FServiceTaskData
{
    GENERATED_BODY()
};
USTRUCT(meta=(DisplayName="Cargo cart - follow delivery lane"))
struct ROBOTRUNNER_API FServiceMoveTask : public FMassStateTreeTaskBase
{
    GENERATED_BODY()
    using FInstanceDataType = FServiceTaskData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
    virtual bool Link(FStateTreeLinker&) override;
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext&, const FStateTreeTransitionResult&) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext&, float) const override;
    TStateTreeExternalDataHandle<FServiceRobotFragment> RobotHandle;
};
USTRUCT(meta=(DisplayName="Cargo cart - load or unload parcel"))
struct ROBOTRUNNER_API FServiceStopTask : public FMassStateTreeTaskBase
{
    GENERATED_BODY()
    using FInstanceDataType = FServiceTaskData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
    virtual bool Link(FStateTreeLinker&) override;
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext&, const FStateTreeTransitionResult&) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext&, float) const override;
    TStateTreeExternalDataHandle<FServiceRobotFragment> RobotHandle;
    TStateTreeExternalDataHandle<UMassSignalSubsystem> SignalHandle;
};
