#pragma once
#include "core_types.h"
#include "core_undo.h"
#include "chart.h"
#include "chart_editor_sound.h"
#include "chart_editor_graphics.h"
#include "audio/audio_engine.h"
#include "audio/audio_waveform.h"
#include <set>
#include <optional>
#include <unordered_map>

namespace PeepoDrumKit
{
	struct ChartTimeline;
	struct ChartContext;
	void DrawBranchEvents(ChartContext& context, ChartTimeline& timeline);
	void DrawBranchInspector(ChartContext& context, size_t index);
	std::string BranchCaption(const BranchRange& area);
	inline constexpr const char* BranchNames[] = { "Normal", "Expert", "Master" };

	struct BeatAndTime { Beat Beat; Time Time; };

	// NOTE: Essentially the shared data between all the chart editor components, split into a separate file away from the chart editor to avoid circular #includes
	struct ChartContext : NonCopyable
	{
		ChartProject Chart;
		std::string ChartFilePath;

		// NOTE: Must **ALWAYS** point to a valid course. If "Chart.Courses.empty()" then a new one should automatically be added at the start of the frame before anything else is updated

		ChartCourse* ChartSelectedCourse = nullptr;
		BranchType ChartSelectedBranch = BranchType::Normal;
		size_t SelectedArea = SIZE_MAX;
		bool FocusBranchEvents = false;
		bool FocusBranchInspector = false;
		void OpenBranchEvents() { FocusBranchEvents = true; }
		std::string BranchMessage;

		void SetBranchFromSelection(bool resize);
		void RemoveBranches(size_t index, std::unique_ptr<Undo::Command> other = nullptr);
		bool HasBranchCommand(Beat beat, TJA::ParsedChartCommandType kind) const;
		void EditBranchGoGo(Beat start, Beat end, bool remove);
		void InsertBranchEvents(const std::vector<GenericListStructWithType>& items, std::unique_ptr<Undo::Command> other);
		void EditBranchCommand(Beat beat, TJA::ParsedChartCommand command, bool remove, bool shared = false);
		BranchType EditableBranch(Beat beat) const { return ChartSelectedCourse->BranchAt(beat) ? ChartSelectedBranch : BranchType::Normal; }

		struct PreviewCache
		{
			u64 Revision;
			std::unique_ptr<ChartCourse> Course;
		};
		mutable std::unordered_map<const ChartCourse*, std::array<PreviewCache, 3>> PreviewCourses;
		ChartCourse& Preview(ChartCourse& source, BranchType route) const
		{
			if (source.Branches.empty()) return source;
			auto& preview = PreviewCourses[&source][EnumToIndex(route)];
			if (!preview.Course || preview.Revision != Undo.Revision)
			{
				preview.Revision = Undo.Revision;
				if (!preview.Course) preview.Course = std::make_unique<ChartCourse>();
				source.ProjectBranch(route, *preview.Course);
			}
			return *preview.Course;
		}

		const ChartCourse& ActiveLane() const { return Preview(*ChartSelectedCourse, ChartSelectedBranch); }

		b8 CompareMode = false;
		std::unordered_map<const ChartCourse*, std::set<BranchType>> ChartsCompared; // should always include ChartSelected

		// NOTE: Specifically for accurate playback preview sound future-offset calculations
		Time CursorNonSmoothTimeThisFrame, CursorNonSmoothTimeLastFrame;
		// NOTE: Store cursor time as Beat while paused to avoid any floating point precision issues and make sure "SetCursorBeat(x); assert(GetCursorBeat() == x)"
		Beat CursorBeatWhilePaused = Beat::Zero();
		// NOTE: Specifically to skip hit animations for notes before this time point
		Time CursorTimeOnPlaybackStart = Time::Zero();

		struct RangeSelectionData
		{
			Beat Start, End;
			b8 HasEnd;
			b8 IsActive;
			inline b8 IsActiveAndHasEnd() const { return (IsActive && HasEnd); }
			inline Beat GetMin() const { return ClampBot(Min(Start, End), Beat::Zero()); }
			inline Beat GetMax() const { return ClampBot(Max(Start, End), Beat::Zero()); }
			Beat GetDuration() const { return GetMax() - GetMin(); }
		} RangeSelection = {};

		Time GetRangeSelectionDuration() const
		{
			return BeatToTime(RangeSelection.GetMax()) - BeatToTime(RangeSelection.GetMin());
		}

		// NOTE: Specifically for animations, accumulated program delta time, unrelated to GetCursorTime() etc.
		Time ElapsedProgramTimeSincePlaybackStarted = Time::Zero();
		Time ElapsedProgramTimeSincePlaybackStopped = Time::Zero();

