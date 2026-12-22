// Copyright 2026 Winyunq All Rights Reserved.
#include "UI/RTSStrategyCursorWidgets.h"

#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Rendering/Texture2DResource.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"

namespace RTSStrategyCursors
{
	constexpr int32 TexSize = 64;
	constexpr float HalfSize = TexSize * 0.5f;

	enum class ECursorArt : uint8
	{
		ArrowDefault,
		ArrowFriendly,
		ArrowNeutral,
		ArrowEnemy,
		InvalidSlash,
		ReticleAttackMove,
		ReticleAttackTarget,
		ReticleFriendlyTarget,
		ScrollArrow
	};

	struct FPalette
	{
		FLinearColor FillTop;
		FLinearColor FillBottom;
		FLinearColor Rim;
		FLinearColor Outer;
		FLinearColor Glow;
	};

	static FORCEINLINE float Cross2D(const FVector2f& A, const FVector2f& B)
	{
		return A.X * B.Y - A.Y * B.X;
	}

	static float SdSegment(const FVector2f& P, const FVector2f& A, const FVector2f& B)
	{
		const FVector2f PA = P - A;
		const FVector2f BA = B - A;
		const float Denom = FMath::Max(UE_SMALL_NUMBER, FVector2f::DotProduct(BA, BA));
		const float H = FMath::Clamp(FVector2f::DotProduct(PA, BA) / Denom, 0.0f, 1.0f);
		return (PA - BA * H).Size();
	}

	static float SdTriangle(const FVector2f& P, const FVector2f& A, const FVector2f& B, const FVector2f& C)
	{
		const FVector2f E0 = B - A, E1 = C - B, E2 = A - C;
		const FVector2f V0 = P - A, V1 = P - B, V2 = P - C;
		const FVector2f PQ0 = V0 - E0 * FMath::Clamp(FVector2f::DotProduct(V0, E0) / FVector2f::DotProduct(E0, E0), 0.0f, 1.0f);
		const FVector2f PQ1 = V1 - E1 * FMath::Clamp(FVector2f::DotProduct(V1, E1) / FVector2f::DotProduct(E1, E1), 0.0f, 1.0f);
		const FVector2f PQ2 = V2 - E2 * FMath::Clamp(FVector2f::DotProduct(V2, E2) / FVector2f::DotProduct(E2, E2), 0.0f, 1.0f);
		const float S = FMath::Sign(Cross2D(E0, E2));
		const FVector2f D0(PQ0.SizeSquared(), S * Cross2D(V0, E0));
		const FVector2f D1(PQ1.SizeSquared(), S * Cross2D(V1, E1));
		const FVector2f D2(PQ2.SizeSquared(), S * Cross2D(V2, E2));
		const FVector2f D(FMath::Min3(D0.X, D1.X, D2.X), FMath::Min3(D0.Y, D1.Y, D2.Y));
		return -FMath::Sqrt(D.X) * FMath::Sign(D.Y);
	}

	static float SdArrowSC2(const FVector2f& Q)
	{
		// Tip sits exactly at Q = (0, 0) (which maps to texture center 32, 32).
		const FVector2f Tip(0.0f, 0.0f);
		const FVector2f Left(7.2f, 22.8f);
		const FVector2f Notch(12.2f, 15.6f);
		const FVector2f Right(23.0f, 12.2f);
		return FMath::Min(
			SdTriangle(Q, Tip, Left, Notch),
			SdTriangle(Q, Tip, Notch, Right));
	}

	static FORCEINLINE FLinearColor AlphaOver(const FLinearColor& Dst, const FLinearColor& Src, float SrcCoverage)
	{
		const float A = FMath::Clamp(Src.A * SrcCoverage, 0.0f, 1.0f);
		if (A <= 0.0f) return Dst;
		const float OutA = A + Dst.A * (1.0f - A);
		if (OutA <= UE_SMALL_NUMBER) return FLinearColor(0, 0, 0, 0);
		return FLinearColor(
			(Src.R * A + Dst.R * Dst.A * (1.0f - A)) / OutA,
			(Src.G * A + Dst.G * Dst.A * (1.0f - A)) / OutA,
			(Src.B * A + Dst.B * Dst.A * (1.0f - A)) / OutA,
			OutA);
	}

