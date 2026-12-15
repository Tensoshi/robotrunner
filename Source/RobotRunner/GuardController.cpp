#include "GuardController.h"
#include "GuardRobot.h"
#include "RunnerCharacter.h"
#include "RunnerGameMode.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "GuardBrainTasks.h"
#include "BrainComponent.h"
#include "SecurityObjects.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "BehaviorTree/BehaviorTree.h"
#include "Perception/AISenseConfig_Touch.h"
#include "Perception/AISenseConfig_Prediction.h"
#include "Perception/AISense_Touch.h"
#include "Perception/AISense_Prediction.h"

AGuardController::AGuardController()
{
    Senses = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Senses"));
    SetPerceptionComponent(*Senses);
    Sight = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("Sight"));
    Sight->SightRadius = 1100.f;
    Sight->LoseSightRadius = 1300.f;
    Sight->PeripheralVisionAngleDegrees = 65.f;
    Sight->SetMaxAge(2.f);
    Sight->DetectionByAffiliation.bDetectEnemies = true;
    Sight->DetectionByAffiliation.bDetectFriendlies = true;
    Sight->DetectionByAffiliation.bDetectNeutrals = true;
    Hearing = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("Hearing"));
    Hearing->HearingRange = 1100.f;
    Hearing->SetMaxAge(2.f);
    Hearing->DetectionByAffiliation = Sight->DetectionByAffiliation;
    Senses->ConfigureSense(*Sight);
    Senses->ConfigureSense(*Hearing);
    Touch = CreateDefaultSubobject<UAISenseConfig_Touch>(TEXT("Touch"));
    Prediction = CreateDefaultSubobject<UAISenseConfig_Prediction>(TEXT("Prediction"));
    Senses->ConfigureSense(*Touch);
    Senses->ConfigureSense(*Prediction);
    Senses->SetDominantSense(Sight->GetSenseImplementation());
    Senses->OnTargetPerceptionUpdated.AddDynamic(this, &AGuardController::PerceptionUpdated);
}

void AGuardController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (auto* Robot = Cast<AGuardRobot>(InPawn))
    {
        const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
        Robot->ApplyDifficulty(Mode ? Mode->Difficulty : 1);
        Sight->SightRadius = Robot->SightRange;
        Sight->LoseSightRadius = Robot->SightRange + 200.f;
        Hearing->HearingRange = Robot->HearingRange;
        Senses->ConfigureSense(*Sight);
        Senses->ConfigureSense(*Hearing);
        Robot->GetCharacterMovement()->MaxWalkSpeed = Robot->PatrolSpeed;
        ProgressLocation = Robot->GetActorLocation();
    }
    ProgressTime = GetWorld()->GetTimeSeconds();
    if (auto* Robot = Cast<AGuardRobot>(InPawn))
    {
        NextDockTime = GetWorld()->GetTimeSeconds() + 8.f + Robot->GuardId * 3.f;
        if (Robot->GuardId == 2)
            GetWorldTimerManager().SetTimer(InitialDockTimer, this, &AGuardController::BeginShowcaseCharge, 1.f, false);
        if (Robot->GuardBehavior && RunBehaviorTree(Robot->GuardBehavior)) return;
    }
    GetWorldTimerManager().SetTimer(BrainTimer, this, &AGuardController::UpdateBrain, 0.1f, true, 0.5f);
}

void AGuardController::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseDock();
    GetWorldTimerManager().ClearTimer(BrainTimer);
    GetWorldTimerManager().ClearTimer(InitialDockTimer);
    Super::EndPlay(Reason);
}

void AGuardController::CancelAttack()
{
    bAttackPending = false;
    if (auto* Robot = Cast<AGuardRobot>(GetPawn())) Robot->AttackStarted = -100.f;
    ClearFocus(EAIFocusPriority::Gameplay);
}

