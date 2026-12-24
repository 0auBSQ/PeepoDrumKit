#include "chart_editor_widgets.h"
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

namespace PeepoDrumKit
{
	static constexpr f32 FrameToTime(f32 frame, f32 fps = 60.0f) { return (frame / fps); }
	static constexpr BezierKeyFrame2D GameNoteHitPath[] =
	{
		BezierKeyFrame2D::Linear(FrameToTime({  0 }), vec2 {  615, 386 }),
		BezierKeyFrame2D::Linear(FrameToTime({  1 }), vec2 {  639, 342 }),
		BezierKeyFrame2D::Linear(FrameToTime({  2 }), vec2 {  664, 300 }),
		BezierKeyFrame2D::Linear(FrameToTime({  3 }), vec2 {  693, 260 }),
		BezierKeyFrame2D::Linear(FrameToTime({  4 }), vec2 {  725, 222 }),
		BezierKeyFrame2D::Linear(FrameToTime({  5 }), vec2 {  758, 186 }),
		BezierKeyFrame2D::Linear(FrameToTime({  6 }), vec2 {  793, 153 }),
		BezierKeyFrame2D::Linear(FrameToTime({  7 }), vec2 {  830, 122 }),
		BezierKeyFrame2D::Linear(FrameToTime({  8 }), vec2 {  870, 93  }),
		BezierKeyFrame2D::Linear(FrameToTime({  9 }), vec2 {  912, 66  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 10 }), vec2 {  954, 43  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 11 }), vec2 { 1001, 27  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 12 }), vec2 { 1046, 11  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 13 }), vec2 { 1094, -2  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 14 }), vec2 { 1142, -14 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 15 }), vec2 { 1192, -18 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 16 }), vec2 { 1240, -22 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 17 }), vec2 { 1292, -23 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 18 }), vec2 { 1336, -22 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 19 }), vec2 { 1385, -16 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 20 }), vec2 { 1435, -8  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 21 }), vec2 { 1479, 3   }),
		BezierKeyFrame2D::Linear(FrameToTime({ 22 }), vec2 { 1526, 16  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 23 }), vec2 { 1570, 36  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 24 }), vec2 { 1612, 56  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 25 }), vec2 { 1658, 83  }),
		BezierKeyFrame2D::Linear(FrameToTime({ 26 }), vec2 { 1696, 115 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 27 }), vec2 { 1734, 144 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 28 }), vec2 { 1770, 176 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 29 }), vec2 { 1803, 210 }),
		BezierKeyFrame2D::Linear(FrameToTime({ 30 }), vec2 { 1836, 247 }),
	};

	static constexpr BezierKeyFrame1D GameNoteHitFadeIn[] =
	{
		{ FrameToTime(30.0f), 0.0f, 0.0f, 0.0f },
		{ FrameToTime(39.0f), 1.0f, 1.0f, 1.0f },
	};
	static constexpr BezierKeyFrame1D GameNoteHitFadeOut[] =
	{
		{ FrameToTime(39.0f), 1.0f, 1.0f, 1.0f },
		{ FrameToTime(46.0f), 0.0f, 0.0f, 0.0f },
	};
	static constexpr Time GameNoteHitAnimationDuration = Time::FromSec(GameNoteHitPath[ArrayCount(GameNoteHitPath) - 1].Time); // Time::FromFrames(46.0);
	static constexpr Time GameHandNoteHitSquashDuration = Time::FromSec(0.067);
	static constexpr Time GetTotalGameNoteHitAnimationDuration(NoteType noteType) { return (IsHandNote(noteType) ? GameHandNoteHitSquashDuration + GameNoteHitAnimationDuration : GameNoteHitAnimationDuration); }

	struct NoteHitPathAnimationData
	{
		vec2 PositionOffset = {};
		f32 WhiteFadeIn = 0.0f;
		f32 AlphaFadeOut = 1.0f;
		f32 HandSquashYOffset = 0;
		f32 HandSquashScale = 1.0f;
		Angle HandRotate = Angle::FromRadians(0);
		b8 HasBeenHit = false;
	};

	static NoteHitPathAnimationData GetNoteHitPathAnimation(Time timeSinceHit, f32 extendedLaneWidthFactor, i32 nLanes, i32 iLane, NoteType noteType)
	{
		NoteHitPathAnimationData out {};
		if (out.HasBeenHit = timeSinceHit >= Time::Zero(); out.HasBeenHit) {
			if (nLanes > 2) {
				out.AlphaFadeOut = 0;
				return out;
			}

			if (IsHandNote(noteType)) {
				if (timeSinceHit < GameHandNoteHitSquashDuration) {
					static constexpr f32 squashAmountMax = 0.15;
					// y = 1 ... (1 - dy) ... 1
					// t = 0 ... 1/2      ... 1 => y = (1 - dy) + dy * (2 * (t - 1/2)) ^ 2
					f32 squashFactor = (1 - squashAmountMax) + squashAmountMax * std::pow(2 * (timeSinceHit / GameHandNoteHitSquashDuration - 0.5), 2);
					out.HandSquashScale = squashFactor;
					out.HandSquashYOffset = (GameLaneSlice.TotalHeight() / 2) * (1 - squashFactor);
					if (iLane == 1)
						out.HandSquashYOffset *= -1;
					return out;
				}

				timeSinceHit -= GameHandNoteHitSquashDuration;
			}

			const f32 animationTime = timeSinceHit.ToSec_F32();
			out.PositionOffset = SampleBezierFCurve(GameNoteHitPath, animationTime) - GameNoteHitPath[0].Value;
			out.PositionOffset.x *= extendedLaneWidthFactor;
#if 0 // TODO: Just doesn't really look that great... maybe also needs the other hit effects too
			out.WhiteFadeIn = SampleBezierFCurve(NoteHitFadeIn, animationTime);
			out.AlphaFadeOut = SampleBezierFCurve(NoteHitFadeOut, animationTime);
#endif

			if (IsHandNote(noteType)) {
				// rotation angle is roughly proportional to the height above hit position
				static constexpr Angle rotateMax = Angle::FromDegrees(45);
				static constexpr auto v0 = GameNoteHitPath[1].Value - GameNoteHitPath[0].Value;
				static constexpr auto vt = GameNoteHitPath[std::size(GameNoteHitPath) - 1].Value - GameNoteHitPath[std::size(GameNoteHitPath) - 2].Value;
				// d(cos(theta = w * t + theta0))/dt = -w * sin(theta) = w * cos(thetaV) => cos(thetaV) = sin(90 deg - thetaV) = -sin(theta) = sin(-theta) => thetaV = theta + 90deg
				static auto theta0 = std::atan2(v0.y, v0.x) - PI / 2; // atan2 range: (-pi, pi], clockwise is positive => w > 0
				static auto theta1 = std::atan2(vt.y, vt.x) - PI / 2;
				static auto sin0 = std::sin(theta0);
				f32 theta = ConvertRange(0.0f, GameNoteHitAnimationDuration.ToSec_F32(), theta0, theta1, animationTime);
				out.HandRotate = rotateMax * (sin(theta) - sin0) / ((-1) - sin0); // heightest point is most negative
			}
			if (iLane == 1) {
				out.PositionOffset.y *= -1;
				out.HandRotate *= -1;
			}
		}
		return out;
	}

	struct GogoTransitionData
	{
		f32 FireZoom = 1.0f;
		f32 FireAlphaFade = 1.0f;
		f32 LaneZoomIn = 1.0f;
		f32 LaneAlphaFade = 1.0f;
	};

	static GogoTransitionData getGogoTransition(b8 isGogo, Time timeSinceGogo, Time timeAfterGogo)
	{
		static constexpr auto tAtt = Time::FromSec(0.075); // attack
		static constexpr auto tDec = Time::FromSec(0.20); // decay
		static constexpr auto tBounce = Time::FromSec(0.10);
		static constexpr auto tDecLane = Time::FromSec(0.075);
		static constexpr auto tRel = Time::FromSec(0.15); // release
		static constexpr auto laneBeamZoomAmount = 0.0625;
		static constexpr auto fireZoomInAmount = 2.75;
		static constexpr auto fireBounceAmount = 0.1;
		static constexpr auto fireAlphaMin = 0.25;
		static constexpr auto fireAlphaStable = 0.875;
		static constexpr auto easingOutPow = [](auto x, auto power) { return 1 - pow(1 - x, power); };
		GogoTransitionData res = {};
		// attack + decay + sustain
		res.LaneZoomIn = (timeSinceGogo >= tAtt + tDecLane) ? 1
			: (timeSinceGogo >= tAtt) ? laneBeamZoomAmount + (1 - laneBeamZoomAmount) * (timeSinceGogo - tAtt) / tDecLane
			: isGogo ? laneBeamZoomAmount
			: 0;
		res.LaneAlphaFade = (timeSinceGogo >= tAtt) ? 1 : easingOutPow(timeSinceGogo / tAtt, 2);
		res.FireZoom = (timeSinceGogo >= tAtt + tDec + tBounce) ? 1
			: (timeSinceGogo >= tAtt + tDec) ? 1 + fireBounceAmount * (-cos(2 * PI * easingOutPow((timeSinceGogo - (tAtt + tDec)) / tBounce, 2)) + 1) / 2
			: (timeSinceGogo >= tAtt) ? fireZoomInAmount + (1 - fireZoomInAmount) * easingOutPow((timeSinceGogo - tAtt) / tDec, 1.5)
			: fireZoomInAmount * pow(timeSinceGogo / tAtt, 1.25);
		res.FireAlphaFade = (timeSinceGogo >= tAtt + tDec + tBounce) ? fireAlphaStable
			: (timeSinceGogo >= tAtt + tDec - +tBounce) ? 1 + (fireAlphaStable - 1) * pow((timeSinceGogo - (tAtt + tDec - tBounce)) / (2 * tBounce), 2)
			: (timeSinceGogo >= tAtt) ? 1
			: fireAlphaMin + (1 - fireAlphaMin) * (timeSinceGogo / tAtt);
		if (timeAfterGogo > Time::Zero()) {
			// release
			Time laneFadeOutTime = std::min(timeSinceGogo, tAtt + (isGogo ? Time::Zero() : timeAfterGogo));
			res.LaneAlphaFade *= (laneFadeOutTime > tAtt + tRel) ? 0
				: (laneFadeOutTime > tAtt) ? 1 - easingOutPow((laneFadeOutTime - tAtt) / tRel, 2)
				: 1;
			Time fireFadeOutTime = std::min(timeSinceGogo, tAtt + tDec - tBounce + (isGogo ? Time::Zero() : timeAfterGogo));
			res.FireZoom *= (fireFadeOutTime > tAtt + tDec - tBounce + tRel) ? 0
				: (fireFadeOutTime > tAtt + tDec - tBounce) ? 1 - pow((fireFadeOutTime - (tAtt + tDec - tBounce)) / tRel, 2)
				: 1;
			res.FireAlphaFade *= (fireFadeOutTime > tAtt + tDec - tBounce + tRel) ? 0
				: (fireFadeOutTime > tAtt + tDec - tBounce) ? 1 - pow((fireFadeOutTime - (tAtt + tDec - tBounce)) / tRel, 2)
				: 1;
		}
		return res;
	}

	static constexpr Time TimeSinceNoteHit(Time noteTime, Time cursorTime) { return (cursorTime - noteTime); }

	static u32 InterpolateDrumrollHitColor(NoteType noteType, f32 hitPercentage)
	{
		u32 hitNoteColor = 0xFFFFFFFF;
		if (hitPercentage > 0.0f)
			hitNoteColor = Gui::ColorConvertFloat4ToU32(ImLerp(Gui::ColorConvertU32ToFloat4(hitNoteColor), Gui::ColorConvertU32ToFloat4(NoteColorDrumrollHit), hitPercentage));
		return hitNoteColor;
	}

	constexpr static std::pair<Angle, bool> GetNoteFaceRotationMirror(Tempo tempo, vec2 scrollDirection, NoteType noteType)
	{
		switch (noteType) {
		default:
			return {
				AngleBetween(((tempo.BPM >= 0) == (scrollDirection.x >= 0)) ? scrollDirection : -scrollDirection, vec2{ 0, 0 }),
				(scrollDirection.x < 0),
			}; // prevent top-down rotation; mirror horizontally for negative scroll balloon
		case NoteType::Bomb:
			return { Angle::FromRadians(0), false }; // no rotation
		}
	}

	static void DrawGamePreviewNote(ChartGraphicsResources& gfx, const GameCamera& camera, ImDrawList* drawList, vec2 center, Tempo tempo, vec2 scrollDirection, NoteType noteType, TJA::GameType game, Time currentTime,
		const NoteHitPathAnimationData& hitAnimation = {}, i32 nLanes = 1, i32 iLane = 0)
	{
		SprID spr = SprID::Count;
		const auto hit = GetBongoHit(noteType, game);
		if (hit != BongoHit::None)
			spr = BongoNoteSprite(SprGroup::Game, hit);
		else switch (noteType)
		{
		case NoteType::Don: { spr = SprID::Game_Note_Don; } break;
		case NoteType::DonBig: { spr = SprID::Game_Note_DonBig; } break;
		case NoteType::DonBigHand: { spr = (hitAnimation.HasBeenHit ? SprID::Game_Note_DonBig : SprID::Game_Note_DonHand); } break;
		case NoteType::Ka: { spr = SprID::Game_Note_Ka; } break;
		case NoteType::KaBig: { spr = SprID::Game_Note_KaBig; } break;
		case NoteType::KaBigHand: { spr = (hitAnimation.HasBeenHit ? SprID::Game_Note_KaBig : SprID::Game_Note_KaHand); } break;
		case NoteType::RollPa:
		case NoteType::Drumroll: { spr = SprID::Game_Note_Drumroll; } break;
		case NoteType::RollClap:
		case NoteType::DrumrollBig: { spr = SprID::Game_Note_DrumrollBig; } break;
		case NoteType::Balloon: { spr = SprID::Game_Note_Balloon; } break;
		case NoteType::BalloonSpecial: { spr = SprID::Game_Note_BalloonSpecial; } break;
		case NoteType::KaDon: { spr = SprID::Game_Note_KaDon; } break;
		case NoteType::Adlib: { spr = SprID::Game_Note_Adlib; } break;
		case NoteType::Fuse: { spr = SprID::Game_Note_Fuse; } break;
		case NoteType::Bomb: { spr = SprID::Game_Note_Bomb; } break;
		}

		// TODO: Right part stretch animation
		if (noteType == NoteType::Balloon) { /* ... */ }

		if (IsHandNote(noteType)) {
			const f32 scale = hit != BongoHit::None ? gfx.GetInfo(spr).SourceSize.y / 160.0f : 1.0f;
			static constexpr f32 armMovePeriod = 0.25;
			static constexpr f32 armMoveMax = 20;
			static constexpr f32 armMoveHit = 5;
			f32 phase = fmod(2 * currentTime.Seconds / armMovePeriod + 1.5, 2); // expected 0 to 2, start at 1.5
			if (phase < 0)
				phase += 2;
			f32 amplitude = 2 * abs(phase - 1) - 1; // expected 1 to -1 to 1, start at increasing 0
			auto drawArm = [&](vec2 flip)
			{
				f32 armMove = hitAnimation.HasBeenHit ? flip.y * armMoveHit
					: flip.x * armMoveMax * amplitude;
				gfx.DrawSprite(drawList, SprID::Game_Note_ArmDown, SprTransform::FromCenter(
					camera.WorldToScreenSpace({ center.x, center.y + armMove }),
					flip * camera.WorldToScreenScale(scale), hitAnimation.HandRotate));
			};
			if (iLane != nLanes - 1 || nLanes == 1) { // always show arms when not in comparison mode
				drawArm({ 1, 1 });
				drawArm({ -1, 1 });
			}
			if (iLane != 0) {
				drawArm({ 1, -1 });
				drawArm({ -1, -1 });
			}
			center.y += hitAnimation.HandSquashYOffset;
		}

		// Keep Po and Pa facing the same way even on reversed scrolls.
		if (hit != BongoHit::None)
		{
			gfx.DrawSprite(drawList, spr, SprTransform::FromCenter(camera.WorldToScreenSpace(center),
				vec2(camera.WorldToScreenScale(1.0f), camera.WorldToScreenScale(hitAnimation.HandSquashScale))));
			return;
		}

		const auto [angle, mirror] = GetNoteFaceRotationMirror(tempo, scrollDirection, noteType);
		gfx.DrawSprite(drawList, spr, SprTransform::FromCenter(
			camera.WorldToScreenSpace(center),
			vec2(camera.WorldToScreenScale(mirror ? -1.0f : 1.0f), camera.WorldToScreenScale(hitAnimation.HandSquashScale)),
			angle));
	}

	static void DrawGamePreviewNoteDuration(ChartGraphicsResources& gfx, const GameCamera& camera, ImDrawList* drawList, vec2 centerHead, vec2 centerTail, NoteType noteType, TJA::GameType game, u32 colorTint = 0xFFFFFFFF)
	{
		const auto hit = GetBongoHit(noteType, game);
		const SprID spr = hit != BongoHit::None ? BongoNoteSprite(SprGroup::Game, hit, true)
			: IsFuseRoll(noteType) ? SprID::Game_Note_FuseLong
			: IsBigNote(noteType) ? SprID::Game_Note_DrumrollLongBig : SprID::Game_Note_DrumrollLong;
		const SprInfo sprInfo = gfx.GetInfo(spr);
		if (sprInfo.SourceSize.x <= 0.0f) return;

		const f32 midScaleX = (Distance(centerTail, centerHead) / (sprInfo.SourceSize.x)) * 3.0f;

		const SprStretchtOut split = StretchMultiPartSpr(gfx, spr,
			SprTransform::FromCenter(
				camera.WorldToScreenSpace((centerHead + centerTail) / 2.0f),
				vec2(camera.WorldToScreenScale(1.0f)),
				AngleBetween(centerTail, centerHead)),
				colorTint,
			SprStretchtParam { 1.0f, midScaleX, 1.0f }, 3);

		for (size_t i = 0; i < 3; i++)
			gfx.DrawSprite(drawList, split.Quads[i]);
	}

	static void DrawGamePreviewNoteSEText(ChartGraphicsResources& gfx, const GameCamera& camera, ImDrawList* drawList, vec2 centerHead, vec2 centerTail, Tempo tempo, vec2 scrollDirection, NoteSEType seType, b8 hasHead, b8 hasEnd, b8 hasBody, BongoHit hit = BongoHit::None)
	{
		static constexpr f32 contentToFooterOffsetY = (GameLaneSlice.FooterCenterY() - GameLaneSlice.ContentCenterY());
		centerHead.y += contentToFooterOffsetY;
		centerTail.y += contentToFooterOffsetY;

		if (hit != BongoHit::None)
		{
			if (hasHead)
			{
				const cstr label = hit == BongoHit::Red ? "Po" : hit == BongoHit::Yellow ? "Pa" : hit == BongoHit::Pink ? "Double" : "Clap";
				const f32 size = camera.WorldToScreenScale(30.0f);
				const vec2 pos = camera.WorldToScreenSpace(centerHead) - vec2(Gui::GetFont()->CalcTextSizeA(size, F32Max, -1.0f, label)) * 0.5f;
				drawList->AddText(Gui::GetFont(), size, pos, NoteColorBlack, label);
			}
			return;
		}

		SprID spr = SprID::Count;
		switch (seType)
		{
		case NoteSEType::Do: { spr = SprID::Game_NoteTxt_Do; } break;
		case NoteSEType::Ko: { spr = SprID::Game_NoteTxt_Ko; } break;
		case NoteSEType::Don: { spr = SprID::Game_NoteTxt_Don; } break;
		case NoteSEType::DonBig: { spr = SprID::Game_NoteTxt_DonBig; } break;
		case NoteSEType::DonHand: { spr = SprID::Game_NoteTxt_DonHand; } break;
		case NoteSEType::Ka: { spr = SprID::Game_NoteTxt_Ka; } break;
		case NoteSEType::Katsu: { spr = SprID::Game_NoteTxt_Katsu; } break;
		case NoteSEType::KatsuBig: { spr = SprID::Game_NoteTxt_KatsuBig; } break;
		case NoteSEType::KatsuHand: { spr = SprID::Game_NoteTxt_KatsuHand; } break;
		case NoteSEType::KaDon: { spr = SprID::Game_NoteTxt_KaDon; } break;
		case NoteSEType::Drumroll: { spr = SprID::Game_NoteTxt_Drumroll; } break;
		case NoteSEType::DrumrollBig: { spr = SprID::Game_NoteTxt_DrumrollBig; } break;
		case NoteSEType::Balloon: { spr = SprID::Game_NoteTxt_Balloon; } break;
		case NoteSEType::BalloonSpecial: { spr = SprID::Game_NoteTxt_BalloonSpecial; } break;
		case NoteSEType::Bomb: { spr = SprID::Game_NoteTxt_Bomb; } break;
		case NoteSEType::Adlib: { spr = SprID::Game_NoteTxt_Adlib; } break;
		case NoteSEType::Fuse: { spr = SprID::Game_NoteTxt_Fuse; } break;
		default: return;
		}

		if (seType == NoteSEType::Drumroll || seType == NoteSEType::DrumrollBig || seType == NoteSEType::Fuse)
		{
			const SprInfo sprInfo = gfx.GetInfo(spr);

			const f32 midAlignmentOffset = (seType != NoteSEType::Drumroll) ? 136.0f : 68.0f;
			f32 distance = Distance(centerTail, centerHead);
			const vec2 mid = isfinite(distance) ? (centerHead + centerTail) / 2.0f : hasHead ? centerHead : centerTail;
			if (!isfinite(distance))
				distance = 0;
			const f32 midScaleX = (ClampBot(distance - midAlignmentOffset, 0.0f) / (sprInfo.SourceSize.x)) * 3.0f;

			// split to 3 parts
			const SprStretchtOut split = StretchMultiPartSpr(gfx, spr,
				SprTransform::FromCenter(
					camera.WorldToScreenSpace(mid),
					vec2(camera.WorldToScreenScale(1.0f)),
					(distance < 1 || !hasBody) ? AngleBetween((tempo.BPM >= 0) ? scrollDirection : -scrollDirection, vec2{ 0, 0 })
					: AngleBetween(centerTail, centerHead)), // TODO: only rotate the mid part?
				0xFFFFFFFF,
				SprStretchtParam { 1.0f, midScaleX, 1.0f }, 3);

			for (size_t i = (hasHead ? 0 : hasBody ? 1 : 2), n = (hasEnd ? 3 : hasBody ? 2 : 1); i < n; i++)
				gfx.DrawSprite(drawList, split.Quads[i]);
		}
		else if (hasHead)
		{
			gfx.DrawSprite(drawList, spr, SprTransform::FromCenter(camera.WorldToScreenSpace(centerHead), vec2(camera.WorldToScreenScale(1.0f))));
		}
	}

	static void DrawGamePreviewNumericText(ChartGraphicsResources& gfx, const GameCamera& camera, ImDrawList* drawList, SprTransform baseTransform, std::string_view text, u32 color = 0xFFFFFFFF)
	{
		// TODO: Make more generic by taking in an array of glyph rects as lookup table (?)
		static constexpr std::string_view sprFontNumericalCharSet = "0123456789+-./%";
		static constexpr f32 advanceX = 26.0f;
		const SprInfo sprInfo = gfx.GetInfo(SprID::Game_Font_Numerical);
		const vec2 perCharSprSize = vec2(sprInfo.SourceSize.x, sprInfo.SourceSize.y / static_cast<f32>(sprFontNumericalCharSet.size()));

		vec2 pivotOffset = vec2(0.0f);
		if (baseTransform.Pivot.x != 0.0f || baseTransform.Pivot.y != 0.0f)
		{
			vec2 totalSize = vec2(0.0f, sprInfo.SourceSize.y);
			for (const char c : text)
			{
				i32 charIndex = -1;
				for (i32 i = 0; i < static_cast<i32>(sprFontNumericalCharSet.size()); i++)
					if (c == sprFontNumericalCharSet[i])
						charIndex = i;

				if (charIndex < 0)
					continue;

				totalSize.x += advanceX;
			}

			pivotOffset = (totalSize * baseTransform.Pivot);
		}

		// offset the output to pivot the advance box within the character sprite box
		vec2 writeHead = vec2((advanceX - sprInfo.SourceSize.x) * (sprInfo.SourceSize.x / advanceX) * baseTransform.Pivot.x, 0);
		for (const char c : text)
		{
			i32 charIndex = -1;
			for (i32 i = 0; i < static_cast<i32>(sprFontNumericalCharSet.size()); i++)
				if (c == sprFontNumericalCharSet[i])
					charIndex = i;

			if (charIndex < 0)
				continue;

			SprTransform charTransform = SprTransform::FromTL(camera.WorldToScreenSpace(baseTransform.Position), vec2(camera.WorldToScreenScale(1.0f)), baseTransform.Rotation);
			SprUV charUV = SprUV::FromRect(
				vec2(0.0f, static_cast<f32>(charIndex + 0) * perCharSprSize.y / sprInfo.SourceSize.y),
				vec2(1.0f, static_cast<f32>(charIndex + 1) * perCharSprSize.y / sprInfo.SourceSize.y));

			// calculate character box's pivot point from advance box's pivot point
			charTransform.Pivot.x += ((pivotOffset.x - writeHead.x) * (advanceX / sprInfo.SourceSize.x) / sprInfo.SourceSize.x);
			charTransform.Pivot.y += (pivotOffset.y / sprInfo.SourceSize.y);

			charTransform.Scale *= baseTransform.Scale;
			charTransform.Scale.y /= static_cast<f32>(sprFontNumericalCharSet.size());

			gfx.DrawSprite(drawList, SprID::Game_Font_Numerical, charTransform, color, charUV);

			writeHead.x += advanceX;
		}
	}

	struct ForEachBarLaneData
	{
		Beat Beat;
		Time Time;
		Tempo Tempo;
		Complex HiSpeed;
		Complex ScrollSpeed;
		vec2 ScrollDirectionView;
		ScrollMethod ScrollType;
		i32 BarIndex;
	};

	// perBarFunc: Both `ControlFlow::Fallthrough` & `ControlFlow::ContinueFromNext` go to the next bar
	template <typename Func>
	static ControlFlow ForEachBarOnNoteLane(const ChartCourse& course, BranchType branch, CourseBeatRange range, std::function<vec2(Complex)> scrollPosToView, Func perBarFunc)
	{
		BeatSortedForwardIterator<TempoChange> tempoChangeIt {};
		BeatSortedForwardIterator<ScrollChange> scrollChangeIt {};
		BeatSortedForwardIterator<BarLineChange> barLineChangeIt {};
		BeatSortedForwardIterator<ScrollType> scrollTypeIt {};
		BeatSortedForwardIterator<JPOSScrollChange> JPOSscrollChangeIt {};
		BeatSortedForwardIterator<HiSpeedChange> hiSpeedChangeIt{};

		return course.TempoMap.ForEachBeatBar([&](const SortedTempoMap::ForEachBeatBarData& it)
		{
			if (!range.Contains(it.Beat))
				return ControlFlow::Return;

			if (!it.IsBar)
				return ControlFlow::ContinueFromNext;

			if (!VisibleOrDefault(barLineChangeIt.Next(course.BarLineChanges, it.Beat)))
				return ControlFlow::ContinueFromNext;

			const Time time = course.TempoMap.BeatToTime(it.Beat);
			const Complex hiSpeed = HiSpeedOrDefault(hiSpeedChangeIt.Next(course.TempoMap.HiSpeed, it.Beat));
			const Complex scrollSpeed = ScrollOrDefault(scrollChangeIt.Next(course.ScrollChanges, it.Beat));
			const auto scrollType = ScrollTypeOrDefault(scrollTypeIt.Next(course.ScrollTypes, it.Beat));
			const Complex hiSpeedAdapted = (scrollType == ScrollMethod::NMSCROLL) ? Complex{ 1, 0 } : hiSpeed;

			auto flow = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perBarFunc, ForEachBarLaneData { it.Beat, time,
				TempoOrDefault(tempoChangeIt.Next(course.TempoMap.Tempo, it.Beat)),
				hiSpeed, scrollSpeed, scrollPosToView(hiSpeedAdapted * scrollSpeed), scrollType,
				it.BarIndex });
			if (flow != ControlFlow::Fallthrough)
				return flow;

			return ControlFlow::ContinueFromNext;
		});
	}

	struct ForEachNoteLaneData : ChartGamePreview::NoteAttr
	{
		Note* OriginalNote;
		struct NoteAttr Tail;
	};

	template <typename Func>
	static ControlFlow ForEachNoteOnNoteLane(ChartCourse& course, BranchType branch, b8 rollStretch, std::function<vec2(Complex)> scrollPosToView, Func perNoteFunc)
	{
		BeatSortedForwardIterator<TempoChange> tempoChangeIt {};
		BeatSortedForwardIterator<HiSpeedChange> hiSpeedChangeIt{};
		BeatSortedForwardIterator<ScrollChange> scrollChangeIt {};
		BeatSortedForwardIterator<ScrollType> scrollTypeIt {};
		BeatSortedForwardIterator<JPOSScrollChange> JPOSscrollChangeIt {};
		BeatSortedForwardIterator<SuddenChange> SuddenChangeIt{};

		for (Note& note : course.GetNotes(branch))
		{
			const Beat beat = note.BeatTime;
			const Time head = (course.TempoMap.BeatToTime(beat) + note.TimeOffset);
			const Beat beatTail = (note.BeatDuration > Beat::Zero()) ? (beat + note.BeatDuration) : beat;
			const Time tail = (note.BeatDuration > Beat::Zero()) ? (course.TempoMap.BeatToTime(beatTail) + note.TimeOffset) : head;
			const Complex hiSpeed = HiSpeedOrDefault(hiSpeedChangeIt.Next(course.TempoMap.HiSpeed, beat));
			const Complex hiSpeedTail = !rollStretch ? hiSpeed : HiSpeedOrDefault(hiSpeedChangeIt.Next(course.TempoMap.HiSpeed, beatTail));
			const Complex scrollSpeed = ScrollOrDefault(scrollChangeIt.Next(course.ScrollChanges, beat));
			const Complex scrollSpeedTail = !rollStretch ? scrollSpeed : ScrollOrDefault(scrollChangeIt.Next(course.ScrollChanges, beatTail));
			const auto scrollType = ScrollTypeOrDefault(scrollTypeIt.Next(course.ScrollTypes, beat));
			const auto scrollTypeTail = !rollStretch ? scrollType : ScrollTypeOrDefault(scrollTypeIt.Next(course.ScrollTypes, beatTail));
			const Complex hiSpeedAdapted = (scrollType == ScrollMethod::NMSCROLL) ? Complex{ 1, 0 } : hiSpeed;
			const Complex hiSpeedAdaptedTail = !rollStretch ? hiSpeedAdapted : (scrollTypeTail == ScrollMethod::NMSCROLL) ? Complex{ 1, 0 } : hiSpeedTail;
			const Tempo tempo = TempoOrDefault(tempoChangeIt.Next(course.TempoMap.Tempo, beat));
			const Tempo tempoTail = !rollStretch ? tempo : TempoOrDefault(tempoChangeIt.Next(course.TempoMap.Tempo, beatTail));
			const auto sudden = SuddenOrDefault(SuddenChangeIt.Next(course.SuddenChanges, beat));
			const auto suddenTail = !rollStretch ? sudden : SuddenOrDefault(SuddenChangeIt.Next(course.SuddenChanges, beatTail));

			auto flow = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perNoteFunc, ForEachNoteLaneData {
				{
					beat, head, tempo,
					hiSpeed, scrollSpeed, scrollPosToView(hiSpeedAdapted * scrollSpeed), scrollType,
					sudden,
				},
				&note,
				{
					beatTail, tail, tempoTail,
					hiSpeedTail, scrollSpeedTail, scrollPosToView(hiSpeedAdaptedTail * scrollSpeedTail), scrollTypeTail,
					suddenTail,
				},
			});
			if (flow >= ControlFlow::Break)
				return (flow == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Fallthrough;
		}
	}

	void ChartCourse::RecalculateSENotes(BranchType branch)
	{
		enum class SEFormType { Long, Short, Alternate, Final };

		// prev, curr, next, n(ext)2nd
		ForEachNoteLaneData noteDataRingBuffer[4] = {};
		i32 noteDataRingOffset = 0;
		auto getNoteData = [&](i32 idx) -> decltype(auto) { return noteDataRingBuffer[(noteDataRingOffset + idx) & 3]; };

		// distance when curr is on the judgement mark
		// other is NMScroll: visual beat distance = sec_time * visual_beat_per_second_other
		// other is HBScroll: visual beat distance = scroll_other * beat_distance
		auto getVisualBeat = [&](const auto& curr, const auto& other, f32 scrollOther, f32 vbpsOther, Time timeDistance)
		{
			return (other.OriginalNote == nullptr) ? F32Max
				: (other.ScrollType == ScrollMethod::NMSCROLL) ? vbpsOther * timeDistance.Seconds
				: (other.ScrollType == ScrollMethod::HBSCROLL) ? scrollOther * abs(curr.Beat - other.Beat).BeatsFraction()
				: /* (prev.ScrollType == ScrollMethod::BMSCROLL) ? */ 1.0f * abs(curr.Beat - other.Beat).BeatsFraction();
		};

		auto getNoteDistance = [&]()
		{
			const auto& prev = getNoteData(0);
			const auto& curr = getNoteData(1);
			const auto& next = getNoteData(2);
			const auto& n2nd = getNoteData(3);
			const f32 scrollPrev = abs(prev.ScrollSpeed.cpx);
			const f32 scrollNextCapped = std::min(1.0f, abs(next.ScrollSpeed.cpx));
			// visual beat per second
			const f32 vbpsPrev = scrollPrev * prev.Tempo.BPM / 60;
			const f32 vbpsNextCapped = scrollNextCapped * next.Tempo.BPM / 60;
			// time distance
			const Time tdToPrev = (prev.OriginalNote == nullptr) ? Time::FromSec(F32Max) : (curr.Time - prev.Time);
			const Time tdToNext = (next.OriginalNote == nullptr) ? Time::FromSec(F32Max) : (next.Time - curr.Time);
			const Time tdToN2nd = (n2nd.OriginalNote == nullptr) ? Time::FromSec(F32Max) : (n2nd.Time - next.Time);
			const f32 vbdToPrev = getVisualBeat(curr, prev, scrollPrev, vbpsPrev, tdToPrev);
			const f32 vbdToNextCapped = getVisualBeat(curr, next, scrollNextCapped, vbpsNextCapped, tdToNext);
			return std::tuple{ tdToPrev, vbdToPrev, tdToNext, vbdToNextCapped, tdToN2nd };
		};

		const SortedNotesList& notes = GetNotes(branch);
		std::vector<const Note*> alterChain;
		b8 isAlterChain = true;
		Time timeIntervalAlter = Time::Zero();
		Time timeStartAlter = Time::Zero();

		auto assignSingleNote = [&]()
		{
			auto& curr = getNoteData(1);
			const Note& it = *getNoteData(1).OriginalNote;
			auto [tdToPrev, vbdToPrev, tdToNext, vbdToNextCapped, tdToN2nd] = getNoteDistance();
			const Time timeEpsilon = Time::FromMS(1e-3);
			const b8 denseToSparse = (tdToNext >= tdToPrev + timeEpsilon);
			const b8 sparseToDense = (tdToN2nd <= tdToNext - timeEpsilon);
			const f32 beatsEpsilon = 4 / 192.0;
			const b8 isLongAvoided = (vbdToPrev <= 4 / 16.0 - beatsEpsilon
				|| vbdToNextCapped <= 4 / 12.0 - beatsEpsilon); // avoid text from overlapping or extending under next note
			const b8 isPrePause = (vbdToNextCapped >= 4 / 8.0 + beatsEpsilon);
			auto se = (!isLongAvoided && (denseToSparse || sparseToDense || isPrePause)) ? SEFormType::Long : SEFormType::Short;
			if (isAlterChain) {
				if (it.Type == NoteType::Don && alterChain.empty()) {
					timeIntervalAlter = tdToNext;
					timeStartAlter = curr.Time;
					alterChain.push_back(&it);
				} else if (it.Type == NoteType::Don && abs(tdToPrev - timeIntervalAlter) < timeEpsilon && abs(timeStartAlter - curr.Time) < Time::FromSec(0.5) + timeEpsilon) {
					alterChain.push_back(&it);
				} else {
					isAlterChain = false;
					alterChain.clear();
				}
			}
			if (denseToSparse || sparseToDense) {
				if (denseToSparse && isAlterChain && !isLongAvoided && size(alterChain) % 2 != 0 && abs(timeStartAlter - curr.Time) < Time::FromSec(0.5) + timeEpsilon) {
					for (i32 ia = 0; ia < size(alterChain); ++ia) {
						if (ia % 2 == 1)
							alterChain[ia]->TempSEType = NoteSEType::Ko;
					}
				}
				alterChain.clear();
				isAlterChain = sparseToDense;
			}

			switch (it.Type)
			{
			case NoteType::Don: { it.TempSEType = (se == SEFormType::Long) ? NoteSEType::Don : NoteSEType::Do; } break;
			case NoteType::DonBig: { it.TempSEType = NoteSEType::DonBig; } break;
			case NoteType::DonBigHand: { it.TempSEType = NoteSEType::DonHand; } break;
			case NoteType::Ka: { it.TempSEType = (se == SEFormType::Long) ? NoteSEType::Katsu : NoteSEType::Ka; } break;
			case NoteType::KaBig: { it.TempSEType = NoteSEType::KatsuBig; } break;
			case NoteType::KaBigHand: { it.TempSEType = NoteSEType::KatsuHand; } break;
			case NoteType::KaDon: { it.TempSEType = NoteSEType::KaDon; } break;
			case NoteType::RollPa:
			case NoteType::Drumroll: { it.TempSEType = NoteSEType::Drumroll; } break;
			case NoteType::RollClap:
			case NoteType::DrumrollBig: { it.TempSEType = NoteSEType::DrumrollBig; } break;
			case NoteType::Balloon: { it.TempSEType = NoteSEType::Balloon; } break;
			case NoteType::BalloonSpecial: { it.TempSEType = NoteSEType::BalloonSpecial; } break;
			case NoteType::Bomb: { it.TempSEType = NoteSEType::Bomb; } break;
			case NoteType::Adlib: { it.TempSEType = NoteSEType::Adlib; } break;
			case NoteType::Fuse: { it.TempSEType = NoteSEType::Fuse; } break;
			default: { it.TempSEType = NoteSEType::Count; } break;
			}
		};

		// fetch 2nd next note, update current note
		i32 lastFilled = 0;
		ForEachNoteOnNoteLane(*this, branch, false, scrollPosToViews[0], [&](const ForEachNoteLaneData& dataIt)
		{
			if (getNoteData(1).OriginalNote != nullptr)
				assignSingleNote();
			noteDataRingOffset = (noteDataRingOffset + 1) & 3;
			getNoteData(3) = dataIt;
			lastFilled = 3;
		});
		for (; lastFilled >= 1; --lastFilled) {
			if (getNoteData(1).OriginalNote != nullptr)
				assignSingleNote();
			noteDataRingOffset = (noteDataRingOffset + 1) & 3;
			getNoteData(3).OriginalNote = nullptr;
		}
	}

	void ChartCourse::RecalculateComboCounts(BranchType branch)
	{
		const SortedNotesList& notes = GetNotes(branch);
		i16 comboCount = 0;
		for (const Note& note : notes)
		{
			if (IsComboNote(note.Type))
			{
				comboCount++;
				note.TempComboCount = comboCount;
			}
			else
			{
				// Long notes and special notes keep the current combo count
				note.TempComboCount = comboCount;
			}
		}
	}

	void ChartGamePreview::DrawGui(ChartContext& context, Time animatedCursorTime)
	{
		IsAnyChildWindowFocused = Gui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
		const b8 IsAnyChildWindowHovered = Gui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);

		const i32 nLanes = size(context.ChartsCompared);
		const ImGuiID guiID = Gui::GetItemID();

		static constexpr vec2 buttonMargin = vec2(8.0f);
		vec2 minContentRectSize = vec2(128.0f, nLanes * 72.0f);
		Gui::Dummy(ClampBot(vec2(Gui::GetContentRegionAvail()), minContentRectSize));
		Camera.ScreenSpaceViewportRect = Gui::GetItemRect();
		Camera.ScreenSpaceViewportRect.TL = Camera.ScreenSpaceViewportRect.TL + buttonMargin;
		Camera.ScreenSpaceViewportRect.BR = ClampBot(Camera.ScreenSpaceViewportRect.BR - buttonMargin, Camera.ScreenSpaceViewportRect.TL + (minContentRectSize - vec2(buttonMargin.x, 0.0f)));
		{
			f32 newAspectRatio = GetAspectRatio(Camera.ScreenSpaceViewportRect);
			if (const f32 min = GetAspectRatio(*Settings.General.GameViewportAspectRatioMin); min != 0.0f) newAspectRatio = ClampBot(newAspectRatio, min);
			if (const f32 max = GetAspectRatio(*Settings.General.GameViewportAspectRatioMax); max != 0.0f) newAspectRatio = ClampTop(newAspectRatio, max);

			if (newAspectRatio != 0.0f && newAspectRatio != GetAspectRatio(Camera.ScreenSpaceViewportRect))
				Camera.ScreenSpaceViewportRect = FitInside(Camera.ScreenSpaceViewportRect, newAspectRatio, EFitInside::Cover);
		}

		Rect laneRectBase;
		const vec2 standardSize = vec2(GameLaneStandardWidth + GameLanePaddingL + GameLanePaddingR, nLanes * GameLaneSlice.TotalHeight() + GameLanePaddingTop + GameLanePaddingBot);
		const f32 standardAspectRatio = GetAspectRatio(standardSize);
		const f32 viewportAspectRatio = GetAspectRatio(Camera.ScreenSpaceViewportRect);
		if (viewportAspectRatio <= standardAspectRatio) // NOTE: Standard case of (<= 16:9) with a fixed sized lane being centered
		{
			Camera.WorldSpaceSize = vec2(standardSize.x, standardSize.x / viewportAspectRatio);
			Camera.WorldToScreenScaleFactor = Camera.ScreenSpaceViewportRect.GetWidth() / standardSize.x;
			laneRectBase = Rect::FromTLSize(vec2(GameLanePaddingL, GameLanePaddingTop), vec2(GameLaneStandardWidth, GameLaneSlice.TotalHeight()));
			laneRectBase += vec2(0.0f, (Camera.WorldSpaceSize.y * 0.5f) - (standardSize.y * 0.5f));
		}
		else // NOTE: Ultra wide case of (> 16:9) with the lane being extended further to the right
		{
			const f32 extendedLaneWidth = (standardSize.x * (viewportAspectRatio / standardAspectRatio)) - GameLanePaddingL - GameLanePaddingR;
			Camera.WorldSpaceSize = vec2(extendedLaneWidth, standardSize.y);
			Camera.WorldToScreenScaleFactor = Camera.ScreenSpaceViewportRect.GetHeight() / Camera.WorldSpaceSize.y;
			laneRectBase = Rect::FromTLSize(vec2(GameLanePaddingL, GameLanePaddingTop), vec2(extendedLaneWidth, GameLaneSlice.TotalHeight()));
		}

