#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EscapeDoor.generated.h"
UCLASS()
class ROBOTRUNNER_API AEscapeDoor : public AActor
{
    GENERATED_BODY()
public:
    AEscapeDoor();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    UFUNCTION(BlueprintCallable) void Open();
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) class UStaticMeshComponent* Panel;
    UPROPERTY(VisibleAnywhere) class UNavModifierComponent* Navigation;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bOpen=false;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) float OpenAmount=0.f;
};
