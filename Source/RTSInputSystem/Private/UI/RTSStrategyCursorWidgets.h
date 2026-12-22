// Copyright 2026 Winyunq All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/ICursor.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class SWidget;
class UGameViewportClient;
class UTexture2D;

/**
 * @brief 程序化生成并托管星际争霸2风格的 RTS 软件光标组。
 * @details 零外部贴图依赖，Win64 与 Web (Wasm) 通用。
 * 所有光标均以纹理中心 (W/2, H/2) 作为点击热点，以匹配 UE5
 * SViewport::OnPaint 与 FSlateUser::DrawCursor 的居中偏移约定。
 */
class FRTSStrategyCursorSet
{
public:
	FRTSStrategyCursorSet() = default;
	~FRTSStrategyCursorSet();

	void Install(UGameViewportClient& ViewportClient, float WidgetSizePx);
	void Uninstall(UGameViewportClient* ViewportClient);
	/** 切换 EMouseCursor::Custom 对应的 8 方向滚屏箭头（X,Y 取值 -1/0/1）。 */
	bool SetEdgeScrollDirection(const FIntPoint& ScreenDir);
	bool IsInstalled() const { return bInstalled; }

private:
	struct FCursorEntry
	{
		EMouseCursor::Type Type = EMouseCursor::Default;
		TStrongObjectPtr<UTexture2D> Texture;
		FSlateBrush Brush;
		TSharedPtr<SWidget> Widget;
	};

	TArray<FCursorEntry> Entries;
	// 8 directional scroll textures indexed by (DirY+1)*3 + (DirX+1), skipping index 4 (0,0)
	TStrongObjectPtr<UTexture2D> ScrollTextures[9];
	int32 ScrollEntryIndex = INDEX_NONE;
	FIntPoint CurrentScrollDir = FIntPoint::ZeroValue;
	bool bInstalled = false;
};