void AGuardController::PerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
    auto* Player = Cast<ARunnerCharacter>(Actor);
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    const auto* Bot = Cast<AGuardRobot>(GetPawn());
    if (!Player || !Mode || Mode->bRoundFinished || !Bot || Bot->bDisabled || Player->bPresentationStealth) return;
    // Keep the opening charging demonstration predictable even if the player walks nearby.
    if (bShowcaseCharge && State == EGuardState::Recharge) return;
    if (Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>())
    {
        bSeesPlayer = Stimulus.WasSuccessfullySensed();
        if (bSeesPlayer) Target = Player;
        // UpdateBrain is the only place that decides when sight starts/ends a chase.
    }
    else if (Stimulus.Type == UAISense::GetSenseID<UAISense_Touch>() && Stimulus.WasSuccessfullySensed())
    {
        ++TouchCount;
        AlarmUntil = GetWorld()->GetTimeSeconds() + 8.f;
        Target = Player;
        LastKnownLocation = Stimulus.StimulusLocation;
        LastSeenVelocity = Player->GetVelocity();
        PredictedLocation = LastKnownLocation + LastSeenVelocity.GetClampedToMaxSize(420.f) * 0.65f;
        FNavLocation Projected;
        if (auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
            if (Nav->ProjectPointToNavigation(PredictedLocation, Projected)) LastKnownLocation = Projected.Location;
        if (State != EGuardState::Chase) SetGuardState(EGuardState::Search);
        WaitUntil = -1.f;
        StateStarted = GetWorld()->GetTimeSeconds();
        StopMovement();
    }
    else if (Stimulus.Type == UAISense::GetSenseID<UAISense_Prediction>() && Stimulus.WasSuccessfullySensed())
    {
        // Accept predictions only while the target is still visible.
        if (bSeesPlayer && LineOfSightTo(Player))
        {
            PredictedLocation = Stimulus.StimulusLocation;
            ++PredictionCount;
        }
    }
    else if (Stimulus.Type == UAISense::GetSenseID<UAISense_Hearing>() &&
             Stimulus.WasSuccessfullySensed() && !bSeesPlayer && State != EGuardState::Cover && Stimulus.Tag == TEXT("Lure"))
    {
        NoiseLocation = Stimulus.StimulusLocation;
        SetGuardState(EGuardState::Investigate);
        WaitUntil = -1.f;
        StateStarted = GetWorld()->GetTimeSeconds();
        StopMovement();
    }
}

void AGuardController::SetGuardState(EGuardState NewState)
{
    if (State == NewState) return;
    CancelAttack();
    if (NewState != EGuardState::Recharge) { bShowcaseCharge = false; ReleaseDock(); }
    State = NewState;
    WaitUntil = -1.f;
    StateStarted = GetWorld()->GetTimeSeconds();
    ProgressTime = StateStarted;
    StopMovement();
    if (auto* Robot = Cast<AGuardRobot>(GetPawn()))
    {
        ProgressLocation = Robot->GetActorLocation();
        const bool Running = State == EGuardState::Chase || State == EGuardState::Cover || GetWorld()->GetTimeSeconds() < AlarmUntil;
        Robot->GetCharacterMovement()->MaxWalkSpeed = Running ? Robot->ChaseSpeed : Robot->PatrolSpeed;
        Robot->GetCharacterMovement()->bOrientRotationToMovement = State != EGuardState::Chase;
        Robot->GetCharacterMovement()->bUseControllerDesiredRotation = State == EGuardState::Chase;
        switch (State)
        {
        case EGuardState::Patrol: Robot->ShowState(TEXT("PATROL"), FLinearColor(0.2f, 0.8f, 1.f)); break;
        case EGuardState::Investigate: Robot->ShowState(TEXT("CHECK NOISE"), FLinearColor(1.f, 0.7f, 0.1f)); break;
        case EGuardState::Chase: Robot->ShowState(TEXT("CHASE"), FLinearColor(1.f, 0.1f, 0.07f)); break;
        case EGuardState::Search: Robot->ShowState(TEXT("SEARCH"), FLinearColor(1.f, 0.5f, 0.1f)); break;
        case EGuardState::Cover: Robot->ShowState(TEXT("HIDE"), FLinearColor(0.3f, 1.f, 0.5f)); break;
        case EGuardState::Recharge: Robot->ShowState(TEXT("DOCK"), FLinearColor(0.3f, 1.f, 0.5f)); break;
        }
    }
}

void AGuardController::NextPatrolPoint()
{
    auto* Robot = Cast<AGuardRobot>(GetPawn());
    const int32 Count = Robot ? Robot->PatrolPoints.Num() : 0;
    if (Count < 2) PatrolIndex = 0;
    else if (Robot->bBackAndForth)
    {
        if (PatrolIndex + PatrolDirection >= Count || PatrolIndex + PatrolDirection < 0)
            PatrolDirection *= -1;
        PatrolIndex += PatrolDirection;
    }
    else PatrolIndex = (PatrolIndex + 1) % Count;
    StopMovement();
    ProgressTime = GetWorld()->GetTimeSeconds();
    if (GetPawn()) ProgressLocation = GetPawn()->GetActorLocation();
}

