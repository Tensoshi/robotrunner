#include "RunnerCharacter.h"
#include "RunnerGameMode.h"
#include "EscapeDoor.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "NavigationSystem.h"
#include "Perception/AISense_Hearing.h"
#include "Sound/SoundBase.h"
#include "GuardRobot.h"
#include "GuardController.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ARunnerCharacter::ARunnerCharacter()
{
    PrimaryActorTick.bCanEverTick = false;
    GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(GetCapsuleComponent());
    Camera->SetRelativeLocation(FVector(0, 0, 64));
    Camera->bUsePawnControlRotation = true;
    Camera->FieldOfView = 90.f;
    ViewBanana = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Banana"));
    ViewBanana->SetupAttachment(Camera);
    ViewBanana->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ViewBanana->SetCanEverAffectNavigation(false);
    ViewBanana->SetOnlyOwnerSee(true);
    ViewBanana->SetCastShadow(false);
    ViewBanana->SetVisibility(false);
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->MaxWalkSpeed = 420.f;
}

void ARunnerCharacter::BeginPlay()
{
    Super::BeginPlay();
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (Mode && Mode->Difficulty >= 2) LureCooldown *= 2.f;
    if (FParse::Param(FCommandLine::Get(), TEXT("PresentationStealth"))) TogglePresentationStealth();
}

void ARunnerCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis("MoveForward", this, &ARunnerCharacter::MoveForward);
    Input->BindAxis("MoveRight", this, &ARunnerCharacter::MoveRight);
    Input->BindAxis("Turn", this, &APawn::AddControllerYawInput);
    Input->BindAxis("LookUp", this, &APawn::AddControllerPitchInput);
    Input->BindAction("PlaceLure", IE_Pressed, this, &ARunnerCharacter::PlaceLure);
    Input->BindAction("FireBanana", IE_Pressed, this, &ARunnerCharacter::FireBanana);
    Input->BindAction("Interact", IE_Pressed, this, &ARunnerCharacter::Interact);
    Input->BindAction("Restart", IE_Pressed, this, &ARunnerCharacter::RestartRound).bExecuteWhenPaused = true;
    Input->BindAction("Pause", IE_Pressed, this, &ARunnerCharacter::TogglePause).bExecuteWhenPaused = true;
    Input->BindAction("GuardDebug", IE_Pressed, this, &ARunnerCharacter::ToggleGuardStates).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::F4, IE_Pressed, this, &ARunnerCharacter::TogglePresentationStealth);
    Input->BindKey(EKeys::F5, IE_Pressed, this, &ARunnerCharacter::ToggleCargoRoutes);
    Input->BindAction("Quit", IE_Pressed, this, &ARunnerCharacter::Quit).bExecuteWhenPaused = true;
    Input->BindAction("NextRound", IE_Pressed, this, &ARunnerCharacter::NextRound).bExecuteWhenPaused = true;
    Input->BindAction("Easy", IE_Pressed, this, &ARunnerCharacter::Easy).bExecuteWhenPaused = true;
    Input->BindAction("Normal", IE_Pressed, this, &ARunnerCharacter::Normal).bExecuteWhenPaused = true;
    Input->BindAction("Hard", IE_Pressed, this, &ARunnerCharacter::Hard).bExecuteWhenPaused = true;
}

bool ARunnerCharacter::CanMove() const
{
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    return Mode && !Mode->bRoundFinished && !bReloading && !UGameplayStatics::IsGamePaused(this);
}

void ARunnerCharacter::MoveForward(float Value)
{
    if (CanMove()) AddMovementInput(GetActorForwardVector(), Value);
}

void ARunnerCharacter::MoveRight(float Value)
{
    if (CanMove()) AddMovementInput(GetActorRightVector(), Value);
}

float ARunnerCharacter::GetLureWait() const
{
    return FMath::Max(0.f, NextLureTime - GetWorld()->GetTimeSeconds());
}

