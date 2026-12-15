#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "SmartObjectSubsystem.h"
#include "GuardController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
class ARunnerCharacter;

UENUM(BlueprintType)
enum class EGuardState : uint8 { Patrol, Investigate, Chase, Search, Cover, Recharge };

UCLASS()
class ROBOTRUNNER_API AGuardController : public AAIController
{
    GENERATED_BODY()
public:
    AGuardController();
    virtual void OnPossess(APawn* InPawn) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void CancelAttack();
    void StopForDisable();
    void ClearPlayerAwareness();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bThreatened = false;
    void RunBrainStep() { UpdateBrain(); }
    void StartCover();
    bool StepCover();
    void FinishCover();
    ARunnerCharacter* GetThreat() const { return Target; }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bNeedsCover = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector CoverLocation = FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector PredictedLocation = FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 TouchCount = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 PredictionCount = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 CoverCount = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 DockClaims = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 DockUses = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 DockReleases = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot")
    EGuardState State = EGuardState::Patrol;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot")
    FVector LastKnownLocation = FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot")
    bool bSeesPlayer = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot")
    bool bAttackPending = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot")
    int32 PatrolIndex = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot")
    int32 PatrolDirection = 1;
private:
    UPROPERTY()
    UAIPerceptionComponent* Senses;
    UPROPERTY()
    UAISenseConfig_Sight* Sight;
    UPROPERTY()
    UAISenseConfig_Hearing* Hearing;
    UPROPERTY()
    ARunnerCharacter* Target;
    UPROPERTY() class UAISenseConfig_Touch* Touch;
    UPROPERTY() class UAISenseConfig_Prediction* Prediction;
    FSmartObjectClaimHandle DockClaim;
    FVector DockLocation = FVector::ZeroVector;
    FVector LastSeenVelocity = FVector::ZeroVector;
    float NextDockTime = 12.f;
    float DockStarted = -1.f;
    bool bShowcaseCharge = false;
    FTimerHandle InitialDockTimer;
    void BeginShowcaseCharge();
    float NextCoverTime = 0.f;
    float AlarmUntil = -1.f;
    float CoverStarted = -1.f;
    float NextPredictionTime = 0.f;
    void ReleaseDock();
    bool TryDock();
    FTimerHandle BrainTimer;
    FVector NoiseLocation = FVector::ZeroVector;
    FVector ProgressLocation = FVector::ZeroVector;
    float LastVisibleTime = -100.f;
    float WaitUntil = -1.f;
    float StateStarted = 0.f;
    float ProgressTime = 0.f;
    float NextAttackTime = 0.f;
    float AttackResolveTime = 0.f;

    UFUNCTION()
    void PerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);
    void SetGuardState(EGuardState NewState);
    void UpdateBrain();
    void NextPatrolPoint();
};
