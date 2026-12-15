#include "GuardRobot.h"
#include "GuardController.h"
#include "RunnerGameMode.h"
#include "RunnerCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Perception/AISense_Touch.h"

AGuardRobot::AGuardRobot()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.025f;
    GetCapsuleComponent()->InitCapsuleSize(38.f, 80.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0, 540, 0);
    GetCharacterMovement()->bUseRVOAvoidance = true;
    GetCharacterMovement()->AvoidanceConsiderationRadius = 250.f;
    bUseControllerRotationYaw = false;
    AIControllerClass = AGuardController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Game/Models/SM_Box.SM_Box"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Game/Models/SM_Cylinder.SM_Cylinder"));
    auto Part = [this](const TCHAR* Name, UStaticMesh* Shape, FVector Position, FVector Scale)
    {
        auto* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Component->SetupAttachment(GetCapsuleComponent());
        Component->SetStaticMesh(Shape);
        Component->SetRelativeLocation(Position);
        Component->SetRelativeScale3D(Scale);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCanEverAffectNavigation(false);
        return Component;
    };
    Body = Part(TEXT("Body"), Cube.Object, FVector(0, 0, -10), FVector(0.64f, 0.62f, 0.72f));
    Head = Part(TEXT("Head"), Cube.Object, FVector(0, 0, 43), FVector(0.62f, 0.62f, 0.36f));
    Visor = Part(TEXT("Visor"), Cube.Object, FVector(32, 0, 44), FVector(0.06f, 0.47f, 0.12f));
    Baton = Part(TEXT("ShockBaton"), Cube.Object, FVector(32, -44, 0), FVector(0.65f, 0.075f, 0.075f));
    Trim.Add(Part(TEXT("Chassis"), Cube.Object, FVector(0, 0, -47), FVector(0.80f, 0.64f, 0.14f)));
    Trim.Add(Part(TEXT("Neck"), Cylinder.Object, FVector(0, 0, 26), FVector(0.22f, 0.22f, 0.14f)));
    Trim.Add(Part(TEXT("ChestPanel"), Cube.Object, FVector(33, 0, -6), FVector(0.03f, 0.40f, 0.36f)));
    Trim.Add(Part(TEXT("BatonMount"), Cube.Object, FVector(0, -41, -2), FVector(0.24f, 0.18f, 0.27f)));
    Trim.Add(Part(TEXT("Antenna"), Cylinder.Object, FVector(-16, 18, 75), FVector(0.045f, 0.045f, 0.32f)));
    for (int32 Side = 0; Side < 2; ++Side)
    {
        auto* Wheel = Part(Side == 0 ? TEXT("LeftWheel") : TEXT("RightWheel"), Cylinder.Object,
            FVector(0, Side == 0 ? -35.f : 35.f, -54), FVector(0.48f, 0.48f, 0.15f));
        Wheel->SetRelativeRotation(FRotator(0, 0, 90));
        Wheels.Add(Wheel);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> RobotMaterial(TEXT("/Game/Materials/M_Robot.M_Robot"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MetalMaterial(TEXT("/Game/Materials/M_Metal.M_Metal"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> LightMaterial(TEXT("/Game/Materials/M_Indicator.M_Indicator"));
    Body->SetMaterial(0, RobotMaterial.Object);
    Head->SetMaterial(0, RobotMaterial.Object);
    Visor->SetMaterial(0, LightMaterial.Object);
    Baton->SetMaterial(0, LightMaterial.Object);
    for (auto* Component : Trim) Component->SetMaterial(0, MetalMaterial.Object);
    for (auto* Wheel : Wheels) Wheel->SetMaterial(0, MetalMaterial.Object);

    StateLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StateLabel"));
    StateLabel->SetupAttachment(GetCapsuleComponent());
    StateLabel->SetRelativeLocation(FVector(0, 0, 118));
    StateLabel->SetHorizontalAlignment(EHTA_Center);
    StateLabel->SetWorldSize(22.f);
    StateLabel->SetText(FText::FromString(TEXT("PATROL")));
}

void AGuardRobot::ApplyDifficulty(int32 Level)
{
    if (bDifficultyApplied) return;
    bDifficultyApplied = true;
    const int32 Step = FMath::Clamp(Level, 1, 3) - 1;
    PatrolSpeed *= 1.f + 0.15f * Step;
    if (Step == 2)
        ChaseSpeed = GetDefault<ARunnerCharacter>()->GetCharacterMovement()->MaxWalkSpeed;
    else
        ChaseSpeed *= 1.f + 0.11f * Step;
    SightRange *= 1.f + 0.15f * Step;
    HearingRange *= 1.f + 0.25f * Step;
    SearchWait += Step;
    const float DamageScale[] = {1.f, 2.f, 4.f};
    AttackDamage *= DamageScale[Step];
}

void AGuardRobot::BeginPlay()
{
    Super::BeginPlay();
    GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &AGuardRobot::Bumped);
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Indicator.M_Indicator")))
    {
        Indicator = UMaterialInstanceDynamic::Create(Material, this);
        Visor->SetMaterial(0, Indicator);
        Baton->SetMaterial(0, Indicator);
    }
    ShowState(TEXT("PATROL"), FLinearColor(0.2f, 0.8f, 1.f));
}

void AGuardRobot::ShowState(const FString& Name, const FLinearColor& Color)
{
    StateLabel->SetText(FText::FromString(FString::Printf(TEXT("%02d / %s"), GuardId, *Name)));
    StateLabel->SetTextRenderColor(Color.ToFColor(true));
    if (Indicator) Indicator->SetVectorParameterValue(TEXT("Color"), Color * 6.f);
}

void AGuardRobot::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
        StateLabel->SetWorldRotation((Camera->GetCameraLocation() - StateLabel->GetComponentLocation()).Rotation());
    for (auto* Wheel : Wheels) Wheel->AddLocalRotation(FRotator(0, GetVelocity().Size2D() * DeltaTime * 2.4f, 0));
    const float Age = GetWorld()->GetTimeSeconds() - AttackStarted;
    float Reach = 0.f;
    if (Age >= 0.f && Age < AttackWindup) Reach = -12.f * (Age / AttackWindup);
    else if (Age < AttackWindup + 0.20f) Reach = 48.f * (1.f - (Age - AttackWindup) / 0.20f);
    Baton->SetRelativeLocation(FVector(32 + Reach, -44, 0));
    Baton->SetRelativeRotation(FRotator(Reach < 0.f ? -Reach * 3.f : 0.f, 0, 0));
}

void AGuardRobot::DisableRobot()
{
    if (bDisabled) return;
    bDisabled = true;
    if (auto* Brain = Cast<AGuardController>(GetController())) Brain->StopForDisable();
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShowState(TEXT("OFFLINE"), FLinearColor(0.12f,0.15f,0.15f));
    const float Yaw = GetActorRotation().Yaw;
    SetActorRotation(FRotator(0,Yaw,75));
    FVector P=GetActorLocation(); P.Z=45.f; SetActorLocation(P);
    if (auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>()) Mode->CheckVictory();
}
void AGuardRobot::Bumped(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult&)
{
    if (bDisabled || !Cast<ARunnerCharacter>(Other) || !GetController()) return;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now - LastTouchTime < 1.f) return;
    LastTouchTime = Now;
    UAISense_Touch::ReportTouchEvent(this, GetController(), Other, Other->GetActorLocation());
}
