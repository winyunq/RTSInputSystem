// Copyright 2026 Winyunq. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Data/RTSBuiltinCommandButton.h"
#include "UObject/SoftObjectPtr.h"
#include "RTSUnitProductionCommandButton.generated.h"

/**
 * Shared production-button contract used by cities, barracks, and factories.
 *
 * The input module owns the transport-neutral fields that the UI needs:
 * what unit is produced, quantity, duration, spacing, and the inherited
 * low/high resource costs.  Production-system subclasses may add queueing
 * behavior without defining a second button data model.
 *
 * UnitConfig intentionally uses UObject here so RTSInputSystem does not take a
 * public dependency on MassBattle merely to describe a command button.
 * @brief 保存单位生产按钮使用的单位和训练配置。
 * @details 业务侧读取单位标识、配置资产、数量、时长、出生间距及使用条件。
 * 
 * ```
 * 按钮配置 → 生产单位定义
 * 单位资产 + 数量 + 时间 + 间距 → 生产执行入口
 * ```
 * @par Example / 用例
 * 二次开发项目可直接继承此类（或创建 DataAsset 子类），填入 UnitId、UnitConfig、TrainTime 与资源消耗，即可同时接入命令面板按钮与生产进度队列。
 * @ProductDocument
 */
UCLASS(Abstract, Blueprintable)
class RTSINPUTSYSTEM_API URTSUnitProductionCommandButton : public URTSBuiltinCommandButton
{
	GENERATED_BODY()

public:
	URTSUnitProductionCommandButton()
	{
		TargetType = ERTSCommandTargetType::Instant;
		Role = FText::FromString(TEXT("单位生产"));
		bAllowAutoCast = true;
		bIsResearch = true;
		bRepeatableResearch = true;
	}

    /** Conditions belong to the command definition, independent of its button appearance. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production|Requirements")
    TObjectPtr<URTSCommandRequirementAsset> CommandRequirementDefinition;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production|Requirements")
    FRTSCommandRequirements CommandRequirements;

	/** Stable identifier copied into the concrete production definition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production")
	FName UnitId;

	/** Concrete unit configuration, normally a MassBattle AgentConfig. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production")
	TSoftObjectPtr<UObject> UnitConfig;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production", meta = (ClampMin = "0.01"))
	float TrainTime = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Production", meta = (ClampMin = "1.0"))
	float SpawnSpacing = 160.0f;
};
