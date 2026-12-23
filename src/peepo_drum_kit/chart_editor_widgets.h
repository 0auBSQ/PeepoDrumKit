#pragma once
#include "core_types.h"
#include "core_string.h"
#include "chart.h"
#include "chart_editor_timeline.h"
#include "chart_editor_context.h"
#include "chart_editor_theme.h"
#include "imgui/imgui_include.h"
#include "imgui/backend/imgui_custom_draw.h"

namespace PeepoDrumKit
{
	struct LoadingTextAnimation
	{
		b8 WasLoadingLastFrame = false;
		u8 RingIndex = 0;
		f32 AccumulatedTimeSec = 0.0f;

		cstr UpdateFrameAndGetText(b8 isLoadingThisFrame, f32 deltaTimeSec);
	};

	struct TempoTapCalculator
	{
		i32 TapCount = 0;
		Tempo LastTempo = Tempo(0.0f);
		Tempo LastTempoMin = Tempo(0.0f), LastTempoMax = Tempo(0.0f);
		CPUStopwatch FirstTap = CPUStopwatch::StartNew();
		CPUStopwatch LastTap = CPUStopwatch::StartNew();
		Time ResetThreshold = Time::FromSec(2.0);

		inline b8 HasTimedOut() const { return ResetThreshold > Time::Zero() && LastTap.GetElapsed() >= ResetThreshold; }
		inline void Reset() { FirstTap.Stop(); TapCount = 0; LastTempo = LastTempoMin = LastTempoMax = Tempo(0.0f); }
		inline void Tap()
		{
			if (ResetThreshold > Time::Zero() && LastTap.Restart() >= ResetThreshold)
				Reset();
			FirstTap.Start();
			LastTempo = CalculateTempo(TapCount++, FirstTap.GetElapsed());
			LastTempoMin.BPM = (TapCount <= 2) ? LastTempo.BPM : Min(LastTempo.BPM, LastTempoMin.BPM);
			LastTempoMax.BPM = (TapCount <= 2) ? LastTempo.BPM : Max(LastTempo.BPM, LastTempoMax.BPM);
		}

		static constexpr Tempo CalculateTempo(i32 tapCount, Time elapsed) { return Tempo((tapCount <= 0) ? 0.0f : static_cast<f32>(60.0 * tapCount / elapsed.ToSec())); }
	};

	std::string NoteTypeLabel(NoteType type);

	struct ChartHelpWindow
	{
		void DrawGui(ChartContext& context);
	};

	struct ChartUpdateNotesWindow
	{
		void DrawGui(ChartContext& context);
	};

	struct ChartChartStatsWindow
	{
		void DrawGui(ChartContext& context);
	};

	struct ChartUndoHistoryWindow
	{
		void DrawGui(ChartContext& context);
	};

	struct TempoCalculatorWindow
	{
		TempoTapCalculator Calculator = {};
		void DrawGui(ChartContext& context);
	};

	struct ChartInspectorWindow
	{
		// NOTE: Temp buffer only valid within the scope of the function
		struct TempChartItem { 
			GenericList List; 
			size_t Index; 
			GenericMemberFlags AvailableMembers; 
			AllGenericMembersUnionArray MemberValues; 
			Tempo BaseScrollTempo; 

			TempChartItem() {

			}
			TempChartItem(const TempChartItem& other) {
				List = other.List;
				Index = other.Index;
				AvailableMembers = other.AvailableMembers;
				MemberValues = other.MemberValues;
				BaseScrollTempo = other.BaseScrollTempo;
			}
		};
		std::vector<TempChartItem> SelectedItems;

		void DrawGui(ChartContext& context, const ChartTimeline& timeline);
	};

	struct ChartPropertiesWindowIn 
	{ 
		b8 IsSongAsyncLoading; 
		b8 IsJacketAsyncLoading; 
	};
	struct ChartPropertiesWindowOut 
	{ 
		b8 BrowseOpenSong; 
		b8 LoadNewSong; 
		std::string NewSongFilePath; 
		b8 BrowseOpenJacket;
		b8 LoadNewJacket;
		std::string NewJacketFilePath;
	};
	struct ChartPropertiesWindow
	{
		std::string SongFileNameInputBuffer;
		LoadingTextAnimation SongLoadingTextAnimation {};
		b8 DifficultySliderStarsFitOnScreenLastFrame = false;
		b8 DifficultySliderStarsWasHoveredLastFrame = false;
		std::string JacketFileNameInputBuffer;
		LoadingTextAnimation JacketLoadingTextAnimation{};

		enum class EFocus: u8 { None, Focus, Scroll };
		EFocus FocusCoursePropertyHeaderNextFrame = EFocus::None;

		void DrawGui(ChartContext& context, const ChartPropertiesWindowIn& in, ChartPropertiesWindowOut& out);
	};