	static FORCEINLINE float SmoothCoverage(float Sd)
	{
		return FMath::Clamp(0.5f - Sd, 0.0f, 1.0f);
	}

	static FLinearColor SampleArrow(const FVector2f& Q, const FPalette& Pal, bool bDrawBadge, const FLinearColor& BadgeColor)
	{
		FLinearColor Col(0, 0, 0, 0);
		const float D = SdArrowSC2(Q);

		// Soft outer glow halo
		const float Glow = FMath::Exp(-FMath::Max(0.0f, D - 1.2f) * 0.45f) * 0.55f;
		Col = AlphaOver(Col, FLinearColor(Pal.Glow.R, Pal.Glow.G, Pal.Glow.B, Pal.Glow.A * Glow), 1.0f);

		// Subtle drop shadow offset down-right
		const float ShadowD = SdArrowSC2(Q - FVector2f(1.6f, 2.2f));
		Col = AlphaOver(Col, FLinearColor(0.0f, 0.0f, 0.0f, 0.42f), SmoothCoverage(ShadowD - 1.3f));

		// Crisp dark outline
		Col = AlphaOver(Col, Pal.Outer, SmoothCoverage(D - 1.35f));

		// Metallic beveled fill gradient along diagonal
		const float T = FMath::Clamp((Q.X + Q.Y) / 28.0f, 0.0f, 1.0f);
		FLinearColor Fill = FMath::Lerp(Pal.FillTop, Pal.FillBottom, T);
		// Upper-edge specular sheen
		const float RimDist = FMath::Abs(D + 1.15f);
		const float RimAlpha = FMath::Clamp(1.0f - RimDist / 1.4f, 0.0f, 1.0f);
		Fill = FMath::Lerp(Fill, Pal.Rim, RimAlpha * 0.72f);
		Col = AlphaOver(Col, Fill, SmoothCoverage(D + 0.1f));

		// Inner energy core ridge (iconic SC2 pointer accent)
		const float SpineD = SdSegment(Q, FVector2f(2.8f, 2.8f), FVector2f(10.8f, 13.8f));
		Col = AlphaOver(Col, FLinearColor(Pal.Rim.R, Pal.Rim.G, Pal.Rim.B, 0.85f), SmoothCoverage(SpineD - 0.6f) * SmoothCoverage(D + 0.9f));

		// Optional small corner bracket badge for Friendly/Enemy/Neutral clarity
		if (bDrawBadge)
		{
			const float RingD = FMath::Abs(Q.Size() - 4.8f) - 0.75f;
			// Only draw the upper-left arc (tip indicator)
			const float ArcMask = (Q.X <= 1.2f && Q.Y <= 1.2f) ? 1.0f : 0.0f;
			if (ArcMask > 0.0f)
			{
				Col = AlphaOver(Col, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), SmoothCoverage(RingD - 0.8f));
				Col = AlphaOver(Col, BadgeColor, SmoothCoverage(RingD));
			}
		}