#if 0 // DEBUG: ...
		{
			Gui::GetForegroundDrawList()->AddRect(Camera.ScreenSpaceViewportRect.TL, Camera.ScreenSpaceViewportRect.BR, 0xFFFF00FF);
			Gui::GetForegroundDrawList()->AddRect(Camera.WorldToScreenSpace(Camera.LaneRect.TL), Camera.WorldToScreenSpace(Camera.LaneRect.BR), 0xFF00FFFF);
			char b[64];
			Gui::GetForegroundDrawList()->AddText(Camera.WorldToScreenSpace(vec2(0.0f, 0.0f)), 0xFFFF00FF, b, b + sprintf_s(b, "(%.2f, %.2f)", 0.0f, 0.0f));
			Gui::GetForegroundDrawList()->AddText(Camera.WorldToScreenSpace(Camera.WorldSpaceSize), 0xFFFF00FF, b, b + sprintf_s(b, "(%.2f, %.2f)", Camera.WorldSpaceSize.x, Camera.WorldSpaceSize.y));
		}
#endif

		if (!context.Gfx.IsAsyncLoading())
			context.Gfx.Rasterize(SprGroup::Game, Camera.WorldToScreenScaleFactor);

		ImDrawList* drawList = Gui::GetWindowDrawList();
		drawList->ChannelsSplit(5); // 0: lane, 1: judgement mark, 2: bar lines, 3: notes & frame, 4: overlay texts
		drawList->ChannelsSetCurrent(0);

		const Rect windowClipRect = { drawList->GetClipRectMin(), drawList->GetClipRectMax() };
		drawList->PushClipRect(Camera.ScreenSpaceViewportRect.TL, Camera.ScreenSpaceViewportRect.BR, true);


		const auto MousePosThisFrame = Gui::GetMousePos();

		// NOTE: Mouse selection box

		b8 doBoxSelectThisFrame = false;
		b8 clearBoxSelectThisFrame = false;
		if (IsAnyChildWindowHovered && Gui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			BoxSelection.IsActive = true;
			BoxSelection.Action = ChartTimeline::GetBoxSelectionAction(Gui::GetIO());
			ChartTimeline::ItemOwnKeysForBoxSelectionAction(Gui::GetIO(), guiID);
			BoxSelection.WorldSpaceRect.TL = BoxSelection.WorldSpaceRect.BR = Camera.ScreenToWorldSpace(Gui::GetMousePos());
		}
		else if (BoxSelection.IsActive && Gui::IsMouseDown(ImGuiMouseButton_Right))
		{
			BoxSelection.WorldSpaceRect.BR = Camera.ScreenToWorldSpace(Gui::GetMousePos());
			BoxSelection.Action = ChartTimeline::GetBoxSelectionAction(Gui::GetIO());
			ChartTimeline::ItemOwnKeysForBoxSelectionAction(Gui::GetIO(), guiID);
		}
		else
		{
			if (BoxSelection.IsActive)
				BoxSelection.Action = ChartTimeline::GetBoxSelectionAction(Gui::GetIO());

			if (BoxSelection.IsActive && Gui::IsMouseReleased(ImGuiMouseButton_Right)) {
				ChartTimeline::ItemOwnKeysForBoxSelectionAction(Gui::GetIO(), guiID);

				static constexpr f32 minBoxSizeThreshold = 4.0f;
				const Rect screenSpaceRect = Rect(Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.TL), Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.BR));
				if (Absolute(screenSpaceRect.GetWidth()) >= minBoxSizeThreshold && Absolute(screenSpaceRect.GetHeight()) >= minBoxSizeThreshold) {
					doBoxSelectThisFrame = true;

					if (BoxSelection.Action == BoxSelectionAction::Clear) {
						// clear all selection
						auto& course = *context.ChartSelectedCourse;
						for (TimelineRowType rowType = {}; rowType < TimelineRowType::Count; IncrementEnum(rowType)) {
							const GenericList list = TimelineRowToGenericList(rowType);
							for (size_t i = 0; i < GetGenericListCount(course, list); ++i)
								TrySet<GenericMember::B8_IsSelected>(course, list, i, false);
						}
					}
				}
			}

			clearBoxSelectThisFrame = true;
		}

		defer {
			if (clearBoxSelectThisFrame) {
				BoxSelection.IsActive = false;
				BoxSelection.WorldSpaceRect.TL = BoxSelection.WorldSpaceRect.BR = vec2(0.0f);
			}
			// TODO: Animate notes when including them in selection box (?)
			if (BoxSelection.IsActive)
			{
				// BUG: Doesn't work perfectly (mostly with the scrollbar) but need to prevent other window widgets from being interactable
				Gui::SetActiveID(Gui::GetID(&BoxSelection), Gui::GetCurrentWindow());
			}
		};

		i32 iLane = -1;
		for (auto it = cbegin(context.Chart.Courses); it != cend(context.Chart.Courses); ++it) {
			auto* course = it->get();
			auto branch = BranchType::Normal;
			if (!context.IsChartCompared(course, branch))
				continue;
			Gui::PushID(it->get());
			defer { Gui::PopID(); };
			const b8 isFocusedLane = (context.CompareMode && course == context.ChartSelectedCourse && branch == context.ChartSelectedBranch);
			++iLane;

			Camera.LaneRect = laneRectBase + vec2{ 0, iLane * GameLaneSlice.TotalHeight() };

			const TempoMapAccessor& tempoChanges = course->TempoMap.Accessor;
			const SortedJPOSScrollChangesList& jposScrollChanges = course->JPOSScrollChanges;
			const std::vector<TempoChange>& tempos = course->TempoMap.Tempo.Sorted;
			const SortedGoGoRangesList& gogoRanges = course->GoGoRanges;

			const b8 isPlayback = context.GetIsPlayback();
			const BeatAndTime exactCursorBeatAndTime = context.GetCursorBeatAndTime(course, true);
			const Time cursorTimeOrAnimated = isPlayback ? exactCursorBeatAndTime.Time : animatedCursorTime;
			const Beat cursorBeatOrAnimatedTrunc = isPlayback ? exactCursorBeatAndTime.Beat : course->TempoMap.TimeToBeat(animatedCursorTime, true);
			const auto cursorHBScrollBeatOrAnimated = course->TempoMap.ToHBScrollBeat(cursorBeatOrAnimatedTrunc, cursorTimeOrAnimated);
			const CourseBeatRange range = context.Chart.GetUsedBeatRangeFast(*course);

			const auto* lastGogo = gogoRanges.TryFindLastAtBeat(cursorBeatOrAnimatedTrunc);
			const b8 isGogo = (lastGogo != nullptr && cursorBeatOrAnimatedTrunc < lastGogo->GetEnd());
			const Time timeSinceGogo = (lastGogo == nullptr) ? Time::FromSec(F64Max)
				: TimeSinceNoteHit(course->TempoMap.BeatToTime(lastGogo->BeatTime), cursorTimeOrAnimated);
			const Time timeAfterGogo = (lastGogo == nullptr) ? Time::FromSec(F64Max)
				: TimeSinceNoteHit(course->TempoMap.BeatToTime(lastGogo->GetEnd()), cursorTimeOrAnimated);
			const auto [gogoFireZoom, gogoFireAlpha, gogoLaneZoom, gogoLaneAlpha] = getGogoTransition(isGogo, timeSinceGogo, timeAfterGogo);

			auto laneBorderColor = isFocusedLane ? GameLaneBorderFocusedColor : GameLaneBorderColor;

			Rect stdLaneRectBR = { Camera.LaneRect.TL, vec2{ Camera.LaneRect.TL.x + GameLaneStandardWidth, Camera.LaneRect.BR.y } };
			Rect stdLaneLeftRect = { Camera.WorldToScreenSpace(stdLaneRectBR.GetTL() - vec2(GameLanePaddingL, 0.0f)), Camera.WorldToScreenSpace(stdLaneRectBR.GetBL()) };
			// NOTE: Lane background and borders
			drawList->ChannelsSetCurrent(0);
			{
				drawList->AddRectFilled( // NOTE: Top, middle and bottom border, truncated at standard lane width
					Camera.WorldToScreenSpace(stdLaneRectBR.TL),
					Camera.WorldToScreenSpace(stdLaneRectBR.BR),
					laneBorderColor);
				drawList->AddRectFilled( // NOTE: Keep middle border color unfocused and untruncated
					Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(0.0f, GameLaneSlice.TopBorder + GameLaneSlice.Content)),
					Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(Camera.LaneWidth(), GameLaneSlice.TopBorder + GameLaneSlice.Content + GameLaneSlice.MidBorder + GameLaneSlice.Footer)),
					GameLaneBorderColor);
				drawList->AddRectFilled( // NOTE: Content
					Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(0.0f, GameLaneSlice.TopBorder)),
					Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(Camera.LaneWidth(), GameLaneSlice.TopBorder + GameLaneSlice.Content)),
					GameLaneContentBackgroundColor);
				if (gogoLaneAlpha > 0) {
					f32 worldHeightZoomOffset = GameLaneSlice.Content / 2 * (1 - gogoLaneZoom);
					drawList->AddRectFilled( // NOTE: Gogo layer
						Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(0.0f, GameLaneSlice.TopBorder + worldHeightZoomOffset)),
						Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(Camera.LaneWidth(), GameLaneSlice.TopBorder + GameLaneSlice.Content - worldHeightZoomOffset)),
						Gui::ColorU32WithAlpha(GameLaneContentBackgroundColorGogo, gogoLaneAlpha));
				}
				drawList->AddRectFilled( // NOTE: Footer
					Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(0.0f, GameLaneSlice.TopBorder + GameLaneSlice.Content + GameLaneSlice.MidBorder)),
					Camera.WorldToScreenSpace(Camera.LaneRect.TL + vec2(Camera.LaneWidth(), GameLaneSlice.TopBorder + GameLaneSlice.Content + GameLaneSlice.MidBorder + GameLaneSlice.Footer)),
					GameLaneFooterBackgroundColor);
			}

			// click lane to select course
			Rect laneRectScreen = {
				Camera.WorldToScreenSpace(stdLaneRectBR.TL - vec2(GameLanePaddingL, 0.0f)),
				Camera.WorldToScreenSpace(stdLaneRectBR.GetBL() + vec2(Camera.LaneWidth(), 0) + vec2(GameLanePaddingR, 0.0f)),
			};
			Gui::SetCursorScreenPos(laneRectScreen.TL);
			if (Gui::InvisibleButton("##GamePreviewLane", laneRectScreen.GetSize(), ImGuiButtonFlags_AllowOverlap))
				context.SetSelectedChart(it->get(), BranchType::Normal);
			Gui::SetItemAllowOverlap();

			// NOTE: Lane left / right foreground borders, showing the standard lane size
			defer
			{
				drawList->ChannelsSetCurrent(3);
				drawList->AddRectFilled(stdLaneLeftRect.TL, stdLaneLeftRect.BR, laneBorderColor);
				drawList->AddRectFilled(Camera.WorldToScreenSpace(stdLaneRectBR.GetTR()), Camera.WorldToScreenSpace(stdLaneRectBR.GetBR() + vec2(GameLanePaddingR, 0.0f)), laneBorderColor);
				if (isFocusedLane) {
					drawList->AddRect( // NOTE: all-side outline
						Camera.WorldToScreenSpace(stdLaneRectBR.TL - vec2(GameLanePaddingL, 0.0f)),
						Camera.WorldToScreenSpace(stdLaneRectBR.BR + vec2(GameLanePaddingR, 0.0f)),
						GameLaneOutlineFocusedColor);
				}
			};

			// NOTE: Hit indicator circle
			const vec2 hitCirclePosJPos = Camera.GetHitCircleCoordinatesJPOSScroll(jposScrollChanges, cursorTimeOrAnimated, tempoChanges);
			const vec2 hitCirclePosLane = Camera.JPOSScrollToLaneSpace(hitCirclePosJPos);
			const vec2 hitCirclePos = Camera.LaneToScreenSpace(hitCirclePosLane);
			if (gogoFireZoom > 0) {
				// first draw outside frame space (obscured by left border), second draw only above left border
				for (const auto& [chan, clipRect, intersect] : { std::tuple{ 1, windowClipRect, false }, std::tuple{ 4, stdLaneLeftRect, true } }) {
					drawList->ChannelsSetCurrent(chan);
					drawList->PushClipRect(clipRect.TL, clipRect.BR, intersect);
					context.Gfx.DrawSprite(drawList, SprID::Game_Lane_GogoFire,
						SprTransform::FromCenter(hitCirclePos, vec2(Camera.WorldToScreenScale(gogoFireZoom))),
						Gui::ColorU32WithAlpha(0xFFFFFFFF, gogoFireAlpha));
					drawList->PopClipRect();
				}
			}
			drawList->ChannelsSetCurrent(1);
			drawList->AddCircleFilled(
				hitCirclePos,
				Camera.WorldToScreenScale(GameHitCircle.InnerFillRadius), isGogo ? GameLaneHitCircleInnerFillColorGogo : GameLaneHitCircleInnerFillColor);
			drawList->AddCircle(
				hitCirclePos,
				Camera.WorldToScreenScale(GameHitCircle.InnerOutlineRadius), isGogo ? GameLaneHitCircleInnerOutlineColorGogo : GameLaneHitCircleInnerOutlineColor, 0, Camera.WorldToScreenScale(GameHitCircle.InnerOutlineThickness));
			drawList->AddCircle(
				hitCirclePos,
				Camera.WorldToScreenScale(GameHitCircle.OuterOutlineRadius), isGogo ? GameLaneHitCircleOuterOutlineColorGogo : GameLaneHitCircleOuterOutlineColor, 0, Camera.WorldToScreenScale(GameHitCircle.OuterOutlineThickness));

			if (hitCirclePosJPos != vec2{ 0, 0 }) {
				std::string str = Complex(hitCirclePosJPos.x, hitCirclePosJPos.y).toStringCompat("\n");
				const vec2 textSize = Gui::CalcTextSize(str);
				vec2 posTxtJPos = hitCirclePos + vec2{ -1, -1 } * (Camera.WorldToScreenScale(GameHitCircle.OuterOutlineRadius) + textSize.y / 2);
				if (str.find('\n') != str.npos)
					posTxtJPos.y -= textSize.y / 2;
				posTxtJPos = Max(Camera.ScreenSpaceViewportRect.TL, Min(posTxtJPos, Camera.ScreenSpaceViewportRect.BR - textSize));
				drawList->ChannelsSetCurrent(4);
				drawList->AddText(posTxtJPos, 0xFFFFFFFF, str.c_str(), str.c_str() + str.length());
			}

			const auto scrollPosViewType = context.Chart.ScrollSpeedViewType;
			const auto scrollPosToView = GetScrollPosToView(scrollPosViewType);
			const auto pxWorldPer4Beats = GetPx720pScrollDistanceView4Beats(context.Chart.ScrollDistance4BeatsType) * GameCamera::ScaleFrom720p;
			drawList->ChannelsSetCurrent(2);
			ForEachBarOnNoteLane(*course, branch, range, scrollPosToView, [&](const ForEachBarLaneData& it)
			{
				const vec2 lane = Camera.GetNoteCoordinatesLane(hitCirclePosLane, cursorTimeOrAnimated, cursorHBScrollBeatOrAnimated, it.Time, it.Beat, it.Tempo, it.ScrollSpeed, it.ScrollType, pxWorldPer4Beats, scrollPosViewType, tempoChanges, jposScrollChanges);
				const f32 laneX = lane.x, laneY = lane.y;

				if (Camera.IsPointVisibleOnLane(laneX))
				{
					const vec2 tl = Camera.LaneToWorldSpace(laneX, laneY) - Rotate(vec2(0.0f, GameLaneSlice.Content * 0.5f), GetNoteFaceRotationMirror(it.Tempo, it.ScrollDirectionView, NoteType::Count).first);
					const vec2 br = Camera.LaneToWorldSpace(laneX, laneY) + Rotate(vec2(0.0f, GameLaneSlice.Content * 0.5f), GetNoteFaceRotationMirror(it.Tempo, it.ScrollDirectionView, NoteType::Count).first);
					drawList->AddLine(Camera.WorldToScreenSpace(tl), Camera.WorldToScreenSpace(br), GameLaneBarLineColor, Camera.WorldToScreenScale(GameLaneBarLineThickness));

					char barLineStr[32];
					DrawGamePreviewNumericText(context.Gfx, Camera, drawList, SprTransform::FromTL(tl + vec2(5.0f, 1.0f), vec2(0.5f)),
						std::string_view(barLineStr, sprintf_s(barLineStr, "%d", it.BarIndex)));
				}
			});