	struct ChartEventWidgetHelpers {
		using Impl = struct ChartEventWidgetHelpersImpl; // defined in chart_editor_widgets.cpp
		Impl* GetImpl(ChartContext& context, ChartTimeline& timeline, ChartCourse& course);

		// define after Impl's definition
		ChartEventWidgetHelpers();
		~ChartEventWidgetHelpers();

	private:
		Impl* impl = nullptr;
	};

	struct ChartTempoWindow
	{
		void DrawGui(ChartContext& context, ChartTimeline& timeline, ChartEventWidgetHelpers& pHelpers);
	};

	struct ChartLyricsWindow
	{
		std::string LyricInputBuffer;
		std::string AllLyricsBuffer, AllLyricsCopyOnMadeActive;
		b8 IsLyricInputActiveThisFrame, IsLyricInputActiveLastFrame;
		b8 IsAllLyricsInputActiveThisFrame, IsAllLyricsInputActiveLastFrame;

		void DrawGui(ChartContext& context, ChartTimeline& timeline, ChartEventWidgetHelpers& pHelpers);
	};

	struct GameCamera
	{
		static constexpr f32 JPosMoveCoordHeight = 720.0f;
		static constexpr f32 ScaleFrom720p = 1080 / 720.0f;

		Rect ScreenSpaceViewportRect {};
		f32 WorldToScreenScaleFactor = 1.0f;
		vec2 WorldSpaceSize {};
		Rect LaneRect {};

		constexpr f32 LaneWidth() const { return LaneRect.GetWidth(); }
		constexpr f32 ExtendedLaneWidthFactor() const { return LaneRect.GetWidth() / GameLaneStandardWidth; }

		constexpr f32 WorldToScreenScale(f32 worldScale) const { return worldScale * WorldToScreenScaleFactor; }
		constexpr vec2 WorldToScreenScale(vec2 worldScale) const { return worldScale * WorldToScreenScaleFactor; }
		constexpr vec2 WorldToScreenSpace(vec2 worldSpace) const { return ScreenSpaceViewportRect.TL + (worldSpace * WorldToScreenScaleFactor); }

		constexpr vec2 ScreenToWorldSpace(vec2 screenSpace) const { return (screenSpace - ScreenSpaceViewportRect.TL) / WorldToScreenScaleFactor; }

		constexpr vec2 JPOSScrollToLaneSpace(const vec2& jPosCoord) const
		{
			f32 coordRatio = GameWorldStandardHeight / JPosMoveCoordHeight;
			return jPosCoord * coordRatio;
		}

		vec2 GetHitCircleCoordinatesJPOSScroll(const SortedJPOSScrollChangesList& jposScrollChanges, Time timeStamp, const TempoMapAccessor& tempoMapAccessor) const
		{
			if (jposScrollChanges.empty())
				return { 0, 0 };

			f32 x = 0;
			f32 y = 0;
			Time jposTimeStamp = tempoMapAccessor.BeatToTime(jposScrollChanges[0].BeatTime);
			Time nextJposTimeStamp;
			for (size_t i = 0; i < jposScrollChanges.size() && timeStamp >= jposTimeStamp; i++) {
				JPOSScrollChange jposChange = jposScrollChanges[i];
				nextJposTimeStamp = !(i + 1 < jposScrollChanges.size()) ? Time::FromSec(F32Max)
					: tempoMapAccessor.BeatToTime(jposScrollChanges[i + 1].BeatTime);

				Complex jposMove = jposChange.Move;
				Time jposDuration = Time::FromSec(jposChange.Duration);
				Time jposDurationMax = nextJposTimeStamp - jposTimeStamp;

				f32 xMove = jposMove.GetRealPart();
				f32 yMove = jposMove.GetImaginaryPart();

				Time timeSinceJpos = timeStamp - jposTimeStamp;
				f32 timeRatio = (jposDuration <= Time::Zero()) ? 1.f
					: (std::min({ jposDurationMax, jposDuration, timeSinceJpos }) / jposDuration);
				x += xMove * timeRatio;
				y += yMove * timeRatio;
				jposTimeStamp = nextJposTimeStamp;
			}

			return vec2(x, y);
		}

		vec2 GetHitCircleCoordinatesLane(const SortedJPOSScrollChangesList& jposScrollChanges, Time timeStamp, const TempoMapAccessor& tempoMapAccessor) const
		{
			return JPOSScrollToLaneSpace(GetHitCircleCoordinatesJPOSScroll(jposScrollChanges, timeStamp, tempoMapAccessor));
		}

		vec2 GetNoteCoordinatesLane(
			vec2 originLane,
			Time cursorTime,
			ComplexF64 cursorHBScrollBeat,
			Time noteTime,
			Beat noteBeat,
			Tempo tempo,
			Complex scrollSpeed,
			ScrollMethod scrollType,
			f64 pxWorldPer4Beats,
			EScrollPosViewType scrollPosViewType,
			const TempoMapAccessor& tempoMapAccessor,
			const SortedJPOSScrollChangesList& jposScrollChanges
		) const
		{
			return originLane + TimeToLaneSpace(cursorTime, cursorHBScrollBeat, noteTime, noteBeat, tempo, scrollSpeed, scrollType, pxWorldPer4Beats, scrollPosViewType, tempoMapAccessor);
		}