		return Col;
	}

	static FLinearColor SampleInvalidSlash(const FVector2f& Q)
	{
		FLinearColor Col(0, 0, 0, 0);
		const float R = Q.Size();
		const float OuterRing = FMath::Abs(R - 11.5f) - 2.3f;
		const float Slash = SdSegment(Q, FVector2f(-8.2f, -8.2f), FVector2f(8.2f, 8.2f)) - 2.1f;
		const float Shape = FMath::Min(OuterRing, Slash);

		// Dim inner disc backing for readability over bright terrain
		Col = AlphaOver(Col, FLinearColor(0.08f, 0.03f, 0.03f, 0.42f), SmoothCoverage(R - 13.0f));
		// Glow
		const float Glow = FMath::Exp(-FMath::Max(0.0f, Shape - 0.8f) * 0.55f) * 0.45f;
		Col = AlphaOver(Col, FLinearColor(1.0f, 0.16f, 0.14f, Glow), 1.0f);
		// Dark outline
		Col = AlphaOver(Col, FLinearColor(0.05f, 0.01f, 0.01f, 0.95f), SmoothCoverage(Shape - 1.25f));
		// Red fill
		const float T = FMath::Clamp((Q.Y + 12.0f) / 24.0f, 0.0f, 1.0f);
		const FLinearColor Fill = FMath::Lerp(FLinearColor(1.0f, 0.36f, 0.30f, 1.0f), FLinearColor(0.76f, 0.08f, 0.08f, 1.0f), T);
		Col = AlphaOver(Col, Fill, SmoothCoverage(Shape));
		return Col;
	}

	static FLinearColor SampleReticle(const FVector2f& Q, const FLinearColor& MainColor, const FLinearColor& Highlight, bool bDiamondLock)
	{
		FLinearColor Col(0, 0, 0, 0);
		float Shape = 1e6f;

		if (bDiamondLock)
		{
			// SC2 lock-on hostile target diamond with crisp inward ticks
			const FVector2f A(0.0f, -15.5f), B(15.5f, 0.0f), C(0.0f, 15.5f), D(-15.5f, 0.0f);
			Shape = FMath::Min(Shape, SdSegment(Q, A, B) - 1.35f);
			Shape = FMath::Min(Shape, SdSegment(Q, B, C) - 1.35f);
			Shape = FMath::Min(Shape, SdSegment(Q, C, D) - 1.35f);
			Shape = FMath::Min(Shape, SdSegment(Q, D, A) - 1.35f);
			// Inward lock prongs
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(0.0f, -18.5f), FVector2f(0.0f, -9.0f)) - 1.3f);
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(0.0f, 9.0f), FVector2f(0.0f, 18.5f)) - 1.3f);
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(-18.5f, 0.0f), FVector2f(-9.0f, 0.0f)) - 1.3f);
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(9.0f, 0.0f), FVector2f(18.5f, 0.0f)) - 1.3f);
		}
		else
		{
			// SC2 tactical crosshair reticle (four corner brackets + broken ring + ticks)
			const float R = Q.Size();
			const bool bGap = (FMath::Abs(Q.X) < 3.6f || FMath::Abs(Q.Y) < 3.6f);
			if (!bGap)
			{
				Shape = FMath::Min(Shape, FMath::Abs(R - 11.2f) - 1.25f);
			}
			// Cardinal ticks extending slightly outward
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(0.0f, -17.0f), FVector2f(0.0f, -7.2f)) - 1.25f);
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(0.0f, 7.2f), FVector2f(0.0f, 17.0f)) - 1.25f);
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(-17.0f, 0.0f), FVector2f(-7.2f, 0.0f)) - 1.25f);
			Shape = FMath::Min(Shape, SdSegment(Q, FVector2f(7.2f, 0.0f), FVector2f(17.0f, 0.0f)) - 1.25f);
		}

		// Center precision dot
		const float Dot = Q.Size() - 2.1f;
		const float All = FMath::Min(Shape, Dot);

		// Outer glow
		const float Glow = FMath::Exp(-FMath::Max(0.0f, All - 0.6f) * 0.42f) * 0.65f;
		Col = AlphaOver(Col, FLinearColor(MainColor.R, MainColor.G, MainColor.B, Glow), 1.0f);
		// Dark outline for high contrast against snow/sand/grass/UI
		Col = AlphaOver(Col, FLinearColor(0.02f, 0.02f, 0.03f, 0.96f), SmoothCoverage(All - 1.35f));
		// Main neon body
		Col = AlphaOver(Col, MainColor, SmoothCoverage(Shape));
		// Bright center dot
		Col = AlphaOver(Col, Highlight, SmoothCoverage(Dot));
		return Col;
	}


	static FLinearColor SampleScrollChevron(const FVector2f& Q, const FVector2f& Dir)
	{
		// Rotate Q so Dir points along +X (right); then draw crisp SC2 double chevron pointing +X.
		const FVector2f Forward = Dir.GetSafeNormal();
		const FVector2f Right(-Forward.Y, Forward.X);
		const FVector2f P(FVector2f::DotProduct(Q, Forward), FVector2f::DotProduct(Q, Right));

		// Primary forward chevron (head at +14, wings back to +2, +/-11)
		const float Head = FMath::Min(
			SdSegment(P, FVector2f(14.5f, 0.0f), FVector2f(2.0f, -11.5f)),
			SdSegment(P, FVector2f(14.5f, 0.0f), FVector2f(2.0f,  11.5f))) - 2.3f;
		// Solid inner tip triangle for unmistakable directionality
		const float SolidTip = SdTriangle(P,
			FVector2f(15.5f, 0.0f),
			FVector2f(4.5f, -9.8f),
			FVector2f(4.5f,  9.8f));
		// Secondary trailing chevron (slightly smaller & offset backward)
		const float Tail = FMath::Min(
			SdSegment(P, FVector2f(-0.5f, 0.0f), FVector2f(-10.5f, -9.0f)),
			SdSegment(P, FVector2f(-0.5f, 0.0f), FVector2f(-10.5f,  9.0f))) - 1.9f;
		const float Shape = FMath::Min3(Head, SolidTip, Tail);

		FLinearColor Col(0, 0, 0, 0);
		// Subtle drop shadow
		const float ShadowShift = FMath::Min(
			SdSegment(P - FVector2f(1.2f, 1.8f), FVector2f(14.5f, 0.0f), FVector2f(2.0f, -11.5f)),
			SdSegment(P - FVector2f(1.2f, 1.8f), FVector2f(14.5f, 0.0f), FVector2f(2.0f,  11.5f))) - 2.3f;
		Col = AlphaOver(Col, FLinearColor(0.0f, 0.0f, 0.0f, 0.40f), SmoothCoverage(ShadowShift - 1.0f));
		// Outer cyan-blue glow
		const float Glow = FMath::Exp(-FMath::Max(0.0f, Shape - 0.8f) * 0.44f) * 0.65f;
		Col = AlphaOver(Col, FLinearColor(0.18f, 0.82f, 1.0f, Glow), 1.0f);
		// Crisp dark outline for light/snow terrain readability
		Col = AlphaOver(Col, FLinearColor(0.02f, 0.05f, 0.09f, 0.96f), SmoothCoverage(Shape - 1.35f));
		// Metallic bright cyan-white gradient fill (brightest at leading tip)
		const float T = FMath::Clamp((P.X + 12.0f) / 28.0f, 0.0f, 1.0f);
		const FLinearColor FillHead = FMath::Lerp(FLinearColor(0.28f, 0.72f, 0.98f, 1.0f), FLinearColor(0.92f, 0.99f, 1.0f, 1.0f), T);
		const FLinearColor FillTail = FMath::Lerp(FLinearColor(0.18f, 0.56f, 0.86f, 1.0f), FLinearColor(0.62f, 0.90f, 1.0f, 1.0f), T);
		Col = AlphaOver(Col, FillTail, SmoothCoverage(Tail));
		Col = AlphaOver(Col, FillHead, SmoothCoverage(FMath::Min(Head, SolidTip)));
		return Col;
	}

	static FLinearColor SampleArt(ECursorArt Art, const FVector2f& Q)
	{
		switch (Art)
		{
		case ECursorArt::ArrowDefault:
			return SampleArrow(Q, {
				FLinearColor(0.92f, 0.96f, 1.0f, 1.0f),
				FLinearColor(0.32f, 0.49f, 0.66f, 1.0f),
				FLinearColor(0.98f, 1.0f, 1.0f, 1.0f),
				FLinearColor(0.02f, 0.05f, 0.09f, 0.96f),
				FLinearColor(0.20f, 0.72f, 1.0f, 0.75f)
			}, false, FLinearColor::Transparent);

		case ECursorArt::ArrowFriendly:
			return SampleArrow(Q, {
				FLinearColor(0.76f, 1.0f, 0.80f, 1.0f),
				FLinearColor(0.10f, 0.68f, 0.24f, 1.0f),
				FLinearColor(0.90f, 1.0f, 0.90f, 1.0f),
				FLinearColor(0.01f, 0.09f, 0.03f, 0.96f),
				FLinearColor(0.16f, 1.0f, 0.36f, 0.90f)
			}, true, FLinearColor(0.22f, 1.0f, 0.40f, 1.0f));

		case ECursorArt::ArrowNeutral:
			return SampleArrow(Q, {
				FLinearColor(1.0f, 0.94f, 0.62f, 1.0f),
				FLinearColor(0.84f, 0.56f, 0.08f, 1.0f),
				FLinearColor(1.0f, 0.98f, 0.82f, 1.0f),
				FLinearColor(0.10f, 0.06f, 0.01f, 0.96f),
				FLinearColor(1.0f, 0.78f, 0.16f, 0.85f)
			}, true, FLinearColor(1.0f, 0.82f, 0.20f, 1.0f));

		case ECursorArt::ArrowEnemy:
			return SampleArrow(Q, {
				FLinearColor(1.0f, 0.54f, 0.48f, 1.0f),
				FLinearColor(0.78f, 0.08f, 0.08f, 1.0f),
				FLinearColor(1.0f, 0.84f, 0.78f, 1.0f),
				FLinearColor(0.12f, 0.01f, 0.01f, 0.96f),
				FLinearColor(1.0f, 0.16f, 0.12f, 0.95f)
			}, true, FLinearColor(1.0f, 0.20f, 0.14f, 1.0f));

		case ECursorArt::InvalidSlash:
			return SampleInvalidSlash(Q);

		case ECursorArt::ReticleAttackMove:
			return SampleReticle(Q,
				FLinearColor(1.0f, 0.30f, 0.12f, 1.0f),
				FLinearColor(1.0f, 0.92f, 0.72f, 1.0f),
				false);

		case ECursorArt::ReticleAttackTarget:
			return SampleReticle(Q,
				FLinearColor(1.0f, 0.10f, 0.08f, 1.0f),
				FLinearColor(1.0f, 0.96f, 0.92f, 1.0f),
				true);

		case ECursorArt::ReticleFriendlyTarget:
			return SampleReticle(Q,
				FLinearColor(0.18f, 1.0f, 0.36f, 1.0f),
				FLinearColor(0.90f, 1.0f, 0.92f, 1.0f),
				false);
		case ECursorArt::ScrollArrow:
			return SampleScrollChevron(Q, FVector2f(1.0f, 0.0f));
		}
		return FLinearColor::Transparent;
	}

	static UTexture2D* CreateCursorTextureFromFn(TFunctionRef<FLinearColor(const FVector2f&)> SampleFn)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(TexSize, TexSize, PF_B8G8R8A8);
		if (!Texture)
		{
			return nullptr;
		}
		Texture->LODGroup = TEXTUREGROUP_UI;
