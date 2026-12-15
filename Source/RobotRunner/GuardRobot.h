#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GuardRobot.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;

UCLASS()
class ROBOTRUNNER_API AGuardRobot : public ACharacter
{
    GENERATED_BODY()
public:
    AGuardRobot();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|AI") class UBehaviorTree* GuardBehavior;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|AI") class UEnvQuery* CoverQuery;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    void ShowState(const FString& Name, const FLinearColor& Color);
    void ApplyDifficulty(int32 Level);
    UFUNCTION(BlueprintCallable) void DisableRobot();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bDisabled = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UStaticMeshComponent* Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UStaticMeshComponent* Head;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UStaticMeshComponent* Visor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UStaticMeshComponent* Baton;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UTextRenderComponent* StateLabel;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Robot")
    TArray<AActor*> PatrolPoints;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|Patrol")
    bool bBackAndForth = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|Patrol")
    int32 GuardId = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot", meta=(ClampMin="50"))
    float PatrolSpeed = 175.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot", meta=(ClampMin="50"))
    float ChaseSpeed = 355.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot", meta=(ClampMin="200"))
    float SightRange = 1100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot", meta=(ClampMin="200"))
    float HearingRange = 1100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot", meta=(ClampMin="0.5"))
    float SearchWait = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|Attack", meta=(ClampMin="1"))
    float AttackDamage = 25.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|Attack", meta=(ClampMin="80", ClampMax="200"))
    float AttackRange = 140.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Robot|Attack", meta=(ClampMin="0.25"))
    float AttackWindup = 0.5f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Robot|Attack")
    float AttackStarted = -100.f;
private:
    UFUNCTION() void Bumped(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, FVector Impulse, const FHitResult& Hit);
    float LastTouchTime = -100.f;
    bool bDifficultyApplied = false;
    UPROPERTY()
    UMaterialInstanceDynamic* Indicator;
    UPROPERTY()
    TArray<UStaticMeshComponent*> Wheels;
    UPROPERTY()
    TArray<UStaticMeshComponent*> Trim;
};
