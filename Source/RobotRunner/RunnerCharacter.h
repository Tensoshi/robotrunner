#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RunnerCharacter.generated.h"

class UCameraComponent;
class AEscapeDoor;

UCLASS()
class ROBOTRUNNER_API ARunnerCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ARunnerCharacter();
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void FellOutOfWorld(const UDamageType& DamageType) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UCameraComponent* Camera;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lure")
    float LureRange = 1400.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lure")
    float LureCooldown = 2.5f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Lure")
    float NextLureTime = 0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Player")
    float Health = 100.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Player")
    bool bShowGuardStates = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Player")
    bool bPresentationStealth = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Player")
    float LastHitTime = -100.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) class UStaticMeshComponent* ViewBanana;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 ShotsFired = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 RobotHits = 0;
    UFUNCTION(BlueprintCallable) void FireBanana();
    UFUNCTION(BlueprintCallable) void EquipBanana();
    UFUNCTION(BlueprintPure) bool IsAimingAt(const class AGuardRobot* Robot, bool CheckSight = true) const;
    UFUNCTION(BlueprintCallable)
    void PlaceLure();
    UFUNCTION(BlueprintCallable)
    void Interact();
    UFUNCTION(BlueprintPure)
    AEscapeDoor* FindDoor() const;
    UFUNCTION(BlueprintCallable)
    bool FindLurePoint(FVector& Point) const;
    UFUNCTION(BlueprintCallable)
    void RestartRound();
    UFUNCTION(BlueprintCallable)
    void NextRound();
    UFUNCTION(BlueprintCallable)
    void SelectDifficulty(int32 Level);
    UFUNCTION(BlueprintCallable)
    void TogglePause();
    UFUNCTION(BlueprintCallable)
    void ToggleGuardStates();
    void TogglePresentationStealth();
    void ToggleCargoRoutes();
    void ReceiveHit(float Damage);
    bool CanMove() const;
    float GetLureWait() const;
private:
    bool bReloading = false;
    float NextShotTime = 0.f;
    void MoveForward(float Value);
    void MoveRight(float Value);
    void Easy();
    void Normal();
    void Hard();
    void Quit();
};