#if WITH_EDITORONLY_DATA
		Texture->MipGenSettings = TMGS_NoMipmaps;
#endif
		Texture->SRGB = true;
		Texture->NeverStream = true;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;

		TArray<uint8> Pixels;
		Pixels.SetNumZeroed(TexSize * TexSize * 4);

		// 4x4 supersampling for crisp anti-aliased edges at any DPI
		constexpr int32 SS = 4;
		constexpr float InvSS = 1.0f / static_cast<float>(SS);
		constexpr float InvSamples = 1.0f / static_cast<float>(SS * SS);

		for (int32 Y = 0; Y < TexSize; ++Y)
		{
			for (int32 X = 0; X < TexSize; ++X)
			{
				float SumR = 0.0f, SumG = 0.0f, SumB = 0.0f, SumA = 0.0f;
				for (int32 SY = 0; SY < SS; ++SY)
				{
					const float Py = static_cast<float>(Y) + (static_cast<float>(SY) + 0.5f) * InvSS - HalfSize;
					for (int32 SX = 0; SX < SS; ++SX)
					{
						const float Px = static_cast<float>(X) + (static_cast<float>(SX) + 0.5f) * InvSS - HalfSize;
						const FLinearColor S = SampleFn(FVector2f(Px, Py));
						// Accumulate premultiplied RGB for clean transparent edges
						SumR += S.R * S.A;
						SumG += S.G * S.A;
						SumB += S.B * S.A;
						SumA += S.A;
					}
				}
				const float AvgA = SumA * InvSamples;
				FLinearColor Final(0, 0, 0, 0);
				if (AvgA > UE_SMALL_NUMBER)
				{
					Final = FLinearColor(
						(SumR * InvSamples) / AvgA,
						(SumG * InvSamples) / AvgA,
						(SumB * InvSamples) / AvgA,
						AvgA);
				}
				const FColor Out = Final.ToFColor(true);
				const int32 Idx = (Y * TexSize + X) * 4;
				Pixels[Idx + 0] = Out.B;
				Pixels[Idx + 1] = Out.G;
				Pixels[Idx + 2] = Out.R;
				Pixels[Idx + 3] = Out.A;
			}
		}

		if (FTexturePlatformData* PlatformData = Texture->GetPlatformData();
			PlatformData && !PlatformData->Mips.IsEmpty())
		{
			void* Data = PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num());
			PlatformData->Mips[0].BulkData.Unlock();
		}
		Texture->UpdateResource();
		return Texture;
	}

	static UTexture2D* CreateCursorTexture(ECursorArt Art)
	{
		return CreateCursorTextureFromFn([Art](const FVector2f& Q) { return SampleArt(Art, Q); });
	}

	static UTexture2D* CreateScrollTexture(const FIntPoint& Dir)
	{
		const FVector2f DirVec(static_cast<float>(Dir.X), static_cast<float>(Dir.Y));
		return CreateCursorTextureFromFn([DirVec](const FVector2f& Q) { return SampleScrollChevron(Q, DirVec); });
	}
}