		Audio::Voice SongVoice = Audio::VoiceHandle::Invalid;
		Audio::SourceHandle SongSource = Audio::SourceHandle::Invalid;
		SoundEffectsVoicePool SfxVoicePool;
		ChartGraphicsResources Gfx;

		std::string SongSourceFilePath;
		Audio::WaveformMipChain SongWaveformL;
		Audio::WaveformMipChain SongWaveformR;
		f32 SongWaveformFadeAnimationCurrent = 0.0f;
		f32 SongWaveformFadeAnimationTarget = 0.0f;

		CustomDraw::GPUTexture JacketTexture = {};
		f32 SongJacketFadeAnimationCurrent = 0.0f;

		Undo::UndoHistory Undo;

	public:
		inline Time BeatToTime(Beat beat) const { return ActiveLane().TempoMap.BeatToTime(beat); }
		inline Beat TimeToBeat(Time time) const { return ActiveLane().TempoMap.TimeToBeat(time); }
		inline Beat TimeToBeat(Time time, bool truncTo0) const { return ActiveLane().TempoMap.TimeToBeat(time, truncTo0); }
		inline Complex BeatAndTimeToHBScrollBeatTick(Beat beat, Time time) const { return ActiveLane().TempoMap.BeatAndTimeToHBScrollBeatTick(beat, time); }

		Time GetUsedDuration() const { return GetUsedDuration(*ChartSelectedCourse); }
		Time GetUsedDurationFast() const { return GetUsedDurationFast(*ChartSelectedCourse); }
		CourseBeatRange GetUsedBeatRangeFast() const { return Chart.GetUsedBeatRangeFast(*ChartSelectedCourse); }

		Time GetUsedDuration(const ChartCourse& course) const { return Chart.GetUsedDuration(course); }
		Time GetUsedDurationFast(const ChartCourse& course) const { return Chart.GetUsedDurationFast(course); }

		void ResetChartsCompared() { ChartsCompared = { { ChartSelectedCourse, { ChartSelectedBranch } } }; CompareMode = false; }
		std::string ExportError;
		b8 TrySaveChartToFile(std::string_view filePath, b8 createBackup);

		void ReplaceChart(ChartProject&& chart, std::string filePath)
		{
			// Read the old tempo map and song offset before releasing the courses that own them.
			const Time cursorTime = ChartSelectedCourse ? GetCursorTime() : Time::Zero();
			Undo.ClearAll();
			PreviewCourses.clear();
			FocusBranchEvents = FocusBranchInspector = false;
			BranchMessage.clear();
			SelectedArea = SIZE_MAX;
			RangeSelection = {};
			ChartsCompared.clear();
			ChartSelectedCourse = nullptr;

			Chart = std::move(chart);
			ChartFilePath = std::move(filePath);
			if (Chart.Courses.empty())
				Chart.Courses.emplace_back(std::make_unique<ChartCourse>())->Compat = ChartCompat(Chart.OtherMetadata);
			ChartSelectedCourse = Chart.Courses.front().get();
			ChartSelectedBranch = BranchType::Normal;
			ResetChartsCompared();
			SetCursorTime(cursorTime);
		}

		BranchType PreviewRoute(const ChartCourse* course) const
		{
			if (course == ChartSelectedCourse) return ChartSelectedBranch;
			auto it = ChartsCompared.find(course);
			return it != ChartsCompared.end() && !it->second.empty() ? *it->second.begin() : BranchType::Normal;
		}

		b8 IsChartCompared(const ChartCourse* course, BranchType branch) const
		{
			auto it = ChartsCompared.find(course);
			return (it != cend(ChartsCompared)) && (it->second.find(branch) != cend(it->second));
		}

		void SetSelectedChart(ChartCourse* course, BranchType branch)
		{
			if (course == ChartSelectedCourse && branch == ChartSelectedBranch)
				return;
			const bool sameCourse = ChartSelectedCourse == course;
			const Time cursorTime = !ChartSelectedCourse ? Time::Zero() : GetCursorTime();
			if (ChartSelectedCourse != course) { SelectedArea = SIZE_MAX; FocusBranchEvents = FocusBranchInspector = false; BranchMessage.clear(); }
			ChartSelectedCourse = course;
			ChartSelectedBranch = branch;
			if (sameCourse && !GetIsPlayback()) SetCursorBeat(CursorBeatWhilePaused);
			else SetCursorTime(cursorTime);
			if (CompareMode)
				ChartsCompared[course] = { branch };
			else if (!IsChartCompared(course, branch))
				ResetChartsCompared();
		}

		inline f32 GetPlaybackSpeed() { return SongVoice.GetPlaybackSpeed(); }
		inline void SetPlaybackSpeed(f32 newSpeed) { if (!ApproxmiatelySame(SongVoice.GetPlaybackSpeed(), newSpeed)) SongVoice.SetPlaybackSpeed(newSpeed); }

