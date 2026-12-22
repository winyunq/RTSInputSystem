#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"

class UObject;
class UWorld;
class URTSInputPanelSettings;
struct FRTSMassUnitTypeProtocol;

/**
 * @brief 单位类型协议与阵营单位映射统一声明头文件（与 Private/RTSUnitTypeProtocol.cpp 一一配对）
 */
namespace RTSUnitTypeProtocol
{
	RTSINPUTSYSTEM_API FSoftObjectPath GenericOfficerConfig();
	inline constexpr TCHAR GenericInfantry[] = TEXT("/Game/Unit/Common/Barracks/Infantry/EarlyInfantry/Unit.Unit");
	/// @brief 东亚战区阵营名称配置节名
	inline constexpr TCHAR EastAsiaFactionNames[] = TEXT("RTS.FactionNames.EastAsia");
	/// @brief 东亚战区阵营皮肤配置节名
	inline constexpr TCHAR EastAsiaFactionSkins[] = TEXT("RTS.FactionSkins.EastAsia");

	/// @brief 获取共享的 URTSInputPanelSettings 默认对象，若自定义配置未合并则按需恢复插件默认值
	RTSINPUTSYSTEM_API const URTSInputPanelSettings* GetSettings();

	/// @brief 按 SubType 索引查找单位协议定义
	RTSINPUTSYSTEM_API const FRTSMassUnitTypeProtocol* FindBySubType(
		const URTSInputPanelSettings* Settings,
		int32 SubTypeIndex);

	/// @brief 优先按精确资产键（NetworkKey）解析单位协议，未命中时回退至 SubType
	RTSINPUTSYSTEM_API const FRTSMassUnitTypeProtocol* FindByNetworkKeyOrSubType(
		const URTSInputPanelSettings* Settings,
		FName NetworkKey,
		int32 SubTypeIndex);

	/// @brief 解析单位协议对应的命令卡配置 ID
	RTSINPUTSYSTEM_API FName ResolveCommandLoadoutId(
		const FRTSMassUnitTypeProtocol& Protocol);

	/// @brief 判断单位协议是否暴露指定命令按钮
	RTSINPUTSYSTEM_API bool ExposesCommandButton(
		const URTSInputPanelSettings* Settings,
		const FRTSMassUnitTypeProtocol& Protocol,
		const FGameplayTag& CommandTag);

	/**
	 * @brief 可选的外部国家/阵营载具变体解析回调，供二次开发项目覆盖默认坦克皮肤映射。
	 */
	DECLARE_DELEGATE_RetVal_ThreeParams(
		FSoftObjectPath,
		FOnResolveCountryTankConfig,
		const UObject* /*WorldContext*/,
		int32 /*TeamIndex*/,
		const FSoftObjectPath& /*GenericConfig*/);
	RTSINPUTSYSTEM_API FOnResolveCountryTankConfig& GetCountryTankConfigResolver();

	/// @brief 统一将通用单位（步兵/坦克等）按阵营映射到该阵营实际单位资产路径（唯一收口入口）
	RTSINPUTSYSTEM_API FSoftObjectPath ResolveFactionUnitConfig(
		const UObject* WorldContext,
		int32 TeamIndex,
		const FSoftObjectPath& GenericConfig,
		FName ProductionCommandTag = NAME_None);

	/// @brief 兼容旧调用点：按生产命令标签查阵营配置，内部直接转发至 ResolveFactionUnitConfig
	RTSINPUTSYSTEM_API FSoftObjectPath ResolveFactionProductionConfig(
		const UWorld& World, int32 TeamIndex, FName ProductionIndex);

	/// @brief 兼容旧调用点：按阵营解析通用坦克，内部直接转发至 ResolveFactionUnitConfig
	RTSINPUTSYSTEM_API FSoftObjectPath ResolveCountryTankConfig(
		const UObject* WorldContext, int32 TeamIndex, const FSoftObjectPath& GenericConfig);
}