void AGuardController::UpdateBrain()
{
    auto* Robot = Cast<AGuardRobot>(GetPawn());
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (!Robot || !Mode || Robot->bDisabled) return;
    if (Mode->bRoundFinished) { CancelAttack(); StopMovement(); return; }
    const float Now = GetWorld()->GetTimeSeconds();
    const FVector Here = Robot->GetActorLocation();
    if (Robot->GuardId == 2 && bShowcaseCharge && DockStarted < 0.f)
        UE_LOG(LogTemp, Display, TEXT("RobotRunner: guard 02 entering charge tick: state=%d distance=%.1f"), int32(State), FVector::Dist2D(Here, DockLocation));
    auto* Player = Cast<ARunnerCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
    bThreatened = !bShowcaseCharge && Player && Player->IsAimingAt(Robot);
    if (bThreatened)
    {
        Target = Player;
        LastKnownLocation = Player->GetActorLocation();
        CancelAttack();
        if (Now >= NextCoverTime) { bNeedsCover = true; NextCoverTime = Now + 0.7f; }
        return;
    }
    bNeedsCover = false;
    const bool Visible = Player && !Player->bPresentationStealth && !bShowcaseCharge &&
        bSeesPlayer && IsValid(Target) && LineOfSightTo(Target);
    if (Visible)
    {
        LastVisibleTime = Now;
        LastKnownLocation = Target->GetActorLocation();
        LastSeenVelocity = Target->GetVelocity();
        if (Now >= NextPredictionTime)
        {
            UAISense_Prediction::RequestControllerPredictionEvent(this, Target, 0.65f);
            NextPredictionTime = Now + 0.4f;
        }
        if (State != EGuardState::Chase) SetGuardState(EGuardState::Chase);
    }
    // A brief turn or occlusion must not flicker Chase/Search. Hidden positions are NOT tracked.
    else if (State == EGuardState::Chase && Now - LastVisibleTime >= 0.45f)
    {
        FNavLocation Projected;
        const FVector Estimate = LastKnownLocation + LastSeenVelocity.GetClampedToMaxSize(420.f) * 0.65f;
        if (auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
            if (Nav->ProjectPointToNavigation(Estimate, Projected)) LastKnownLocation = Projected.Location;
        SetGuardState(EGuardState::Search);
    }

    if (bAttackPending)
    {
        if (Now < AttackResolveTime) return;
        bAttackPending = false;
        // В момент удара снова проверяем цель: игрок мог отойти или скрыться.
        if (Visible && FVector::Dist2D(Here, Target->GetActorLocation()) <= Robot->AttackRange + 20.f &&
            FMath::Abs(Here.Z - Target->GetActorLocation().Z) < 100.f)
            Target->ReceiveHit(Robot->AttackDamage);
        return;
    }
    if (State == EGuardState::Recharge)
    {
        if (Now - StateStarted > (bShowcaseCharge ? 55.f : 14.f)) { SetGuardState(EGuardState::Patrol); return; }
        if (FVector::Dist2D(Here, DockLocation) < 100.f)
        {
            StopMovement();
            if (DockStarted < 0.f)
            {
                auto* Smart = GetWorld()->GetSubsystem<USmartObjectSubsystem>();
                if (!Smart || !Smart->MarkSlotAsOccupied<URunnerRechargeBehavior>(DockClaim))
                {
                    UE_LOG(LogTemp, Warning, TEXT("RobotRunner: Guard %d could not occupy charging slot (claimValid=%d)"), Robot->GuardId, DockClaim.IsValid());
                    SetGuardState(EGuardState::Patrol); return;
                }
                ++DockUses;
                DockStarted = Now;
                Robot->ShowState(TEXT("CHARGING"), FLinearColor(0.2f, 1.f, 0.4f));
                if (bShowcaseCharge) UE_LOG(LogTemp, Display, TEXT("RobotRunner: Guard 02 charging through Smart Object."));
            }
            if (Now - DockStarted >= (bShowcaseCharge ? 45.f : 2.5f))
            {
                if (bShowcaseCharge) UE_LOG(LogTemp, Display, TEXT("RobotRunner: Guard 02 finished charging and resumes patrol."));
                SetGuardState(EGuardState::Patrol);
            }
        }
        else if (GetMoveStatus() != EPathFollowingStatus::Moving) MoveToLocation(DockLocation, 55.f);
        return;
    }
    if (State == EGuardState::Patrol && Now >= NextDockTime && TryDock()) return;
    if (State == EGuardState::Chase)
    {
        if (!Visible) { StopMovement(); ClearFocus(EAIFocusPriority::Gameplay); return; }
        SetFocus(Target);
        if (FVector::Dist2D(Here, LastKnownLocation) <= Robot->AttackRange && Now >= NextAttackTime)
        {
            StopMovement();
            SetFocus(Target);
            Robot->SetActorRotation(FRotator(0, (LastKnownLocation - Here).Rotation().Yaw, 0));
            // Сначала запускаем замах, попадание проверим после задержки.
            Robot->AttackStarted = Now;
            AttackResolveTime = Now + FMath::Max(0.25f, Robot->AttackWindup);
            NextAttackTime = AttackResolveTime + 1.f;
            bAttackPending = true;
            if (auto* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/GuardWindup.GuardWindup")))
                UGameplayStatics::PlaySoundAtLocation(this, Sound, Here, 0.25f);
            return;
        }
        if (GetMoveStatus() != EPathFollowingStatus::Moving) MoveToActor(Target, 40.f);
        return;
    }
    if (FVector::Dist2D(Here, ProgressLocation) > 25.f)
    {
        ProgressLocation = Here;
        ProgressTime = Now;
    }
    if (State == EGuardState::Patrol)
    {
        if (Robot->PatrolPoints.IsEmpty()) { StopMovement(); return; }
        PatrolIndex %= Robot->PatrolPoints.Num();
        AActor* Point = Robot->PatrolPoints[PatrolIndex];
        if (!IsValid(Point) || FVector::Dist2D(Here, Point->GetActorLocation()) < 115.f || Now - ProgressTime > 3.f)
        {
            NextPatrolPoint();
            return;
        }
        if (GetMoveStatus() != EPathFollowingStatus::Moving)
        {
            const auto Result = MoveToLocation(Point->GetActorLocation(), 60.f, true, true, true, false, nullptr, false);
            if (Result == EPathFollowingRequestResult::Failed) NextPatrolPoint();
        }
        return;
    }
    const FVector Goal = State == EGuardState::Search ? LastKnownLocation : NoiseLocation;
    if (FVector::Dist2D(Here, Goal) < 115.f)
    {
        StopMovement();
        if (WaitUntil < 0.f) WaitUntil = Now + Robot->SearchWait;
        Robot->AddActorWorldRotation(FRotator(0, 5.5f, 0));
        if (Now >= WaitUntil) SetGuardState(EGuardState::Patrol);
    }
    else if (Now - StateStarted > 18.f || Now - ProgressTime > 3.f)
        SetGuardState(EGuardState::Patrol);
    else if (GetMoveStatus() != EPathFollowingStatus::Moving)
    {
        const auto Result = MoveToLocation(Goal, 60.f, true, true, true, false, nullptr, false);
        if (Result == EPathFollowingRequestResult::Failed) SetGuardState(EGuardState::Patrol);
    }
}

void AGuardController::ReleaseDock()
{
    if (DockClaim.IsValid())
    {
        if (auto* Smart = GetWorld()->GetSubsystem<USmartObjectSubsystem>())
            if (Smart->MarkSlotAsFree(DockClaim)) ++DockReleases;
        DockClaim = FSmartObjectClaimHandle();
    }
    DockStarted = -1.f;
    NextDockTime = GetWorld()->GetTimeSeconds() + 24.f;
}
bool AGuardController::TryDock()
{
    NextDockTime = GetWorld()->GetTimeSeconds() + 12.f;
    auto* Smart = GetWorld()->GetSubsystem<USmartObjectSubsystem>();
    if (!Smart || !GetPawn()) return false;
    FSmartObjectRequestFilter Filter;
    Filter.BehaviorDefinitionClasses.Add(URunnerRechargeBehavior::StaticClass());
    const auto Found = Smart->FindSmartObject(FSmartObjectRequest(
        FBox::BuildAABB(GetPawn()->GetActorLocation(), FVector(1500, 1500, 300)), Filter), GetPawn());
    if (!Found.IsValid()) return false;
    auto Claim = Smart->MarkSlotAsClaimed(Found.SlotHandle, ESmartObjectClaimPriority::Normal);
    const auto Transform = Smart->GetSlotTransform(Claim);
    if (!Claim.IsValid()) return false;
    if (!Transform.IsSet()) { Smart->MarkSlotAsFree(Claim); return false; }
    auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(),
        GetPawn()->GetActorLocation(), Transform->GetLocation(), GetPawn());
    if (!Path || !Path->IsValid() || Path->IsPartial()) { Smart->MarkSlotAsFree(Claim); return false; }
    SetGuardState(EGuardState::Recharge);
    DockClaim = Claim;
    DockLocation = Transform->GetLocation();
    DockStarted = -1.f;
    ++DockClaims;
    return true;
}
void AGuardController::BeginShowcaseCharge()
{
    auto* Robot = Cast<AGuardRobot>(GetPawn());
    if (!Robot || Robot->bDisabled || Robot->GuardId != 2) return;
    if (!TryDock())
    {
        UE_LOG(LogTemp, Warning, TEXT("RobotRunner: Guard 02 could not claim initial Smart Object dock."));
        return;
    }
    bShowcaseCharge = true;
    const FVector Here = Robot->GetActorLocation();
    Robot->SetActorLocation(FVector(DockLocation.X, DockLocation.Y, Here.Z), false, nullptr, ETeleportType::TeleportPhysics);
    StopMovement();
    UE_LOG(LogTemp, Display, TEXT("RobotRunner: Guard 02 starts on a claimed Smart Object charging pad."));
}

void AGuardController::ClearPlayerAwareness()
{
    bSeesPlayer = false;
    bNeedsCover = false;
    bThreatened = false;
    AlarmUntil = -1.f;
    LastVisibleTime = -100.f;
    LastKnownLocation = FVector::ZeroVector;
    PredictedLocation = FVector::ZeroVector;
    LastSeenVelocity = FVector::ZeroVector;
    Target = nullptr;
    CancelAttack();
    if (State == EGuardState::Chase || State == EGuardState::Search ||
        State == EGuardState::Investigate || State == EGuardState::Cover)
        SetGuardState(EGuardState::Patrol);
    if (auto* Player = Cast<ARunnerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        Senses->ForgetActor(Player);
    Senses->RequestStimuliListenerUpdate();
}

void AGuardController::StopForDisable()
{
    bNeedsCover = false; bThreatened = false;
    CancelAttack(); ReleaseDock(); StopMovement();
    GetWorldTimerManager().ClearTimer(BrainTimer);
    if (GetBrainComponent()) GetBrainComponent()->StopLogic(TEXT("Robot disabled"));
}
namespace
{
    constexpr float CoverAcceptance = 25.f;
    constexpr float CoverArrival = 30.f;
}

void AGuardController::StartCover()
{
    SetGuardState(EGuardState::Cover);
    CoverStarted = -1.f;
    if (auto* Robot = Cast<AGuardRobot>(GetPawn()))
        Robot->ShowState(TEXT("TAKE COVER"), FLinearColor(0.6f,0.5f,1.f));
    ++CoverCount;
    MoveToLocation(CoverLocation, CoverAcceptance, /*bStopOnOverlap=*/false);
}
bool AGuardController::StepCover()
{
    auto* Robot = Cast<AGuardRobot>(GetPawn());
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (!Robot || Robot->bDisabled || !Mode || Mode->bRoundFinished) return true;
    // Once hidden, keep cover while the banana is still pointed in this direction.
    bThreatened = IsValid(Target) && Target->IsAimingAt(Robot,false);
    if (!bThreatened) return true;
    const float Distance = FVector::Dist2D(Robot->GetActorLocation(), CoverLocation);
    const float Now = GetWorld()->GetTimeSeconds();
    // Allow one second to close the last gap before accepting the old radius if blocked.
    if (Distance >= 110.f) CoverStarted = -1.f;
    else if (CoverStarted < 0.f) CoverStarted = Now;
    if (Distance <= CoverArrival || (CoverStarted >= 0.f && Now - CoverStarted >= 1.f))
    {
        StopMovement();
        Robot->ShowState(TEXT("IN COVER"),FLinearColor(0.6f,0.5f,1.f));
        return false;
    }
    if (Now - StateStarted > 9.f) return true;
    if (GetMoveStatus()!=EPathFollowingStatus::Moving) MoveToLocation(CoverLocation, CoverAcceptance, /*bStopOnOverlap=*/false);
    return false;
}
void AGuardController::FinishCover()
{
    bNeedsCover = false; bThreatened = false;
    const auto* Robot=Cast<AGuardRobot>(GetPawn());
    const auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (!Robot || Robot->bDisabled || !Mode || Mode->bRoundFinished) return;
    SetGuardState(EGuardState::Search);
    WaitUntil = -1.f;
}
