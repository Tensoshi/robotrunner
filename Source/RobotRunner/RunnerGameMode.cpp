#include "RunnerGameMode.h"
#include "RunnerCharacter.h"
#include "GuardController.h"
#include "GuardRobot.h"
#include "EscapeDoor.h"
#include "SecurityObjects.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AISense_Touch.h"
#include "Sound/SoundBase.h"
#include "ZoneGraphSubsystem.h"
#include "DrawDebugHelpers.h"

ARunnerGameMode::ARunnerGameMode()
{
    DefaultPawnClass = ARunnerCharacter::StaticClass();
    HUDClass = ARunnerHUD::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}
void ARunnerGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    Difficulty = FMath::Clamp(UGameplayStatics::GetIntOption(Options, TEXT("Difficulty"), 1), 1, 3);
}
void ARunnerGameMode::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const float Now = GetWorld()->GetTimeSeconds();
    if (bLockdown && Now - AlarmTime >= 9.f) bLockdown = false;
    if (!bShowCargoRoutes || Now < NextCargoRouteDraw) return;
    NextCargoRouteDraw = Now + 0.08f;
    auto* Zones = GetWorld()->GetSubsystem<UZoneGraphSubsystem>();
    if (!Zones) return;
    FZoneGraphTagFilter Filter;
    Filter.AnyTags = FZoneGraphTagMask(1);
    TArray<FZoneGraphLaneHandle> Lanes;
    Zones->FindOverlappingLanes(FBox(FVector(0, 4000, -250), FVector(5000, 6500, 500)), Filter, Lanes);
    const FVector Lift(0, 0, 45);
    for (const FZoneGraphLaneHandle Lane : Lanes)
    {
        float Length = 0.f;
        FZoneGraphLaneLocation Previous;
        if (!Zones->GetLaneLength(Lane, Length) || Length <= 1.f ||
            !Zones->CalculateLocationAlongLane(Lane, 0.f, Previous)) continue;
        DrawDebugSphere(GetWorld(), Previous.Position + Lift, 22.f, 8, FColor::Yellow, false, 0.16f, 0, 2.f);
        const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 100.f));
        for (int32 I = 1; I <= Steps; ++I)
        {
            FZoneGraphLaneLocation Current;
            if (!Zones->CalculateLocationAlongLane(Lane, Length * I / Steps, Current)) break;
            DrawDebugLine(GetWorld(), Previous.Position + Lift, Current.Position + Lift,
                FColor::Cyan, false, 0.16f, 0, 6.f);
            const FVector LeftA = FVector::CrossProduct(FVector::UpVector, Previous.Direction).GetSafeNormal() * 170.f;
            const FVector LeftB = FVector::CrossProduct(FVector::UpVector, Current.Direction).GetSafeNormal() * 170.f;
            DrawDebugLine(GetWorld(), Previous.Position + LeftA + Lift, Current.Position + LeftB + Lift,
                FColor(40, 180, 150), false, 0.16f, 0, 2.f);
            DrawDebugLine(GetWorld(), Previous.Position - LeftA + Lift, Current.Position - LeftB + Lift,
                FColor(40, 180, 150), false, 0.16f, 0, 2.f);
            Previous = Current;
        }
    }
}
int32 ARunnerGameMode::RemainingGuards() const
{
    int32 Count = 0;
    for (TActorIterator<AGuardRobot> It(GetWorld()); It; ++It)
        if (!It->bDisabled) ++Count;
    return Count;
}
void ARunnerGameMode::CheckVictory()
{
    if (bHasBanana && RemainingGuards() == 0) FinishRound(true);
}
void ARunnerGameMode::TriggerAlarm(ARunnerCharacter* Player)
{
    if (!Player || bLockdown || bRoundFinished) return;
    bLockdown = true;
    AlarmTime = GetWorld()->GetTimeSeconds();
    Notice = TEXT("FLOOR SENSOR! The guards know where you were.");
    NoticeUntil = AlarmTime + 5.f;
    // The alarm informs the guards, but does not lock the player in or end the run.
    for (TActorIterator<AGuardController> It(GetWorld()); It; ++It)
        if (const auto* Bot = Cast<AGuardRobot>(It->GetPawn()))
            if (!Bot->bDisabled) UAISense_Touch::ReportTouchEvent(this, *It, Player, Player->GetActorLocation());
    if (auto* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/LureBeep.LureBeep")))
        UGameplayStatics::PlaySound2D(this, Sound, 0.5f, 0.65f);
}
void ARunnerGameMode::FinishRound(bool Won)
{
    if (bRoundFinished) return;
    bRoundFinished = true; bWon = Won;
    for (TActorIterator<AGuardController> It(GetWorld()); It; ++It)
    { It->CancelAttack(); It->StopMovement(); }
    if (auto* Player = Cast<ARunnerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        Player->GetCharacterMovement()->StopMovementImmediately();
}
void ARunnerHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || Canvas->SizeX <= 0 || Canvas->SizeY <= 0) return;
    const auto* Mode = GetWorld()->GetAuthGameMode<ARunnerGameMode>();
    const auto* Player = Cast<ARunnerCharacter>(GetOwningPawn());
    if (!Mode || !Player) return;
    const float Scale = FMath::Min(Canvas->SizeX / 1280.f, Canvas->SizeY / 720.f);
    const float W = Canvas->SizeX / Scale, H = Canvas->SizeY / Scale;
    const FLinearColor White = FLinearColor::White, Gray(0.7f,0.7f,0.7f), Red(1.f,0.3f,0.2f), Gold(1.f,0.85f,0.25f);
    auto Text = [this, Scale](const FString& S, float X, float Y, FLinearColor C, float Size=1.f)
    {
        DrawText(S,FLinearColor::Black,(X+1)*Scale,(Y+1)*Scale,GEngine->GetMediumFont(),Size*Scale);
        DrawText(S,C,X*Scale,Y*Scale,GEngine->GetMediumFont(),Size*Scale);
    };
    auto Center = [this,&Text,W](const FString& S,float Y,float Size=1.f)
    {
        float Width,Height; GetTextSize(S,Width,Height,GEngine->GetMediumFont(),Size);
        Text(S,(W-Width)/2.f,Y,FLinearColor::White,Size);
    };
    const bool Paused = UGameplayStatics::IsGamePaused(this);
    const float Hurt = FMath::Clamp(1.f-(GetWorld()->GetTimeSeconds()-Player->LastHitTime)/0.35f,0.f,1.f);
    if (Hurt>0.f) DrawRect(FLinearColor(0.7f,0.02f,0.01f,Hurt*0.12f),0,0,Canvas->SizeX,Canvas->SizeY);
    if (Player->bShowGuardStates)
    for (int32 Id=1;Id<=6;++Id)
    for (TActorIterator<AGuardRobot> It(GetWorld());It;++It)
    {
        if (It->GuardId!=Id) continue;
        const auto* Brain=Cast<AGuardController>(It->GetController());
        FString State=It->bDisabled ? TEXT("Offline") : TEXT("Patrol");
        if (Brain && !It->bDisabled)
            State=Brain->bAttackPending ? TEXT("Attack") : StaticEnum<EGuardState>()->GetNameStringByValue(static_cast<int64>(Brain->State));
        Text(FString::Printf(TEXT("Guard %d: %s"),Id,*State),22,20+(Id-1)*25,It->bDisabled?Gray:White,0.85f);
        break;
    }
    Text(FString::Printf(TEXT("Level %d"),Mode->Difficulty),W-180,20,White);
    Text(FString::Printf(TEXT("HP: %d"),FMath::RoundToInt(Player->Health)),W-180,46,Hurt>0.f?Red:White);
    if (Mode->bHasBanana) Text(FString::Printf(TEXT("Guards left: %d"),Mode->RemainingGuards()),W-180,72,Gold,0.9f);
    if (Player->bPresentationStealth) Text(TEXT("STEALTH ON [F4]"),W-240,103,Gold,0.85f);
    if (Mode->bShowCargoRoutes) Text(TEXT("ZoneGraph: CargoMovement [F5]"),W-365,130,FLinearColor(0.3f,1.f,0.8f),0.8f);
    if (!Mode->bRoundFinished && !Paused)
    {
        const float X=Canvas->SizeX*0.5f,Y=Canvas->SizeY*0.5f;
        FLinearColor AimColor=Mode->bHasBanana?Gold:Gray;
        DrawLine(X-5*Scale,Y,X+5*Scale,Y,AimColor,Scale);
        DrawLine(X,Y-5*Scale,X,Y+5*Scale,AimColor,Scale);
        if (const auto* Door=Player->FindDoor())
            Center(Door->bOpen?TEXT("Armory"):Mode->bHasKey?TEXT("E - Unlock armory"):TEXT("Access key required"),H/2.f+28,0.9f);
    }
    if (!Mode->bRoundFinished)
    {
        const FString Objective=Mode->bLockdown?TEXT("ALARM - break line of sight and hide!"):!Mode->bHasKey?TEXT("Find the key in the north security room"):!Mode->bHasBanana?TEXT("Unlock the armory and collect the weapon"):TEXT("Disable all security robots");
        Text(Objective,22,H-70,Mode->bLockdown?Red:White,0.9f);
        Text(Mode->bHasBanana?TEXT("LMB - Fire banana    RMB - Noise lure"):TEXT("E - Unlock door    RMB - Noise lure"),22,H-40,Gray,0.8f);
        if (Mode->NoticeUntil>GetWorld()->GetTimeSeconds()) Center(Mode->Notice,H-105,0.85f);
    }
    if (Paused || Mode->bRoundFinished)
    {
        DrawRect(FLinearColor(0.f,0.f,0.f,0.75f),0,0,Canvas->SizeX,Canvas->SizeY);
        Center(Paused?TEXT("Paused"):Mode->bWon?TEXT("Banana wins"):TEXT("Caught"),H/2.f-115,1.5f);
        if (Paused)
        {
            Center(TEXT("WASD + mouse - Move"),H/2.f-66,0.9f);
            Center(TEXT("LMB - Fire    RMB - Lure    E - Door"),H/2.f-38,0.9f);
            Center(TEXT("P / Esc - Resume"),H/2.f-10,0.9f);
            Center(TEXT("F3 - AI states    F4 - Stealth    F5 - Cargo lanes"),H/2.f+94,0.8f);
        }
        else if (Mode->bWon) Center(TEXT("All security robots disabled."),H/2.f-45,0.95f);
        else Center(TEXT("Hide behind crates or dodge the robot's wind-up."),H/2.f-45,0.85f);
        Center(TEXT("R - Retry    Q - Quit"),H/2.f+28);
        Center(TEXT("1 / 2 / 3 - Difficulty"),H/2.f+60,0.9f);
    }
}
