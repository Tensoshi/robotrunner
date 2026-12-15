#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RunnerSemesterSetup.generated.h"

UCLASS()
class ROBOTRUNNER_API URunnerSemesterSetup : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Setup") static bool BuildAIAssets();
    UFUNCTION(BlueprintCallable, Category="Setup") static bool BuildServiceLanes();
    UFUNCTION(BlueprintCallable, Category="Setup") static float CompletePathLength(UObject* WorldContextObject, FVector Start, FVector End);
};
