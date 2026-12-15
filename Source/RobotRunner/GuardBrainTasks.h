#pragma once
#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "EnvironmentQuery/EnvQueryGenerator.h"
#include "EnvironmentQuery/EnvQueryTest.h"
#include "GuardBrainTasks.generated.h"

UCLASS()
class ROBOTRUNNER_API UBTTask_GuardLoop : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UBTTask_GuardLoop();
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent&, uint8*) override;
    virtual void TickTask(UBehaviorTreeComponent&, uint8*, float) override;
private:
    float Elapsed = 0.f;
};
UCLASS()
class ROBOTRUNNER_API UBTTask_FindCover : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UBTTask_FindCover();
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent&, uint8*) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent&, uint8*) override;
private:
    int32 QueryId = INDEX_NONE;
    TWeakObjectPtr<UBehaviorTreeComponent> Tree;
    void Finished(TSharedPtr<struct FEnvQueryResult> Result);
};
UCLASS()
class ROBOTRUNNER_API UBTTask_UseCover : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UBTTask_UseCover();
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent&, uint8*) override;
    virtual void TickTask(UBehaviorTreeComponent&, uint8*, float) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent&, uint8*) override;
};
UCLASS()
class ROBOTRUNNER_API UEnvQueryGenerator_RunnerCover : public UEnvQueryGenerator
{
    GENERATED_BODY()
public:
    UEnvQueryGenerator_RunnerCover();
    virtual void GenerateItems(FEnvQueryInstance&) const override;
};
UCLASS()
class ROBOTRUNNER_API UEnvQueryTest_RunnerCover : public UEnvQueryTest
{
    GENERATED_BODY()
public:
    UEnvQueryTest_RunnerCover();
    virtual void RunTest(FEnvQueryInstance&) const override;
};