bool ARunnerCharacter::FindLurePoint(FVector& Point) const
{
    const FVector Start = Camera->GetComponentLocation();
    FHitResult Hit;
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(this);
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Start,
        Start + GetControlRotation().Vector() * LureRange, ECC_Visibility, Query)) return false;
    // Only the marked floor accepts a lure. A crate top is not a floor.
    if (!Hit.GetActor() || !Hit.GetActor()->ActorHasTag(TEXT("LureSurface")) || Hit.ImpactNormal.Z < 0.8f) return false;
    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation Ground;
    if (!Nav || !Nav->ProjectPointToNavigation(Hit.ImpactPoint, Ground, FVector(35, 35, 50))) return false;
    if (FMath::Abs(Ground.Location.Z - Hit.ImpactPoint.Z) > 30.f ||
        FVector::Dist2D(Ground.Location, Hit.ImpactPoint) > 35.f) return false;
    Point = Ground.Location;
    return true;
}

void ARunnerCharacter::PlaceLure()
{
    if (!CanMove() || GetLureWait() > 0.f) return;
    FVector Ground;
    if (!FindLurePoint(Ground)) return;
    auto* Lure = GetWorld()->SpawnActor<AStaticMeshActor>(Ground + FVector(0, 0, 12), FRotator::ZeroRotator);
    if (!Lure) return;
    auto* LureMesh = Lure->GetStaticMeshComponent();
    LureMesh->SetMobility(EComponentMobility::Movable);
    LureMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/SM_Sphere.SM_Sphere")));
    LureMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LureMesh->SetCanEverAffectNavigation(false);
    LureMesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Lure.M_Lure")));
    Lure->SetActorScale3D(FVector(0.22f));
    Lure->Tags.Add(TEXT("Lure"));
    Lure->SetLifeSpan(5.f);
    NextLureTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, LureCooldown);
    UAISense_Hearing::ReportNoiseEvent(GetWorld(), Ground, 1.f, this, 1800.f, TEXT("Lure"));
    if (auto* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/LureBeep.LureBeep")))
        UGameplayStatics::PlaySoundAtLocation(this, Sound, Ground, 0.35f);
}

AEscapeDoor* ARunnerCharacter::FindDoor() const
{
    FHitResult Hit;
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(this);
    const FVector Start = Camera->GetComponentLocation();
    GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + GetControlRotation().Vector() * 280.f, ECC_Visibility, Query);
    return Cast<AEscapeDoor>(Hit.GetActor());
}

void ARunnerCharacter::EquipBanana()
{
    auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (!Mode || Mode->bRoundFinished) return;
    Mode->bHasBanana = true;
    auto* BananaMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Banana/SM_Banana.SM_Banana"));
    ViewBanana->SetStaticMesh(BananaMesh);
    if (BananaMesh)
    {
        const float Size = BananaMesh->GetBounds().BoxExtent.GetMax() * 2.f;
        ViewBanana->SetRelativeScale3D(FVector(32.f / FMath::Max(0.001f, Size)));
        ViewBanana->SetRelativeLocation(FVector(42,21,-22));
        ViewBanana->SetRelativeRotation(FRotator(0,-90,-10));
    }
    ViewBanana->SetVisibility(true);
    Mode->Notice = TEXT("Banana acquired. Aim to scare guards, LMB to fire.");
    Mode->NoticeUntil = GetWorld()->GetTimeSeconds() + 4.f;
}
bool ARunnerCharacter::IsAimingAt(const AGuardRobot* Robot, bool CheckSight) const
{
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (!Robot || Robot->bDisabled || !Mode || !Mode->bHasBanana || Mode->bRoundFinished) return false;
    const FVector Start = Camera->GetComponentLocation();
    const FVector ToRobot = Robot->GetActorLocation() + FVector(0,0,20) - Start;
    if (ToRobot.Size() > 3000.f || FVector::DotProduct(ToRobot.GetSafeNormal(), GetControlRotation().Vector()) < 0.93f) return false;
    if (!CheckSight) return true;
    FCollisionQueryParams Query; Query.AddIgnoredActor(this);
    FHitResult Hit;
    return GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+ToRobot,ECC_Visibility,Query) && Hit.GetActor()==Robot;
}
void ARunnerCharacter::FireBanana()
{
    auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    const float Now = GetWorld()->GetTimeSeconds();
    if (!CanMove() || !Mode || !Mode->bHasBanana || Now < NextShotTime) return;
    NextShotTime = Now + 0.35f; ++ShotsFired;
    const FVector Start = Camera->GetComponentLocation();
    const FVector End = Start + GetControlRotation().Vector()*3000.f;
    FCollisionQueryParams Query; Query.AddIgnoredActor(this);
    FHitResult Hit;
    const bool Blocking = GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Query);
    DrawDebugLine(GetWorld(),ViewBanana->GetComponentLocation(),Blocking?Hit.ImpactPoint:End,FColor(255,220,80),false,0.08f,0,2.f);
    if (auto* Bot = Cast<AGuardRobot>(Hit.GetActor()))
        if (!Bot->bDisabled) { ++RobotHits; Bot->DisableRobot(); }
    if (auto* Sound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Audio/LureBeep.LureBeep")))
        UGameplayStatics::PlaySound2D(this,Sound,0.22f,1.8f);
}
void ARunnerCharacter::Interact()
{
    if (CanMove())
        if (auto* Door = FindDoor()) Door->Open();
}

