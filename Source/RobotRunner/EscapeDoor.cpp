#include "EscapeDoor.h"
#include "RunnerGameMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "NavModifierComponent.h"
#include "NavAreas/NavArea_Null.h"
#include "NavAreas/NavArea_Default.h"

AEscapeDoor::AEscapeDoor()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Panel=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorPanel")); Panel->SetupAttachment(RootComponent);
    Panel->SetMobility(EComponentMobility::Movable);
    Panel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Models/SM_Box.SM_Box")));
    Panel->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Panels.M_Panels")));
    Panel->SetRelativeLocation(FVector(0,0,140)); Panel->SetRelativeScale3D(FVector(0.22f,3.3f,2.8f));
    Panel->SetCollisionProfileName(TEXT("BlockAll")); Panel->SetCanEverAffectNavigation(false);
    Navigation=CreateDefaultSubobject<UNavModifierComponent>(TEXT("DoorNavigation"));
    Navigation->FailsafeExtent=FVector(50,165,180);
    Navigation->SetAreaClass(UNavArea_Null::StaticClass());
}
void AEscapeDoor::BeginPlay()
{
    Super::BeginPlay(); SetActorTickEnabled(false);
}
void AEscapeDoor::Open()
{
    auto* Mode=GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    if (bOpen || !Mode || Mode->bRoundFinished) return;
    if (!Mode->bHasKey)
    {
        Mode->Notice=TEXT("Find the key in the north security room."); Mode->NoticeUntil=GetWorld()->GetTimeSeconds()+3.f;
        return;
    }
    bOpen=true; SetActorTickEnabled(true);
}
void AEscapeDoor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    OpenAmount=FMath::Min(1.f,OpenAmount+DeltaTime);
    Panel->SetRelativeLocation(FVector(0,0,140+OpenAmount*310));
    if (OpenAmount>=1.f) { Navigation->SetAreaClass(UNavArea_Default::StaticClass()); SetActorTickEnabled(false); }
}