FRTSStrategyCursorSet::~FRTSStrategyCursorSet()
{
	Entries.Reset();
}

void FRTSStrategyCursorSet::Install(UGameViewportClient& ViewportClient, const float WidgetSizePx)
{
	using namespace RTSStrategyCursors;

	Uninstall(&ViewportClient);

	const float ClampedSize = FMath::Clamp(WidgetSizePx, 32.0f, 96.0f);
	struct FMapping
	{
		EMouseCursor::Type Type;
		ECursorArt Art;
	};
	const FMapping Mappings[] =
	{
		{ EMouseCursor::Default,        ECursorArt::ArrowDefault },
		{ EMouseCursor::Hand,           ECursorArt::ArrowFriendly },
		{ EMouseCursor::GrabHand,       ECursorArt::ArrowNeutral },
		{ EMouseCursor::CardinalCross,  ECursorArt::ArrowEnemy },
		{ EMouseCursor::SlashedCircle,  ECursorArt::InvalidSlash },
		{ EMouseCursor::Crosshairs,     ECursorArt::ReticleAttackMove },
		{ EMouseCursor::GrabHandClosed, ECursorArt::ReticleAttackTarget },
		{ EMouseCursor::EyeDropper,     ECursorArt::ReticleFriendlyTarget },
	};

	// Reserve for all Mappings entries + the optional edge-scroll Custom entry so
	// TArray reallocation never invalidates the &Entry.Brush pointers captured by SImage.
	Entries.Reserve(UE_ARRAY_COUNT(Mappings) + 1);
	for (const FMapping& Map : Mappings)
	{
		UTexture2D* Tex = CreateCursorTexture(Map.Art);
		if (!Tex)
		{
			continue;
		}
		FCursorEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Type = Map.Type;
		Entry.Texture = TStrongObjectPtr<UTexture2D>(Tex);
		Entry.Brush.SetResourceObject(Tex);
		Entry.Brush.ImageSize = FVector2D(ClampedSize, ClampedSize);
		Entry.Brush.DrawAs = ESlateBrushDrawType::Image;
		Entry.Widget = SNew(SBox)
			.Visibility(EVisibility::HitTestInvisible)
			.WidthOverride(ClampedSize)
			.HeightOverride(ClampedSize)
			[
				SNew(SImage)
				.Visibility(EVisibility::HitTestInvisible)
				.Image(&Entry.Brush)
			];
		ViewportClient.SetSoftwareCursorWidget(Map.Type, Entry.Widget);
	}

	// Generate 8 directional edge-scroll chevrons sharing EMouseCursor::Custom
	UTexture2D* DefaultScrollTex = nullptr;
	for (int32 DY = -1; DY <= 1; ++DY)
	{
		for (int32 DX = -1; DX <= 1; ++DX)
		{
			if (DX == 0 && DY == 0) continue;
			const int32 Slot = (DY + 1) * 3 + (DX + 1);
			UTexture2D* Tex = CreateScrollTexture(FIntPoint(DX, DY));
			if (Tex)
			{
				ScrollTextures[Slot] = TStrongObjectPtr<UTexture2D>(Tex);
				if (!DefaultScrollTex) DefaultScrollTex = Tex;
			}
		}
	}
	if (DefaultScrollTex)
	{
		ScrollEntryIndex = Entries.Num();
		FCursorEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Type = EMouseCursor::Custom;
		Entry.Brush.SetResourceObject(DefaultScrollTex);
		Entry.Brush.ImageSize = FVector2D(ClampedSize, ClampedSize);
		Entry.Brush.DrawAs = ESlateBrushDrawType::Image;
		Entry.Widget = SNew(SBox)
			.Visibility(EVisibility::HitTestInvisible)
			.WidthOverride(ClampedSize)
			.HeightOverride(ClampedSize)
			[
				SNew(SImage)
				.Visibility(EVisibility::HitTestInvisible)
				.Image(&Entry.Brush)
			];
		ViewportClient.SetSoftwareCursorWidget(EMouseCursor::Custom, Entry.Widget);
	}
	CurrentScrollDir = FIntPoint::ZeroValue;

	ViewportClient.SetUseSoftwareCursorWidgets(true);
	ViewportClient.RebuildCursors();
	bInstalled = true;
}