void ARunnerCharacter::ReceiveHit(float Damage)
{
    if (!CanMove() || Damage <= 0.f || bPresentationStealth) return;
    Health = FMath::Clamp(Health - Damage, 0.f, 100.f);
    LastHitTime = GetWorld()->GetTimeSeconds();
    if (auto* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/GuardHit.GuardHit")))
        UGameplayStatics::PlaySound2D(this, Sound, 0.4f);
    if (Health <= 0.f) GetWorld()->GetAuthGameMode<ARunnerGameMode>()->FinishRound(false);
}

void ARunnerCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>()) Mode->FinishRound(false);
    GetCharacterMovement()->DisableMovement(); // Keep input alive so R can restart.
}

void ARunnerCharacter::SelectDifficulty(int32 Level)
{
    if (bReloading) return;
    bReloading = true;
    UGameplayStatics::SetGamePaused(this, false);
    const FString Options = FString::Printf(TEXT("Difficulty=%d"), FMath::Clamp(Level, 1, 3));
    UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true, Options);
}

void ARunnerCharacter::RestartRound()
{
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    SelectDifficulty(Mode ? Mode->Difficulty : 1);
}

void ARunnerCharacter::NextRound()
{
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (Mode && Mode->bRoundFinished && Mode->bWon)
        SelectDifficulty(Mode->Difficulty < 3 ? Mode->Difficulty + 1 : 1);
}

void ARunnerCharacter::ToggleGuardStates()
{
    bShowGuardStates = !bShowGuardStates;
}

void ARunnerCharacter::TogglePresentationStealth()
{
    if (!CanMove()) return;
    bPresentationStealth = !bPresentationStealth;
    UE_LOG(LogTemp, Display, TEXT("RobotRunner: presentation stealth %s"), bPresentationStealth ? TEXT("ON") : TEXT("OFF"));
    if (auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>())
    {
        if (bPresentationStealth) Mode->bLockdown = false;
        Mode->Notice = bPresentationStealth ? TEXT("Presentation stealth ON. Guards cannot track you.") : TEXT("Presentation stealth OFF. Normal AI restored.");
        Mode->NoticeUntil = GetWorld()->GetTimeSeconds() + 3.f;
    }
    for (TActorIterator<AGuardController> It(GetWorld()); It; ++It)
        It->ClearPlayerAwareness();
}

void ARunnerCharacter::ToggleCargoRoutes()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>())
        Mode->bShowCargoRoutes = !Mode->bShowCargoRoutes;
}

void ARunnerCharacter::TogglePause()
{
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (Mode && !Mode->bRoundFinished && !bReloading)
        UGameplayStatics::SetGamePaused(this, !UGameplayStatics::IsGamePaused(this));
}

void ARunnerCharacter::Easy() { SelectDifficulty(1); }
void ARunnerCharacter::Normal() { SelectDifficulty(2); }
void ARunnerCharacter::Hard() { SelectDifficulty(3); }

void ARunnerCharacter::Quit()
{
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (UGameplayStatics::IsGamePaused(this) || (Mode && Mode->bRoundFinished))
        UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()), EQuitPreference::Quit, false);
}
