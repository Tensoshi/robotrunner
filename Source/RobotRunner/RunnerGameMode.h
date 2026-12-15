#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "RunnerGameMode.generated.h"

UCLASS()
class ROBOTRUNNER_API ARunnerGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARunnerGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Difficulty = 1;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bRoundFinished = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bWon = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bHasKey = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bHasBanana = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bLockdown = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bShowCargoRoutes = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FString Notice;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float NoticeUntil = 0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float AlarmTime = -1.f;
    UFUNCTION(BlueprintPure) int32 RemainingGuards() const;
    UFUNCTION(BlueprintCallable) void CheckVictory();
    void TriggerAlarm(class ARunnerCharacter* Player);
    void FinishRound(bool Won);
private:
    float NextCargoRouteDraw = 0.f;
};

UCLASS()
class ROBOTRUNNER_API ARunnerHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
