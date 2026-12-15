#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NavAreas/NavArea.h"
#include "SmartObjectDefinition.h"
#include "SecurityObjects.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UNavModifierComponent;
class USmartObjectComponent;

UCLASS()
class ROBOTRUNNER_API URunnerAlarmArea : public UNavArea
{
    GENERATED_BODY()
public:
    URunnerAlarmArea();
};

UCLASS()
class ROBOTRUNNER_API URunnerRechargeBehavior : public USmartObjectBehaviorDefinition
{
    GENERATED_BODY()
};

UCLASS()
class ROBOTRUNNER_API URunnerDockDefinition : public USmartObjectDefinition
{
    GENERATED_BODY()
public:
    URunnerDockDefinition(const FObjectInitializer& ObjectInitializer);
};

UCLASS()
class ROBOTRUNNER_API AAlarmPlate : public AActor
{
    GENERATED_BODY()
public:
    AAlarmPlate();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(VisibleAnywhere) UBoxComponent* Trigger;
    UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Plate;
    UPROPERTY(VisibleAnywhere) UNavModifierComponent* Navigation;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float LastTriggered = -100.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 TriggerCount = 0;
private:
    UPROPERTY() class UMaterialInstanceDynamic* Light;
    UFUNCTION() void Touched(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool FromSweep, const FHitResult& Hit);
};

UCLASS()
class ROBOTRUNNER_API ASecurityGate : public AActor
{
    GENERATED_BODY()
public:
    ASecurityGate();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(VisibleAnywhere) UBoxComponent* Blocker;
    UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Panel;
    UPROPERTY(VisibleAnywhere) UNavModifierComponent* Navigation;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bClosed = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gate") bool bOneWay = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gate") bool bAllowNegativeX = true;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 ChangeCount = 0;
private:
    float AutoCloseAt = -1.f;
public:
    UFUNCTION(BlueprintCallable) void SetClosed(bool Closed);
};

UCLASS()
class ROBOTRUNNER_API AAccessKey : public AActor
{
    GENERATED_BODY()
public:
    AAccessKey();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(VisibleAnywhere) UBoxComponent* Trigger;
    UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Card;
private:
    UFUNCTION() void Collected(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool FromSweep, const FHitResult& Hit);
};

UCLASS()
class ROBOTRUNNER_API ABananaPickup : public AActor
{
    GENERATED_BODY()
public:
    ABananaPickup();
    virtual void BeginPlay() override;
    UPROPERTY(VisibleAnywhere) UBoxComponent* Trigger;
    UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Banana;
private:
    UFUNCTION() void Collected(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool FromSweep, const FHitResult& Hit);
};

UCLASS()
class ROBOTRUNNER_API ARechargeDock : public AActor
{
    GENERATED_BODY()
public:
    ARechargeDock();
    UPROPERTY(VisibleAnywhere) USmartObjectComponent* SmartObject;
};

UCLASS()
class ROBOTRUNNER_API ACoverPoint : public AActor
{
    GENERATED_BODY()
public:
    ACoverPoint();
};