#if 0 // DEBUG: ...
			if (Gui::Begin("Game Preview - Debug", nullptr, ImGuiWindowFlags_NoDocking))
			{
				static char text[64] = "0123456789+-./%";
				static u32 color = 0xFFFFFFFF;
				static SprTransform transform = SprTransform::FromTL(vec2(0.0f));
				Gui::InputText("Text", text, sizeof(text));
				Gui::ColorEdit4_U32("Color", &color);

				Gui::DragFloat2("Position", &transform.Position[0], 1.0f);
				Gui::SliderFloat2("Pivot", &transform.Pivot[0], 0.0f, 1.0f);
				Gui::DragFloat2("Scale", &transform.Scale[0], 0.1f);
				if (Gui::DragFloat("Scale (Uniform)", &transform.Scale[0], 0.1f)) { transform.Scale = vec2(transform.Scale[0]); }
				Gui::SliderFloat("Rotation", &transform.Rotation.Radians, 0.0f, PI * 2.0f);

				DrawGamePreviewNumericText(context.Gfx, Camera, drawList, transform, text, color);
			}
			Gui::End();
#endif

			const b8 rollStretch = (context.Chart.RollStretchViewType == ERollStretchViewType::Jiro2);
			drawList->ChannelsSetCurrent(3);
			ForEachNoteOnNoteLane(*course, branch, rollStretch, scrollPosToView, [&](const ForEachNoteLaneData& it)
			{
				vec2 laneHeadOrig = Camera.GetNoteCoordinatesLane(hitCirclePosLane, cursorTimeOrAnimated, cursorHBScrollBeatOrAnimated, it.Time, it.Beat, it.Tempo, it.ScrollSpeed, it.ScrollType, pxWorldPer4Beats, context.Chart.ScrollSpeedViewType, tempoChanges, jposScrollChanges);
				vec2 laneTailOrig = (it.Tail.Beat == it.Beat) ? laneHeadOrig : Camera.GetNoteCoordinatesLane(hitCirclePosLane, cursorTimeOrAnimated, cursorHBScrollBeatOrAnimated, it.Tail.Time, it.Tail.Beat, it.Tail.Tempo, it.Tail.ScrollSpeed, it.Tail.ScrollType, pxWorldPer4Beats, context.Chart.ScrollSpeedViewType, tempoChanges, jposScrollChanges);

				const Time timeSinceHeadHit = TimeSinceNoteHit(it.Time, cursorTimeOrAnimated);
				const Time timeSinceTailHit = TimeSinceNoteHit(it.Tail.Time, cursorTimeOrAnimated);

				// sudden move
				Time positionTime = cursorTimeOrAnimated;
				auto positionHBScrollBeat = cursorHBScrollBeatOrAnimated;
				Time positionTimeEnd = cursorTimeOrAnimated;
				auto positionHBScrollBeatEnd = cursorHBScrollBeatOrAnimated;
				Time suddenMoveOffsetHead = Time::FromMS(std::trunc(it.Sudden.MovementOffset.ToMS())); // TJAP3 behavior
				Time suddenMoveOffsetTail = Time::FromMS(std::trunc(it.Tail.Sudden.MovementOffset.ToMS())); // TJAP3 behavior
				Time suddenMoveTimeHead = it.Time - suddenMoveOffsetHead;
				Time suddenMoveTimeTail = !rollStretch ? suddenMoveTimeHead : it.Tail.Time - suddenMoveOffsetTail;
				b8 isPreMoveHead = !(cursorTimeOrAnimated >= suddenMoveTimeHead);
				b8 isPreMoveTail = !(cursorTimeOrAnimated >= suddenMoveTimeTail);
				if (isPreMoveHead) {
					positionTime = suddenMoveTimeHead;
					positionHBScrollBeat = course->TempoMap.ToHBScrollBeat(course->TempoMap.TimeToBeat(positionTime, true), positionTime);
				}
				if (isPreMoveTail) {
					positionTimeEnd = suddenMoveTimeTail;
					positionHBScrollBeatEnd = course->TempoMap.ToHBScrollBeat(course->TempoMap.TimeToBeat(positionTimeEnd, true), positionTimeEnd);
				}
				vec2 laneHeadMove = !isPreMoveHead ? laneHeadOrig : Camera.GetNoteCoordinatesLane(hitCirclePosLane, positionTime, positionHBScrollBeat, it.Time, it.Beat, it.Tempo, it.ScrollSpeed, it.ScrollType, pxWorldPer4Beats, scrollPosViewType, tempoChanges, jposScrollChanges);
				vec2 laneTailMove = !isPreMoveTail ? laneTailOrig : Camera.GetNoteCoordinatesLane(hitCirclePosLane, positionTimeEnd, positionHBScrollBeatEnd, it.Tail.Time, it.Tail.Beat, it.Tail.Tempo, it.Tail.ScrollSpeed, it.Tail.ScrollType, pxWorldPer4Beats, scrollPosViewType, tempoChanges, jposScrollChanges);

				// TJAP3 behavior
				laneHeadMove.y = laneHeadOrig.y;
				laneTailMove.y = laneTailOrig.y;

				// sudden show
				const Time suddenShowTimeHead = it.Time - it.Sudden.AppearanceOffset;
				const Time suddenShowTimeTail = !rollStretch ? suddenShowTimeHead : it.Tail.Time - it.Tail.Sudden.AppearanceOffset;
				b8 isVisibleHead = (cursorTimeOrAnimated >= suddenShowTimeHead);
				b8 isVisibleTail = (cursorTimeOrAnimated >= suddenShowTimeTail);
				b8 isVisibleBody = true;
				b8 isVisible = (isVisibleHead || isVisibleTail);

				// snake in
				vec2 laneHead = laneHeadMove, laneTail = laneTailMove;
				if (it.Beat != it.Tail.Beat) {
					// Range of interpolated sudden appear offset to show
					auto shownRangeSudden = (suddenShowTimeHead <= suddenShowTimeTail) ? std::pair{ suddenShowTimeHead, cursorTimeOrAnimated }
						: std::pair{ cursorTimeOrAnimated, suddenShowTimeTail };
					// Range of roll body to show, in chart time
					auto shownRangePos = ConvertRangeInterval(suddenShowTimeHead.Seconds, suddenShowTimeTail.Seconds, it.Time, it.Tail.Time, shownRangeSudden.first.Seconds, shownRangeSudden.second.Seconds);
					if (!IntervalIntersected(shownRangePos.first, shownRangePos.second, it.Time, it.Tail.Time)) {
						isVisibleBody = false;
					} else {
						shownRangePos = std::pair{
							RClamp(shownRangePos.first, it.Time, it.Tail.Time),
							RClamp(shownRangePos.second, it.Time, it.Tail.Time),
						};
						if (IsBalloonNote(it.OriginalNote->Type)) {
							shownRangePos = std::pair{
								ClampBot(shownRangePos.first, ClampTop(cursorTimeOrAnimated, it.Tail.Time)),
								ClampBot(shownRangePos.second, ClampTop(cursorTimeOrAnimated, it.Tail.Time)),
							};
						}
						std::tie(laneHead, laneTail) = ConvertRangeInterval(it.Time.Seconds, it.Tail.Time.Seconds, laneHeadMove, laneTailMove, shownRangePos.first.Seconds, shownRangePos.second.Seconds);
					}
				}
				// finite check
				if (!(isfinite(laneHead.x) && isfinite(laneHead.y)))
					isVisibleHead = false;
				if (!(isfinite(laneTail.x) && isfinite(laneTail.y)))
					isVisibleTail = false;

				// handle normal visibility rules
				if (IsRegularNote(it.OriginalNote->Type)) {
					isVisible = isVisibleHead && (doBoxSelectThisFrame || it.OriginalNote->IsSelected || Camera.IsPointVisibleOnLane(laneHead.x));
					if (timeSinceHeadHit >= Time::Zero()) {
						isVisible = isVisibleHead = isVisibleTail = true;
					}
					if (timeSinceHeadHit > GetTotalGameNoteHitAnimationDuration(it.OriginalNote->Type))
						isVisible = isVisibleHead = isVisibleTail = false;
				}
				else {
					if (TJA::GetSuddenActiveState(it.Sudden).HideRollActive)
						isVisibleHead = isVisibleBody = false;
					if (TJA::GetSuddenActiveState(!rollStretch ? it.Sudden : it.Tail.Sudden).HideRollActive)
						isVisibleTail = isVisibleBody = false;
					// 0-length body as tail
					if (!isVisibleBody && !isVisibleHead && isVisibleTail) {
						isVisibleBody = true;
						laneHead = laneTail;
					}

					if (IsBalloonNote(it.OriginalNote->Type)) {
						if (timeSinceTailHit >= Time::Zero()) {
							laneHead = laneTail;
							isVisible = isVisibleHead = isVisibleTail = isVisibleBody = false;
						}
						else if (timeSinceHeadHit >= Time::Zero() && isVisibleHead)
							laneHead = hitCirclePosLane;
					}
					else { // is bar roll note
						// flying notes in screen?
						isVisible = (timeSinceHeadHit >= Time::Zero() && timeSinceTailHit <= GameNoteHitAnimationDuration)
							// roll body in screen?
							|| (isVisibleBody && Camera.IsRangeVisibleOnLane(Min(laneHead.x, laneTail.x), Max(laneHead.x, laneTail.x)))
							|| (isVisibleHead && Camera.IsRangeVisibleOnLane(laneHead.x, laneHead.x))
							|| (isVisibleTail && Camera.IsRangeVisibleOnLane(laneTail.x, laneTail.x));
					}
				}
				if (isVisible) {
					ReverseNoteDrawBuffer.push_back(DeferredNoteDrawData{
						NoteAttr{ it }, it.OriginalNote, it.Tail,
						laneHead, laneTail,
						isVisibleHead, isVisibleTail, isVisibleBody,
					});
				}
			});

			b8 balloonPopCountDrawn = false; // prevent long pop count text from overlapping with long combo text
			b8 cursorInfoShown = false;
			const Beat drummrollHitInterval = GetGridBeatSnap(*Settings.General.DrumrollAutoHitBarDivision);
			for (auto it = ReverseNoteDrawBuffer.rbegin(); it != ReverseNoteDrawBuffer.rend(); it++)
			{
				const auto game = LastEventAtOrDefault<GenericList::GameTypeChanges>(*course, it->OriginalNote->BeatTime).Type;
				const auto hit = GetBongoHit(it->OriginalNote->Type, game);
				const Time timeSinceHit = TimeSinceNoteHit(it->Time, cursorTimeOrAnimated);
				vec2 laneHeadDisplay = it->LaneHead;
				vec2 laneTailDisplay = it->LaneTail;

				if (IsLongNote(it->OriginalNote->Type))
				{
					if (IsBalloonNote(it->OriginalNote->Type))
					{
						b8 afterHit = (timeSinceHit >= Time::Zero());
						vec2 headPos = afterHit ? hitCirclePosLane : it->LaneHead; // head might be detached
						if (IsFuseRoll(it->OriginalNote->Type) && it->HasBody)
							DrawGamePreviewNoteDuration(context.Gfx, Camera, drawList, Camera.LaneToWorldSpace(it->LaneHead.x, it->LaneHead.y), Camera.LaneToWorldSpace(it->LaneTail.x, it->LaneTail.y), it->OriginalNote->Type, game);
						if (it->HasHead || afterHit) {
							laneHeadDisplay = headPos;
							DrawGamePreviewNote(context.Gfx, Camera, drawList, Camera.LaneToWorldSpace(headPos.x, headPos.y), it->Tempo, it->ScrollDirectionView, it->OriginalNote->Type, game, cursorTimeOrAnimated);
						}
						DrawGamePreviewNoteSEText(context.Gfx, Camera, drawList, Camera.LaneToWorldSpace(headPos.x, headPos.y), {}, it->Tempo, it->ScrollDirectionView, it->OriginalNote->TempSEType, it->HasHead || afterHit, it->HasEnd, it->HasBody);
						if (afterHit) {
							drawList->ChannelsSetCurrent(4);
							DrawGamePreviewNumericText(context.Gfx, Camera, drawList, SprTransform::FromCenter(Camera.LaneToWorldSpace(headPos.x, headPos.y)),
								std::to_string(it->OriginalNote->BalloonPopCount).c_str(), 0xFFFFFFFF);
							balloonPopCountDrawn = true;
							drawList->ChannelsSetCurrent(3);
						}
					}
					else
					{
						const i32 maxHitCount = (it->OriginalNote->BeatDuration / drummrollHitInterval);
						const Beat hitIntervalRoundedDuration = (drummrollHitInterval * maxHitCount);

						i32 drumrollHitsSoFar = 0;
						if (timeSinceHit >= Time::Zero())
						{
							for (Beat subBeat = hitIntervalRoundedDuration; subBeat >= Beat::Zero(); subBeat -= drummrollHitInterval)
							{
								const Time subHitTime = course->TempoMap.BeatToTime(it->OriginalNote->BeatTime + subBeat) + it->OriginalNote->TimeOffset;
								if (subHitTime <= cursorTimeOrAnimated)
									drumrollHitsSoFar++;
							}
						}

						const f32 hitPercentage = ConvertRangeClampOutput(0.0f, static_cast<f32>(ClampBot(maxHitCount, 4)), 0.0f, 1.0f, static_cast<f32>(drumrollHitsSoFar));
						if (it->HasBody)
						{
							const vec2 head = Camera.LaneToWorldSpace(it->LaneHead.x, it->LaneHead.y);
							const vec2 tail = Camera.LaneToWorldSpace(it->LaneTail.x, it->LaneTail.y);
							DrawGamePreviewNoteDuration(context.Gfx, Camera, drawList, head, tail, it->OriginalNote->Type, game,
								InterpolateDrumrollHitColor(it->OriginalNote->Type, hitPercentage));
						}
						if (it->HasHead)
							DrawGamePreviewNote(context.Gfx, Camera, drawList, Camera.LaneToWorldSpace(it->LaneHead.x, it->LaneHead.y), it->Tempo, it->ScrollDirectionView, it->OriginalNote->Type, game, cursorTimeOrAnimated);
						DrawGamePreviewNoteSEText(context.Gfx, Camera, drawList, Camera.LaneToWorldSpace(it->LaneHead.x, it->LaneHead.y), Camera.LaneToWorldSpace(it->LaneTail.x, it->LaneTail.y), it->Tempo, it->ScrollDirectionView, it->OriginalNote->TempSEType, it->HasHead, it->HasEnd, it->HasBody, hit);

						if (timeSinceHit >= Time::Zero())
						{
							for (Beat subBeat = hitIntervalRoundedDuration; subBeat >= Beat::Zero(); subBeat -= drummrollHitInterval)
							{
								const Time subHitTime = course->TempoMap.BeatToTime(it->OriginalNote->BeatTime + subBeat) + it->OriginalNote->TimeOffset;
								const Time timeSinceSubHit = TimeSinceNoteHit(subHitTime, cursorTimeOrAnimated);
								// `>` to avoid displaying extra notes when editing (still fails sometimes)
								if (timeSinceSubHit > Time::Zero() && timeSinceSubHit <= GameNoteHitAnimationDuration)
								{
									// TODO: Scale duration, animation speed and path by extended lane width
									const auto hitAnimation = GetNoteHitPathAnimation(timeSinceSubHit, Camera.ExtendedLaneWidthFactor(), nLanes, iLane, it->OriginalNote->Type);
									const vec2 laneOrigin = Camera.GetHitCircleCoordinatesLane(jposScrollChanges, subHitTime, tempoChanges);
									const vec2 noteCenter = Camera.LaneToWorldSpace(laneOrigin.x, laneOrigin.y) + hitAnimation.PositionOffset;

									if (hitAnimation.AlphaFadeOut >= 1.0f)
										DrawGamePreviewNote(context.Gfx, Camera, drawList, noteCenter, it->Tempo, it->ScrollDirectionView,
											RollHitType(it->OriginalNote->Type, game, subBeat / drummrollHitInterval), game, cursorTimeOrAnimated, hitAnimation);
								}
							}
						}
					}
				}
				else
				{
					// TODO: Instead of offseting the lane x position just draw as HitCenter + PositionOffset directly (?)
					auto hitAnimation = GetNoteHitPathAnimation(timeSinceHit, Camera.ExtendedLaneWidthFactor(), nLanes, iLane, it->OriginalNote->Type);
					const vec2 noteOrigin = (timeSinceHit < Time::Zero()) ? it->LaneHead
						: Camera.GetHitCircleCoordinatesLane(jposScrollChanges, it->Time, tempoChanges); // keep flying note's start position
					laneTailDisplay = laneHeadDisplay = noteOrigin + hitAnimation.PositionOffset;
					const vec2 noteCenter = Camera.LaneToWorldSpace(laneHeadDisplay.x, laneHeadDisplay.y);

					if (hitAnimation.AlphaFadeOut >= 1.0f)
						DrawGamePreviewNote(context.Gfx, Camera, drawList, noteCenter, it->Tempo, it->ScrollDirectionView, it->OriginalNote->Type, game, cursorTimeOrAnimated, hitAnimation, nLanes, iLane);

					if (timeSinceHit <= Time::Zero())
						DrawGamePreviewNoteSEText(context.Gfx, Camera, drawList, noteCenter, {}, it->Tempo, it->ScrollDirectionView, it->OriginalNote->TempSEType, it->HasHead, it->HasEnd, it->HasBody, hit);

					if (const f32 whiteAlpha = (hitAnimation.WhiteFadeIn * hitAnimation.AlphaFadeOut); whiteAlpha > 0.0f)
					{
						// TODO: ...
						// const auto radii = IsBigNote(it->OriginalNote->Type) ? GameRefNoteRadiiBig : GameRefNoteRadiiSmall;
						// drawList->AddCircleFilled(Camera.RefToScreenSpace(refSpaceCenter), Camera.RefToScreenScale(radii.BlackOuter), ImColor(1.0f, 1.0f, 1.0f, whiteAlpha));
					}
				}

				// Select box
				if ((!context.CompareMode || isFocusedLane) && (it->OriginalNote->IsSelected || doBoxSelectThisFrame)) {
					const auto hitBoxSize = vec2(Camera.WorldToScreenScale((IsBigNote(it->OriginalNote->Type) ? GameSelectedNoteHitBoxSizeBig : GameSelectedNoteHitBoxSizeSmall)));
					const auto hitBoxHead = Rect::FromCenterSize(Camera.LaneToScreenSpace(laneHeadDisplay), hitBoxSize);
					const auto hitBoxTail = Rect::FromCenterSize(Camera.LaneToScreenSpace(laneTailDisplay), hitBoxSize);

					if (doBoxSelectThisFrame) {
						const Rect screenSelection = { Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.GetMin()), Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.GetMax()) };
						const b8 isInsideSelectionBox = screenSelection.Overlaps(hitBoxHead) || screenSelection.Overlaps(hitBoxTail);

						b8 isSelected = it->OriginalNote->IsSelected;
						switch (BoxSelection.Action) {
						case BoxSelectionAction::Clear: { isSelected = isInsideSelectionBox; } break;
						case BoxSelectionAction::Add: { if (isInsideSelectionBox) isSelected = true; } break;
						case BoxSelectionAction::Sub: { if (isInsideSelectionBox) isSelected = false; } break;
						case BoxSelectionAction::XOR: { isSelected ^= isInsideSelectionBox; } break;
						}
						it->OriginalNote->IsSelected = isSelected;
					}

					if (it->OriginalNote->IsSelected) {
						drawList->ChannelsSetCurrent(4); // above notes

						auto drawBox = [&](const ChartTimeline::TempDrawSelectionBox& box, b8 isHead = true)
						{
							drawList->AddRectFilled(box.ScreenSpaceRect.TL, box.ScreenSpaceRect.BR, box.FillColor);
							drawList->AddRect(box.ScreenSpaceRect.TL, box.ScreenSpaceRect.BR, box.BorderColor);

							const auto buttonRect = Intersect(box.ScreenSpaceRect, Camera.ScreenSpaceViewportRect);
							if (buttonRect.GetWidth() <= 0 || buttonRect.GetHeight() <= 0)
								return;

							Gui::SetCursorScreenPos(buttonRect.TL);
							char buffer[32]; std::string_view(buffer, sprintf_s(buffer, isHead ? "Selected_%p" : "SelectedEnd_%p", it->OriginalNote));
							Gui::InvisibleButton(buffer, buttonRect.GetSize(), ImGuiButtonFlags_AllowOverlap);
							if (ImGui::BeginItemTooltip()) {
								const b8 isLong = (it->OriginalNote->BeatDuration > Beat::Zero());
								const auto relLaneHead = (it->LaneHead - hitCirclePosLane) / GameCamera::ScaleFrom720p;
								const auto relLaneTail = (it->LaneTail - hitCirclePosLane) / GameCamera::ScaleFrom720p;
								auto fmt = [&](auto&& format)
								{
									std::string res = format(*it, relLaneHead);
									if (isLong) {
										std::string right = format(it->Tail, relLaneTail);
										if (right != res)
											res += " - " + right;
									}
									return res;
								};
								ImGui::Text("%s: %s", UI_Str("EVENT_PROP_NOTE_TYPE"), NoteTypeLabel(it->OriginalNote->Type).c_str());
								if (!course->GameTypeChanges.empty())
									ImGui::Text("%s: %s", UI_Str("EVENT_GAME_TYPE"), TJA::GameTypeName(game));
								ImGui::TextUnformatted("Position: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{ return "(" + ASCII::ToString(pos.x) + ", " + ASCII::ToString(pos.y) + ") px @ 720p"; }));
								ImGui::TextUnformatted("Time: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{ return attr.Time.ToString(true); }));
								ImGui::TextUnformatted("Internal Beat: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{ return attr.Beat.ToString(true, true) + " beats"; }));
								ImGui::TextUnformatted("HBScroll Beat: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{
									auto ticksHBScrollBeat = tempoChanges.ToHBScrollBeat(attr.Beat, attr.Time);
									return ASCII::ToString(ticksHBScrollBeat, true) + " beats";
								}));
								ImGui::TextUnformatted("Tempo: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{ return ASCII::ToString(attr.Tempo.BPM) + " BPM"; }));
								ImGui::TextUnformatted("HiSpeed: " + fmt([&](const NoteAttr& attr, const vec2& pos)
									{ return attr.HiSpeed.toStringCompat("x") + "x (" + ScrollSpeedToBPM(attr.HiSpeed, attr.Tempo).toStringCompat(" BPM") + " BPM)"; }));
								ImGui::TextUnformatted("Scroll: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{ return attr.ScrollSpeed.toStringCompat("x") + "x (" + ScrollSpeedToBPM(attr.ScrollSpeed, attr.Tempo).toStringCompat(" BPM") + " BPM)"; }));
								ImGui::TextUnformatted("ScrollType: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{ return UI_StrRuntime(ToI18nString(attr.ScrollType)); }));
								ImGui::TextUnformatted("Sudden: " + fmt([&](const NoteAttr& attr, const vec2& pos)
								{
									std::string res = ASCII::ToString(attr.Sudden.AppearanceOffset.Seconds) + "s (show), " + ASCII::ToString(attr.Sudden.MovementOffset.Seconds) + "s (move)";
									if (attr.Sudden.HideRoll)
										res += ", hide roll";
									return res;
								}));

								if (IsBalloonNote(it->OriginalNote->Type))
									ImGui::TextUnformatted("Pop count: " + ASCII::ToString(it->OriginalNote->BalloonPopCount)
										+ " (" + ASCII::ToString(it->OriginalNote->BalloonPopCount / (it->Tail.Time - it->Time).Seconds) + " hits/s)");

								ImGui::EndTooltip();
							}
						};

						drawBox({ hitBoxHead, TimelineSelectedNoteBoxBackgroundColor, TimelineSelectedNoteBoxBorderColor });
						if (it->OriginalNote->BeatDuration > Beat::Zero())
							drawBox({ hitBoxTail, TimelineSelectedNoteBoxBackgroundColor, TimelineSelectedNoteBoxBorderColor }, false);

						if (!cursorInfoShown) {
							Gui::SetCursorScreenPos(Camera.ScreenSpaceViewportRect.TL);
							auto guiCursorX = Gui::GetCursorPosX();
							ImGui::TextUnformatted("Current Time: " + cursorTimeOrAnimated.ToString(true));
							Gui::SetCursorPosX(guiCursorX);
							ImGui::TextUnformatted("Internal Beat: " + cursorBeatOrAnimatedTrunc.ToString(true, true) + " beats");
							Gui::SetCursorPosX(guiCursorX);
							ImGui::TextUnformatted("HBScroll Beat: " + ASCII::ToString(cursorHBScrollBeatOrAnimated, true) + " beats");
							cursorInfoShown = true;
						}

						drawList->ChannelsSetCurrent(3);
					}
				}
			}
			ReverseNoteDrawBuffer.clear();

			// NOTE: Draw combo count at the hit circle position using Combo.png
			{
				const SortedNotesList& notes = course->GetNotes(branch);
				const Note* lastHitNote = notes.TryFindLastAtBeat(cursorBeatOrAnimatedTrunc);
				if (lastHitNote != nullptr && lastHitNote->TempComboCount > 0 && !(nLanes > 2 && balloonPopCountDrawn))
				{
					constexpr std::string_view sprFontComboCharSet = "0123456789";
					constexpr size_t sprFontComboCharCount = sprFontComboCharSet.size();
					constexpr f32 sprBaseScale = SprDescTable[EnumToIndex(SprID::Game_Font_Combo)].BaseScale;
					const SprInfo sprInfo = context.Gfx.GetInfo(SprID::Game_Font_Combo);
					const vec2 digitSrcSize = vec2(sprInfo.SourceSize.x / f32{ sprFontComboCharCount }, sprInfo.SourceSize.y);
					const f32 sheetW = sprInfo.SourceSize.x;

					char comboStr[16];
					const i32 comboLen = sprintf_s(comboStr, "%d", lastHitNote->TempComboCount);

					const auto& display = GetGameComboDisplay(nLanes);
					const f32 digitScale = Camera.WorldToScreenScaleFactor * display.DigitScale / sprBaseScale;
					const vec2 digitSize = digitSrcSize * digitScale;

					const vec2 padding = vec2{ display.PaddingX, display.PaddingY } * digitScale;
					const vec2 digitStep = digitSize + padding;
					const vec2 comboWorldOffset = (nLanes > 2) ? vec2{ 0, 0 }
						: (iLane == 1) ? vec2{ 0.0f, GameHitCircle.OuterOutlineRadius + GameLaneSlice.Footer + display.PaddingY }
					: vec2{ 0.0f, -GameHitCircle.OuterOutlineRadius - display.PaddingY };
					const vec2 comboWorldPos = Camera.LaneToWorldSpace(hitCirclePosLane.x, hitCirclePosLane.y) + comboWorldOffset;
					const vec2 totalSize = vec2{ digitStep.x * comboLen, digitStep.y } - padding;

					vec2 comboScreenPos = Camera.WorldToScreenSpace(comboWorldPos);
					vec2 marginTL = totalSize * vec2{ (nLanes > 2) ? 0.5f : 0.5f, 0.5f };
					vec2 marginBR = totalSize - marginTL;
					comboScreenPos = Max(Camera.ScreenSpaceViewportRect.TL + marginTL, Min(comboScreenPos, Camera.ScreenSpaceViewportRect.BR - marginBR));
					const vec2 startPos = comboScreenPos - marginTL;

					for (i32 i = 0; i < comboLen; i++)
					{
						const i32 digit = comboStr[i] - '0';
						const f32 u0 = (digit * digitSrcSize.x) / sheetW;
						const f32 u1 = ((digit + 1) * digitSrcSize.x) / sheetW;
						const vec2 p0 = startPos + vec2(digitStep.x * i, 0.0f);
						const vec2 p1 = p0 + vec2(digitSize.x, digitSize.y);

						const float foreOpacity = 63.0f / 255;
						drawList->ChannelsSetCurrent(2);
						context.Gfx.DrawSprite(drawList, SprID::Game_Font_Combo, p0, p1, vec2(u0, 0.0f), vec2(u1, 1.0f), Gui::ColorU32WithNewAlpha(IM_COL32_WHITE, 1 - std::pow(foreOpacity, 2))); // due to pre-multiplied alpha
						drawList->ChannelsSetCurrent(4);
						context.Gfx.DrawSprite(drawList, SprID::Game_Font_Combo, p0, p1, vec2(u0, 0.0f), vec2(u1, 1.0f), Gui::ColorU32WithNewAlpha(IM_COL32_WHITE, foreOpacity));
					}
				}
			}
		}

		drawList->PopClipRect();

		// NOTE: Mouse selection box, draw outside frame space
		if (BoxSelection.IsActive)
		{
			drawList->ChannelsSetCurrent(4);

			drawList->AddRectFilled(
				Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.TL),
				Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.BR), TimelineBoxSelectionBackgroundColor);
			drawList->AddRect(
				Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.TL),
				Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.BR), TimelineBoxSelectionBorderColor);

			if (BoxSelection.Action != BoxSelectionAction::Clear)
			{
				const f32 radius = GuiScale(TimelineBoxSelectionRadius);
				const f32 linePadding = GuiScale(TimelineBoxSelectionLinePadding);
				const f32 lineThickness = ClampBot(Round(TimelineBoxSelectionLineThickness * GuiScaleFactorCurrent / 2.0f) * 2.0f, TimelineBoxSelectionLineThickness);

				const vec2 center = Camera.WorldToScreenSpace(BoxSelection.WorldSpaceRect.TL);
				drawList->AddCircleFilled(center, radius, TimelineBoxSelectionFillColor);
				drawList->AddCircle(center, radius, TimelineBoxSelectionBorderColor);
				{
					const Rect horizontal = Rect::FromCenterSize(center, vec2((radius - linePadding) * 2.0f, lineThickness));
					const Rect vertical = Rect::FromCenterSize(center, vec2(lineThickness, (radius - linePadding) * 2.0f));

					if (BoxSelection.Action == BoxSelectionAction::Add)
					{
						drawList->AddRectFilled(horizontal.TL, horizontal.BR, TimelineBoxSelectionInnerColor);
						drawList->AddRectFilled(vertical.TL, vertical.BR, TimelineBoxSelectionInnerColor);
					}
					else if (BoxSelection.Action == BoxSelectionAction::Sub)
					{
						drawList->AddRectFilled(horizontal.TL, horizontal.BR, TimelineBoxSelectionInnerColor);
					}
					else if (BoxSelection.Action == BoxSelectionAction::XOR)
					{
						drawList->AddCircleFilled(center, GuiScale(TimelineBoxSelectionXorDotRadius), TimelineBoxSelectionInnerColor);
					}
				}
			}
		}
	}
}
