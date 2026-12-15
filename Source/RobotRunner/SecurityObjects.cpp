#include "SecurityObjects.h"
#include "RunnerCharacter.h"
#include "RunnerGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavModifierComponent.h"
#include "NavAreas/NavArea_Null.h"
#include "NavAreas/NavArea_Default.h"
#include "SmartObjectComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
UStaticMeshComponent* Part(AActor* Owner,const TCHAR* Name,USceneComponent* Parent,
    FVector Position,FVector Scale,const TCHAR* Material,bool Cylinder=false)
{
    auto* Mesh=Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Mesh->SetupAttachment(Parent);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Cylinder?TEXT("/Game/Models/SM_Cylinder.SM_Cylinder"):TEXT("/Game/Models/SM_Box.SM_Box")));
    Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Material));
    Mesh->SetRelativeLocation(Position); Mesh->SetRelativeScale3D(Scale);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    return Mesh;
}
}
URunnerAlarmArea::URunnerAlarmArea()
{
    DefaultCost=4.f; DrawColor=FColor(255,145,30);
}
URunnerDockDefinition::URunnerDockDefinition(const FObjectInitializer& Initializer):Super(Initializer)
{
    auto& Slot=DebugAddSlot(); Slot.Offset=FVector3f(140,0,0); Slot.Rotation=FRotator3f(0,180,0);
    Slot.BehaviorDefinitions.Add(CreateDefaultSubobject<URunnerRechargeBehavior>(TEXT("Recharge")));
}
AAlarmPlate::AAlarmPlate()
{
    PrimaryActorTick.bCanEverTick=true;
    Trigger=CreateDefaultSubobject<UBoxComponent>(TEXT("Contact")); RootComponent=Trigger;
    Trigger->SetBoxExtent(FVector(45,315,12));
    Trigger->SetCollisionProfileName(TEXT("Trigger")); Trigger->SetCanEverAffectNavigation(false);
    Plate=Part(this,TEXT("FloorPanel"),RootComponent,FVector(0,0,1),FVector(0.9f,6.3f,0.02f),TEXT("/Game/Materials/M_Floor.M_Floor"));
    Part(this,TEXT("SeamA"),RootComponent,FVector(-44,0,2),FVector(0.008f,6.3f,0.01f),TEXT("/Game/Materials/M_Metal.M_Metal"));
    Part(this,TEXT("SeamB"),RootComponent,FVector(44,0,2),FVector(0.008f,6.3f,0.01f),TEXT("/Game/Materials/M_Metal.M_Metal"));
    Navigation=CreateDefaultSubobject<UNavModifierComponent>(TEXT("AlarmNavArea"));
    Navigation->FailsafeExtent=FVector(45,315,50);
    Navigation->SetAreaClass(URunnerAlarmArea::StaticClass());
}
void AAlarmPlate::BeginPlay()
{
    Super::BeginPlay();
    Trigger->OnComponentBeginOverlap.AddDynamic(this,&AAlarmPlate::Touched);
    Light=Plate->CreateDynamicMaterialInstance(0);
}
void AAlarmPlate::Touched(UPrimitiveComponent*,AActor* Other,UPrimitiveComponent*,int32,bool,const FHitResult&)
{
    auto* Player=Cast<ARunnerCharacter>(Other);
    auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (!Player || !Mode || Mode->bRoundFinished || Mode->bLockdown) return;
    LastTriggered=GetWorld()->GetTimeSeconds(); ++TriggerCount;
    Mode->TriggerAlarm(Player);
}
void AAlarmPlate::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (Light) Light->SetVectorParameterValue(TEXT("Color"),
        LastTriggered>0.f?FLinearColor(0.45f,0.035f,0.025f):FLinearColor(0.18f,0.205f,0.23f));
}
ASecurityGate::ASecurityGate()
{
    PrimaryActorTick.bCanEverTick=true;
    Blocker=CreateDefaultSubobject<UBoxComponent>(TEXT("GateCollision")); RootComponent=Blocker;
    Blocker->SetBoxExtent(FVector(55,150,145)); Blocker->SetCollisionProfileName(TEXT("BlockAll"));
    Blocker->SetCanEverAffectNavigation(false);
    Panel=Part(this,TEXT("GatePanel"),RootComponent,FVector(0,0,330),FVector(0.55f,3.f,2.9f),TEXT("/Game/Materials/M_Panels.M_Panels"));
    Navigation=CreateDefaultSubobject<UNavModifierComponent>(TEXT("DynamicObstacle"));
    Navigation->FailsafeExtent=FVector(80,180,180);
    Navigation->SetAreaClass(UNavArea_Default::StaticClass());
}
void ASecurityGate::BeginPlay()
{
    Super::BeginPlay(); SetClosed(bOneWay);
    Panel->SetRelativeLocation(FVector(0,0,bOneWay ? 0.f : 330.f));
}
void ASecurityGate::SetClosed(bool Closed)
{
    if (ChangeCount > 0 && bClosed == Closed) return;
    bClosed=Closed; ++ChangeCount;
    Navigation->FailsafeExtent=FVector(80,180,180)*GetActorScale3D().GetAbs();
    Navigation->UpdateNavigationBounds();
    Blocker->SetCollisionEnabled(Closed?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
    Navigation->SetAreaClass(Closed?UNavArea_Null::StaticClass():UNavArea_Default::StaticClass());
    Navigation->RefreshNavigationModifiers();
}
void ASecurityGate::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (Mode && Mode->bRoundFinished) return;
    if (bOneWay)
    {
        if (auto* Player = Cast<ARunnerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        {
            const FVector Local = GetActorTransform().InverseTransformPosition(Player->GetActorLocation());
            const bool InLane = FMath::Abs(Local.Y) < 180.f;
            const bool AtEntry = InLane && (bAllowNegativeX ? (Local.X < -55.f && Local.X > -300.f)
                : (Local.X > 55.f && Local.X < 300.f));
            if (AtEntry) AutoCloseAt = GetWorld()->GetTimeSeconds() + 2.f;
            const bool Crossing = InLane && FMath::Abs(Local.X) < 110.f;
            if (bClosed && AtEntry) SetClosed(false);
            else if (!bClosed && !Crossing && GetWorld()->GetTimeSeconds() > AutoCloseAt) SetClosed(true);
        }
    }
    FVector P=Panel->GetRelativeLocation();
    P.Z=FMath::FInterpConstantTo(P.Z,bClosed?0.f:330.f,DeltaTime,650.f);
    Panel->SetRelativeLocation(P);
}
AAccessKey::AAccessKey()
{
    PrimaryActorTick.bCanEverTick=true;
    Trigger=CreateDefaultSubobject<UBoxComponent>(TEXT("Pickup")); RootComponent=Trigger;
    Trigger->SetBoxExtent(FVector(70,70,120)); Trigger->SetCollisionProfileName(TEXT("Trigger"));
    Trigger->SetCanEverAffectNavigation(false);
    Card=Part(this,TEXT("AccessCard"),RootComponent,FVector(0,0,95),FVector(0.12f,0.65f,0.4f),TEXT("/Game/Materials/M_ExitLight.M_ExitLight"));
}
void AAccessKey::BeginPlay()
{
    Super::BeginPlay(); Trigger->OnComponentBeginOverlap.AddDynamic(this,&AAccessKey::Collected);
}
void AAccessKey::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime); Card->AddLocalRotation(FRotator(0,DeltaTime*55.f,0));
}
void AAccessKey::Collected(UPrimitiveComponent*,AActor* Other,UPrimitiveComponent*,int32,bool,const FHitResult&)
{
    if (Cast<ARunnerCharacter>(Other))
        if (auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>())
            if (!Mode->bRoundFinished)
            {
                Mode->bHasKey=true; Mode->Notice=TEXT("Key acquired. Find the armory in the south-east.");
                Mode->NoticeUntil=GetWorld()->GetTimeSeconds()+4.f; Destroy();
            }
}
ABananaPickup::ABananaPickup()
{
    Trigger=CreateDefaultSubobject<UBoxComponent>(TEXT("Pickup")); RootComponent=Trigger;
    Trigger->SetBoxExtent(FVector(65,65,100)); Trigger->SetCollisionProfileName(TEXT("Trigger"));
    Trigger->SetCanEverAffectNavigation(false);
    Banana=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Banana"));
    Banana->SetupAttachment(RootComponent); Banana->SetRelativeLocation(FVector(0,0,108));
    Banana->SetCollisionEnabled(ECollisionEnabled::NoCollision); Banana->SetCanEverAffectNavigation(false);
}
void ABananaPickup::BeginPlay()
{
    Super::BeginPlay(); Trigger->OnComponentBeginOverlap.AddDynamic(this,&ABananaPickup::Collected);
}
void ABananaPickup::Collected(UPrimitiveComponent*,AActor* Other,UPrimitiveComponent*,int32,bool,const FHitResult&)
{
    auto* Player=Cast<ARunnerCharacter>(Other);
    auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (Player && Mode && Mode->bHasKey && !Mode->bRoundFinished)
    { Player->EquipBanana(); Destroy(); }
}
ARechargeDock::ARechargeDock()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Part(this,TEXT("DockBody"),RootComponent,FVector(0,0,65),FVector(0.6f,1.4f,1.3f),TEXT("/Game/Materials/M_Metal.M_Metal"));
    Part(this,TEXT("DockDisplay"),RootComponent,FVector(32,0,80),FVector(0.03f,0.9f,0.4f),TEXT("/Game/Materials/M_Indicator.M_Indicator"));
    Part(this,TEXT("ChargingPad"),RootComponent,FVector(140,0,3),FVector(1.25f,1.25f,0.05f),TEXT("/Game/Materials/M_Metal.M_Metal"),true);
    SmartObject=CreateDefaultSubobject<USmartObjectComponent>(TEXT("RechargeSmartObject")); SmartObject->SetupAttachment(RootComponent);
}
ACoverPoint::ACoverPoint()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root")); SetActorHiddenInGame(true);
}