void FRTSStrategyCursorSet::Uninstall(UGameViewportClient* ViewportClient)
{
	if (ViewportClient)
	{
		const EMouseCursor::Type AllTypes[] =
		{
			EMouseCursor::Default,
			EMouseCursor::Hand,
			EMouseCursor::GrabHand,
			EMouseCursor::CardinalCross,
			EMouseCursor::SlashedCircle,
			EMouseCursor::Crosshairs,
			EMouseCursor::GrabHandClosed,
			EMouseCursor::EyeDropper,
			EMouseCursor::Custom,
		};
		for (const EMouseCursor::Type Type : AllTypes)
		{
			ViewportClient->SetSoftwareCursorWidget(Type, TSharedPtr<SWidget>());
		}
		ViewportClient->SetUseSoftwareCursorWidgets(false);
		ViewportClient->RebuildCursors();
	}
	Entries.Reset();
	for (int32 i = 0; i < 9; ++i) ScrollTextures[i].Reset();
	ScrollEntryIndex = INDEX_NONE;
	CurrentScrollDir = FIntPoint::ZeroValue;
	bInstalled = false;
}

bool FRTSStrategyCursorSet::SetEdgeScrollDirection(const FIntPoint& ScreenDir)
{
	if (!bInstalled || !Entries.IsValidIndex(ScrollEntryIndex))
	{
		return false;
	}
	const int32 DX = FMath::Clamp(ScreenDir.X, -1, 1);
	const int32 DY = FMath::Clamp(ScreenDir.Y, -1, 1);
	if (DX == 0 && DY == 0)
	{
		CurrentScrollDir = FIntPoint::ZeroValue;
		return false;
	}
	const FIntPoint Clamped(DX, DY);
	if (CurrentScrollDir == Clamped)
	{
		return true;
	}
	const int32 Slot = (DY + 1) * 3 + (DX + 1);
	if (!ScrollTextures[Slot].IsValid())
	{
		return false;
	}
	Entries[ScrollEntryIndex].Brush.SetResourceObject(ScrollTextures[Slot].Get());
	CurrentScrollDir = Clamped;
	return true;
}