		inline b8 GetIsPlayback() const
		{
			return SongVoice.GetIsPlaying();
		}

		inline void SetIsPlayback(b8 newIsPlaying)
		{
			if (SongVoice.GetIsPlaying() == newIsPlaying)
				return;

			if (newIsPlaying)
			{
				CursorTimeOnPlaybackStart = (SongVoice.GetPosition() + Chart.SongOffset);
				SongVoice.SetIsPlaying(true);
			}
			else
			{
				SongVoice.SetIsPlaying(false);
				CursorBeatWhilePaused = ActiveLane().TempoMap.TimeToBeat((SongVoice.GetPosition() + Chart.SongOffset));
				SfxVoicePool.PauseAllFutureVoices();
			}
		}

		inline Time GetCursorTime() const
		{
			if (SongVoice.GetIsPlaying())
				return (SongVoice.GetPositionSmooth() + Chart.SongOffset);
			else
				return ActiveLane().TempoMap.BeatToTime(CursorBeatWhilePaused);
		}

		inline Beat GetCursorBeat() const
		{
			return GetCursorBeat(false);
		}

		inline Beat GetCursorBeat(bool truncTo0) const
		{
			if (SongVoice.GetIsPlaying())
				return ActiveLane().TempoMap.TimeToBeat((SongVoice.GetPositionSmooth() + Chart.SongOffset), truncTo0);
			else
				return CursorBeatWhilePaused;
		}

		// NOTE: Specifically to make sure the cursor time and beat are both in sync (as the song voice position is updated asynchronously)
		inline BeatAndTime GetCursorBeatAndTime() const
		{
			return GetCursorBeatAndTime(false);
		}

		inline BeatAndTime GetCursorBeatAndTime(bool truncTo0) const
		{
			return GetCursorBeatAndTime(&ActiveLane(), truncTo0);
		}

		inline BeatAndTime GetCursorBeatAndTime(const ChartCourse* course, bool truncTo0) const
		{
			if (SongVoice.GetIsPlaying()) { const Time t = (SongVoice.GetPositionSmooth() + Chart.SongOffset); return { course->TempoMap.TimeToBeat(t, truncTo0), t }; }
			else { const Beat b = CursorBeatWhilePaused; return { b, course->TempoMap.BeatToTime(b) }; }
		}

		inline void SetCursorTime(Time newTime)
		{
			SongVoice.SetPosition(newTime - Chart.SongOffset);
			CursorNonSmoothTimeThisFrame = CursorNonSmoothTimeLastFrame = newTime;
			CursorBeatWhilePaused = ActiveLane().TempoMap.TimeToBeat(newTime);
			CursorTimeOnPlaybackStart = newTime;
		}

		inline void SetCursorBeat(Beat newBeat)
		{
			const Time newTime = ActiveLane().TempoMap.BeatToTime(newBeat);
			SongVoice.SetPosition(newTime - Chart.SongOffset);
			CursorNonSmoothTimeThisFrame = CursorNonSmoothTimeLastFrame = newTime;
			CursorBeatWhilePaused = newBeat;
			CursorTimeOnPlaybackStart = newTime;
		}
	};

	// NOTE: Soft clamp for sliders but still allow *typing in* values to be higher, even if it can cause clipping
	static constexpr f32 MinVolume = 0.0f;
	static constexpr f32 MaxVolumeSoftLimit = 1.0f;
	static constexpr f32 MaxVolumeHardLimit = F32Max;

	// limited values to prevent crashes due to high load
	static constexpr i32 MinTimeSignatureValue = -MaxGridBarDivision;
	static constexpr i32 MaxTimeSignatureValue = MaxGridBarDivision;
	static constexpr f32 MinBPM = -60000.0f;
	static constexpr f32 MaxBPM = 60000.0f;

	// practically no limits
	static constexpr i32 MinBalloonCount = 0;
	static constexpr i32 MaxBalloonCount = I32Max;
	static constexpr f32 MinScrollSpeed = -F32Max;
	static constexpr f32 MaxScrollSpeed = +F32Max;
	static constexpr f32 MinScrollBPM = -F32Max;
	static constexpr f32 MaxScrollBPM = +F32Max;
	static constexpr f32 MaxJPOSScrollMove = +F32Max;
	static constexpr f32 MinJPOSScrollMove = -F32Max;
	static constexpr f32 MaxJPOSScrollDuration = +F32Max;
	static constexpr f32 MinJPOSScrollDuration = -F32Max;
	static constexpr Time MinNoteTimeOffset = Time::FromMS(-F64Max);
	static constexpr Time MaxNoteTimeOffset = Time::FromMS(+F64Max);
}