		vec2 GetHitCircleCoordinatesScreen(const SortedJPOSScrollChangesList& jposScrollChanges, Time timeStamp, const TempoMapAccessor& tempoMapAccessor) const
		{
			return LaneToScreenSpace(GetHitCircleCoordinatesLane(jposScrollChanges, timeStamp, tempoMapAccessor));
		}

		// NOTE: Same scale as world space but with (0,0) starting at the hit-circle center point
		constexpr vec2 TimeToLaneSpace(
			Time cursorTime,
			ComplexF64 cursorHBScrollBeat,
			Time noteTime,
			Beat noteBeat,
			Tempo tempo,
			Complex scrollSpeed,
			ScrollMethod scrollType, 
			f64 pxWorldPer4Beats,
			EScrollPosViewType scrollPosViewType,
			const TempoMapAccessor& tempoMapAccessor
		) const
		{
			Complex readaptedScrollSpeed = (scrollType == ScrollMethod::BMSCROLL || scrollPosViewType == EScrollPosViewType::Disabled) ? Complex(1.f, 0.f) : scrollSpeed;
			switch (scrollType) {
				case (ScrollMethod::HBSCROLL):
				case (ScrollMethod::BMSCROLL):
				{
					auto noteHBScrollBeat = tempoMapAccessor.ToHBScrollBeat(noteBeat, noteTime);
					auto posComplex = static_cast<Complex>((readaptedScrollSpeed * noteHBScrollBeat - readaptedScrollSpeed * cursorHBScrollBeat) * (pxWorldPer4Beats / 4));
					return GetScrollPosToView(scrollPosViewType)(posComplex);
				}
				case (ScrollMethod::NMSCROLL):
				default:
				{
					auto posComplex = static_cast<Complex>(((readaptedScrollSpeed * tempo.BPM) / 60.0f) * (noteTime - cursorTime).ToSec_F32() * (pxWorldPer4Beats / 4));
					return GetScrollPosToView(scrollPosViewType)(posComplex);
				}
			}
		}
		constexpr vec2 LaneXToWorldSpace(f32 laneX) const { return (LaneRect.TL + GameHitCircle.Center + vec2(laneX, 0.0f)); }
		constexpr vec2 LaneToWorldSpace(f32 laneX, f32 laneY) const { return (LaneRect.TL + GameHitCircle.Center + vec2(laneX, laneY)); }
		constexpr vec2 LaneToScreenSpace(const vec2& laneCoord) const { return WorldToScreenSpace(LaneToWorldSpace(laneCoord.x, laneCoord.y)); }

		constexpr vec2 WorldToLaneSpace(f32 worldX, f32 worldY) const { return vec2(worldX, worldY) - GameHitCircle.Center - LaneRect.TL; }

		constexpr b8 IsPointVisibleOnLane(f32 laneX, f32 threshold = 280.0f) const { return (laneX >= -threshold) && (laneX <= (LaneWidth() + threshold)); }
		constexpr b8 IsRangeVisibleOnLane(f32 laneHeadX, f32 laneTailX, f32 threshold = 280.0f) const { return (laneTailX >= -threshold) && (laneHeadX <= (LaneWidth() + threshold)); }
	};

	struct ChartGamePreview
	{
		GameCamera Camera = {};

		struct NoteAttr {
			Beat Beat;
			Time Time;
			Tempo Tempo;
			Complex HiSpeed;
			Complex ScrollSpeed;
			vec2 ScrollDirectionView;
			ScrollMethod ScrollType;
			TJA::SuddenParams Sudden;
		};

		struct DeferredNoteDrawData : NoteAttr {
			Note* OriginalNote;
			NoteAttr Tail;
			vec2 LaneHead, LaneTail;
			b8 HasHead, HasEnd, HasBody;
		};
		std::vector<DeferredNoteDrawData> ReverseNoteDrawBuffer;

		b8 IsAnyChildWindowFocused = false;

		using BoxSelectionAction = ChartTimeline::BoxSelectionAction;
		ChartTimeline::BoxSelectionData BoxSelection = {};

	public:
		b8 HasKeyboardFocus() const { return IsAnyChildWindowFocused; }
		void DrawGui(ChartContext& context, Time animatedCursorTime);
	};

	// Other GUI helpers
	b8 GuiInputFraction(cstr label, ivec2* inOutValue, std::optional<ivec2> valueRange,
		i32 step = 0, i32 stepFast = 0,
		const u32* textColorOverride = nullptr, std::string_view divisionText = " / ", int insertButtonCount = 0);
}
