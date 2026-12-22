#pragma once
#include "core_types.h"
#include "core_beat.h"
#include "chart_editor_settings.h"
#include "chart_editor_context.h"
#include "chart_editor_sound.h"
#include "chart_editor_undo.h"
#include "imgui/imgui_include.h"

namespace PeepoDrumKit
{
	// NOTE: Coordinate Systems:
	//		 Screen Space	-> Absolute position starting at the top left of the OS window / desktop (mouse cursor position, etc.)
	//		 Local Space	-> Relative position to the top left of the timeline content region
	//		 World Space	-> Virtual position within the timeline
	struct TimelineCamera
	{
		vec2 PositionCurrent = vec2(0.0f);
		vec2 PositionCurrentScrollBar = vec2(0.0f);
		vec2 PositionTarget = vec2(0.0f);

		vec2 ZoomCurrent = vec2(1.0f);
		vec2 ZoomTarget = vec2(1.0f);

		static constexpr f32 WorldSpaceXUnitsPerSecond = 300.0f;

		inline void UpdateAnimations()
		{
			// NOTE: Smooth zooming only looks correct when the smooth scroll and zoom speeds are the same
			Gui::AnimateExponential(&PositionCurrent, PositionTarget, *Settings.Animation.TimelineSmoothScrollSpeed);
			for (auto part : { &vec2::x, &vec2::y }) {
				if (PositionCurrentScrollBar.*part != PositionTarget.*part)
					PositionCurrentScrollBar.*part = PositionCurrent.*part;
			}
			Gui::AnimateExponential(&ZoomCurrent, ZoomTarget, *Settings.Animation.TimelineSmoothScrollSpeed);
		}

		constexpr void SetZoomTargetAroundWorldPivot(vec2 newZoom, vec2 worldSpacePivot)
		{
			using vec2_limits = std::numeric_limits<decltype(vec2::x)>;
			const vec2 localSpacePrev = WorldToLocalSpace_AtTarget(worldSpacePivot);
			ZoomTarget = Clamp(newZoom, vec2(vec2_limits::min()), vec2(vec2_limits::max()));
			const vec2 localSpaceNow = WorldToLocalSpace_AtTarget(worldSpacePivot);
			PositionTarget += (localSpaceNow - localSpacePrev);
		}

		constexpr void SetZoomTargetAroundLocalPivot(vec2 newZoom, vec2 localSpacePivot)
		{
			SetZoomTargetAroundWorldPivot(newZoom, LocalToWorldSpace_AtTarget(localSpacePivot));
		}

		constexpr vec2 LocalToWorldSpace(vec2 localSpace) const { return (localSpace + PositionCurrent) / ZoomCurrent; }
		constexpr vec2 LocalToWorldSpace_AtTarget(vec2 localSpace) const { return (localSpace + PositionTarget) / ZoomTarget; }
		constexpr vec2 WorldToLocalSpace(vec2 worldSpace) const { return (worldSpace * ZoomCurrent) - PositionCurrent; }
		constexpr vec2 WorldToLocalSpace_AtTarget(vec2 worldSpace) const { return (worldSpace * ZoomTarget) - PositionTarget; }
		constexpr vec2 LocalToWorldSpaceScale(vec2 localSpaceScale) const { return localSpaceScale / ZoomCurrent; }
		constexpr vec2 LocalToWorldSpaceScale_AtTarget(vec2 localSpaceScale) const { return localSpaceScale / ZoomTarget; }
		constexpr vec2 WorldToLocalSpaceScale(vec2 worldSpaceScale) const { return worldSpaceScale * ZoomCurrent; }
		constexpr vec2 WorldToLocalSpaceScale_AtTarget(vec2 worldSpaceScale) const { return worldSpaceScale * ZoomTarget; }

		constexpr f32 TimeToWorldSpaceX(Time time) const { return static_cast<f32>(time.Seconds * WorldSpaceXUnitsPerSecond); }
		constexpr f32 TimeToLocalSpaceX(Time time) const { return (TimeToWorldSpaceX(time) * ZoomCurrent.x) - PositionCurrent.x; }
		constexpr f32 TimeToLocalSpaceX_AtTarget(Time time) const { return (TimeToWorldSpaceX(time) * ZoomTarget.x) - PositionTarget.x; }
		constexpr Time WorldSpaceXToTime(f32 worldSpaceX) const { return Time::FromSec(worldSpaceX / WorldSpaceXUnitsPerSecond); }
		constexpr Time LocalSpaceXToTime(f32 localSpaceX) const { return WorldSpaceXToTime((localSpaceX + PositionCurrent.x) / ZoomCurrent.x); }
		constexpr Time LocalSpaceXToTime_AtTarget(f32 localSpaceX) const { return WorldSpaceXToTime((localSpaceX + PositionTarget.x) / ZoomTarget.x); }

		constexpr Time TimePerScreenPixel() const { return WorldSpaceXToTime(1.0f / ZoomCurrent.x); }
	};

	// NOTE: Making it so the Gui::DragScalar() screen space mouse movement matches the equivalent distance on the timeline
	constexpr f32 TimelineDragScalarSpeedAtZoomSec(const TimelineCamera& camera) { return camera.TimePerScreenPixel().ToSec_F32(); }
	constexpr f32 TimelineDragScalarSpeedAtZoomMS(const TimelineCamera& camera) { return camera.TimePerScreenPixel().ToMS_F32(); }

	// TODO: Find a better .h file for editor-specific widget functions
	b8 DragTimestamp(const char* label, Time* value, Time speed, Time minValue, Time maxValue, b8 valueUpdatedOutside = false, std::function<void()> preventDefault = nullptr, const char* fmt = nullptr, ImGuiInputTextFlags flags = 0);
	inline b8 DragTimestamp(const char* label, Time* value, Time speed, Time minValue, Time maxValue, const char* fmt, ImGuiInputTextFlags flags = 0, b8 valueUpdatedOutside = false, std::function<void()> preventDefault = nullptr)
	{
		return DragTimestamp(label, value, speed, minValue, maxValue, valueUpdatedOutside, preventDefault, fmt, flags);
	}

	enum class TimelineRowType : u8
	{
		Tempo,
		TimeSignature,
		Notes,
		Notes_Normal,
		Notes_Expert,
		Notes_Master,
		BranchCommands,
		BranchAreas,
		ScrollSpeed,
		BarLineVisibility,
		GoGoTime,
		Lyrics,
		ScrollType,
		HiSpeed,
		JPOSScroll,
		Sudden,
		GameType,
		Count,

		NoteBranches_First = Notes_Normal,
		NoteBranches_Last = Notes_Master,
	};

	constexpr std::string_view TimelineRowTypeNames[EnumCount<TimelineRowType>] =
	{
		"EVENT_TEMPO",
		"EVENT_TIME_SIGNATURE",
		"EVENT_NOTES",
		"EVENT_NOTES_NORMAL",
		"EVENT_NOTES_EXPERT",
		"EVENT_NOTES_MASTER",
		"EVENT_BRANCH_COMMANDS",
		"EVENT_BRANCH_AREAS",
		"EVENT_SCROLL_SPEED",
		"EVENT_BAR_LINE_VISIBILITY",
		"EVENT_GO_GO_TIME",
		"EVENT_LYRICS",
		"EVENT_SCROLL_TYPE",
		"EVENT_HISPEED",
		"EVENT_JPOS_SCROLL",
		"EVENT_SUDDEN",
		"EVENT_GAME_TYPE",
	};

	constexpr GenericList TimelineRowToGenericList(TimelineRowType row)
	{
		switch (row)
		{
		case TimelineRowType::Tempo: return GenericList::TempoChanges;
		case TimelineRowType::TimeSignature: return GenericList::SignatureChanges;
		case TimelineRowType::BranchAreas:
		case TimelineRowType::BranchCommands: return GenericList::Count;
		case TimelineRowType::Notes:
		case TimelineRowType::Notes_Normal: return GenericList::Notes_Normal;
		case TimelineRowType::Notes_Expert: return GenericList::Notes_Expert;
		case TimelineRowType::Notes_Master: return GenericList::Notes_Master;
		case TimelineRowType::ScrollSpeed: return GenericList::ScrollChanges;
		case TimelineRowType::BarLineVisibility: return GenericList::BarLineChanges;
		case TimelineRowType::GoGoTime: return GenericList::GoGoRanges;
		case TimelineRowType::Lyrics: return GenericList::Lyrics;
		case TimelineRowType::ScrollType: return GenericList::ScrollType;
		case TimelineRowType::HiSpeed: return GenericList::HiSpeedChanges;
		case TimelineRowType::JPOSScroll: return GenericList::JPOSScroll;
		case TimelineRowType::Sudden: return GenericList::Sudden;
		case TimelineRowType::GameType: return GenericList::GameTypeChanges;
		default: assert(false); return GenericList::Count;
		}
	}

	constexpr TimelineRowType GenericListToTimelineRow(GenericList list)
	{
		switch (list)
		{
		case GenericList::TempoChanges: return TimelineRowType::Tempo;
		case GenericList::SignatureChanges: return TimelineRowType::TimeSignature;
		case GenericList::Notes_Normal: return TimelineRowType::Notes_Normal;
		case GenericList::Notes_Expert: return TimelineRowType::Notes_Expert;
		case GenericList::Notes_Master: return TimelineRowType::Notes_Master;
		case GenericList::ScrollChanges: return TimelineRowType::ScrollSpeed;
		case GenericList::BarLineChanges: return TimelineRowType::BarLineVisibility;
		case GenericList::GoGoRanges: return TimelineRowType::GoGoTime;
		case GenericList::Lyrics: return TimelineRowType::Lyrics;
		case GenericList::ScrollType: return TimelineRowType::ScrollType;
		case GenericList::JPOSScroll: return TimelineRowType::JPOSScroll;
		case GenericList::Sudden: return TimelineRowType::Sudden;
		case GenericList::GameTypeChanges: return TimelineRowType::GameType;
		case GenericList::HiSpeedChanges: return TimelineRowType::HiSpeed;
		default: assert(false); return TimelineRowType::Count;
		}
	}

	constexpr BranchType TimelineRowToBranchType(TimelineRowType rowType)
	{
		return
			(rowType == TimelineRowType::Notes_Normal) ? BranchType::Normal :
			(rowType == TimelineRowType::Notes_Expert) ? BranchType::Expert :
			(rowType == TimelineRowType::Notes_Master) ? BranchType::Master : BranchType::Count;
	}

	struct TimelineRegion : Rect
	{
		b8 IsHovered = false;
		b8 IsFocused = false;

		struct Rect& Rect() { return *this; }
		const struct Rect& Rect() const { return *this; }
	};

	struct TimelineRegions
	{
		// NOTE: Includes the entire window
		TimelineRegion Window;

		// NOTE: Left side
		TimelineRegion SidebarHeader;
		TimelineRegion Sidebar;

		// NOTE: Right side
		TimelineRegion ContentHeader;
		TimelineRegion Content;
		TimelineRegion ContentScrollbarX;
		TimelineRegion ContentScrollbarY;
	};

	// NOTE: Nudge the startup camera position and min scrollbar.x slightly to the left
	//		 so that a line drawn at worldspace position { x = 0.0f } is fully visible
	static constexpr f32 TimelineCameraBaseScrollX = -32.0f;

	enum class SelectionAction : u8 {
		SelectAll, UnselectAll, InvertAll,
		SelectToEnd, SelectAllWithinRangeSelection,
		PerRowShiftSelected, PerRowSelectPattern,
	};
	union SelectionActionParam
	{
		struct { i32 ShiftDelta; };
		struct { cstr Pattern; }; // NOTE: In the format: "xo", "xoo", "xooo", "xxoo", etc.
		struct { Beat BeatCursor; };
		inline SelectionActionParam& SetShiftDelta(i32 v) { ShiftDelta = v; return *this; }
		inline SelectionActionParam& SetPattern(cstr pattern) { Pattern = pattern; return *this; }
		inline SelectionActionParam& SetBeatCursor(Beat beat) { BeatCursor = beat; return *this; }
	};
	enum class TransformAction : u8 { FlipNoteType, ToggleNoteSize, ScaleItemTime, ScaleRangeTime };
	union TransformActionParam
	{
		struct { i32 TimeRatio[2]; };
		static b8 CanScaleTime(i32 numerator, i32 denominator)
		{
			// Tempo scaling can invert the ratio. Both components must also have a representable magnitude.
			const b8 touchesTempo = *Settings.General.TransformScale_ByTempo || *Settings.General.TransformScale_KeepTimePosition;
			return denominator != 0 && (numerator != 0 || !touchesTempo) && numerator != I32Min && denominator != I32Min;
		}
		inline TransformActionParam& SetTimeRatio(i32 numerator, i32 denominator) { TimeRatio[0] = numerator; TimeRatio[1] = denominator; return *this; }
		inline TransformActionParam& SetTimeRatio(const ivec2& ratio) { return SetTimeRatio(ratio[0], ratio[1]); }
	};

	struct ChartTimeline
	{
		TimelineCamera Camera = []() { TimelineCamera out {}; out.PositionCurrentScrollBar.x = out.PositionCurrent.x = out.PositionTarget.x = TimelineCameraBaseScrollX; return out; }();

		// NOTE: All in screen space
		TimelineRegions Regions = {};
		bool ShowBranchRows = false;

		// TODO: Add splitter behavior to allow resizing (?)
		f32 CurrentSidebarWidth = 240.0f;

		// NOTE: Defined as a fraction of a 4/4 bar
		i32 CurrentGridBarDivision = 16;
		i32 GridDivisionInput = CurrentGridBarDivision;
		void DrawGridBarDivision(f32 width);
		void StepGridBarDivision(const std::vector<i32>& divisions, i32 step, b8 increase);
		f32 QuantizeConflictTimeRemaining = 0.0f;

		vec2 MousePosThisFrame = {};
		vec2 MousePosLastFrame = {};

		b8 IsCameraMouseGrabActive = false;
		b8 IsCursorMouseScrubActive = false;

		enum class EDragTarget : u8 { None, Body, Tail };

		struct SelectedItemDragData
		{
			EDragTarget ActiveTarget;
			EDragTarget HoverTarget;
			Beat MouseBeatThisFrame;
			Beat MouseBeatLastFrame;
			Beat BeatOnMouseDown;
			Beat BeatDistanceMovedSoFar;
		} SelectedItemDrag = {};

		struct BarLineDragData
		{
			b8 IsActive;
			b8 IsHovered;
			Beat BarBeat;
			Beat TempoEventBeat;
		} BarLineDrag = {};

		struct LongNotePlacementData
		{
			b8 IsActive;
			Beat CursorBeatHead;
			Beat CursorBeatTail;
			NoteType NoteType;
			inline Beat GetMin() const { return ClampBot(Min(CursorBeatHead, CursorBeatTail), Beat::Zero()); }
			inline Beat GetMax() const { return ClampBot(Max(CursorBeatHead, CursorBeatTail), Beat::Zero()); }
		} LongNotePlacement = {};
		b8 PlaceBalloonBindingDownThisFrame = false, PlaceBalloonBindingDownLastFrame = false;
		b8 PlaceDrumrollBindingDownThisFrame = false, PlaceDrumrollBindingDownLastFrame = false;

		enum class BoxSelectionAction : u8 { Clear, Add, Sub, XOR };
		static constexpr BoxSelectionAction GetBoxSelectionAction(const ImGuiIO& io)
		{
			const b8 shift = io.KeyShift, alt = io.KeyAlt;
			return (shift && alt) ? BoxSelectionAction::XOR : shift ? BoxSelectionAction::Add : alt ? BoxSelectionAction::Sub : BoxSelectionAction::Clear;
		}

		static void ItemOwnKeysForBoxSelectionAction(const ImGuiIO& io, ImGuiID owner = ImGuiKeyOwner_NoOwner)
		{
			if (owner == ImGuiKeyOwner_NoOwner)
				owner = Gui::GetItemID();
			Gui::SetKeyOwner(ImGuiKey_ModShift, owner);
			Gui::SetKeyOwner(ImGuiKey_ModAlt, owner);
		}

		struct BoxSelectionData
		{
			b8 IsActive;
			BoxSelectionAction Action;
			Rect WorldSpaceRect;
		} BoxSelection = {};

		f32 RangeSelectionExpansionAnimationCurrent = 0.0f;
		f32 RangeSelectionExpansionAnimationTarget = 0.0f;

		f32 WorldSpaceCursorXAnimationCurrent = 0.0f;
		f32 GridSnapLineAnimationCurrent = 1.0f;

		b8 PlaybackSoundsEnabled = true;
		struct MetronomeData
		{
			b8 IsEnabled = false;
			b8 HasOnPlaybackStartTimeBeenPlayed = false;
			Time LastProvidedNonSmoothCursorTime = {};
			Time LastPlayedBeatTime = {};
		} Metronome = {};

		// TODO: Implement properly and make it so the draw order stays correct by binary searching through sorted list (?)
		struct DeletedNoteAnimation { Note OriginalNote; BranchType Branch; f32 ElapsedTimeSec; };
		std::vector<DeletedNoteAnimation> TempDeletedNoteAnimationsBuffer;

		struct TempDrawSelectionBox { Rect ScreenSpaceRect; u32 FillColor, BorderColor; };
		std::vector<TempDrawSelectionBox> TempSelectionBoxesDrawBuffer;

	public:
		inline b8 HasKeyboardFocus() const { return Regions.Window.IsFocused; }

		inline Beat FloorBeatToCurrentGrid(Beat beat) const { return FloorBeatToGrid(beat, GetGridBeatSnap(CurrentGridBarDivision)); }
		inline Beat RoundBeatToCurrentGrid(Beat beat) const { return RoundBeatToGrid(beat, GetGridBeatSnap(CurrentGridBarDivision)); }
		inline Beat CeilBeatToCurrentGrid(Beat beat) const { return CeilBeatToGrid(beat, GetGridBeatSnap(CurrentGridBarDivision)); }

		inline vec2 ScreenToLocalSpace(vec2 screenSpace) const { return screenSpace - Regions.Content.TL; }
		inline vec2 LocalToScreenSpace(vec2 localSpace) const { return localSpace + Regions.Content.TL; }

		inline vec2 ScreenToLocalSpace_ContentHeader(vec2 screenSpace) const { return screenSpace - Regions.ContentHeader.TL; }
		inline vec2 LocalToScreenSpace_ContentHeader(vec2 localSpace) const { return localSpace + Regions.ContentHeader.TL; }

		inline vec2 ScreenToLocalSpace_Sidebar(vec2 screenSpace) const { return screenSpace - Regions.Sidebar.TL; }
		inline vec2 LocalToScreenSpace_Sidebar(vec2 localSpace) const { return localSpace + Regions.Sidebar.TL; }

		inline vec2 ScreenToLocalSpace_ScrollbarX(vec2 screenSpace) const { return screenSpace - Regions.ContentScrollbarX.TL; }
		inline vec2 LocalToScreenSpace_ScrollbarX(vec2 localSpace) const { return localSpace + Regions.ContentScrollbarX.TL; }

		struct MinMaxTime { Time Min, Max; };
		inline MinMaxTime GetMinMaxVisibleTime(const Time overdraw = Time::Zero()) const
		{
			const Time minVisibleTime = Camera.LocalSpaceXToTime(0.0f) - overdraw;
			const Time maxVisibleTime = Camera.LocalSpaceXToTime(Regions.Content.GetWidth()) + overdraw;
			return { minVisibleTime, maxVisibleTime };
		}

		void DrawGui(ChartContext& context, b8 hasGamePreviewFocus = false);

		void StartEndRangeSelectionAtCursor(ChartContext& context);
		void PlayNoteSoundAndHitAnimationsAtBeat(ChartContext& context, Beat cursorBeat);

		void ExecuteClipboardAction(ChartContext& context, ClipboardAction action);
		void ExecuteSelectionAction(ChartContext& context, SelectionAction action, const SelectionActionParam& param);
		void ExecuteTransformAction(ChartContext& context, TransformAction action, const TransformActionParam& param);
		template <GenericList List> void ExecuteConvertSelectionToEvents(ChartContext& context);

	private:
		struct TimelineRegionDrawers {
			std::function<void(std::function<void(ImDrawList* drawList)> drawRemaining)>
				DrawTimelineSideBarHeader,
				DrawTimelineSideBar,
				DrawTimelineContentHeader,
				DrawTimelineContent,
				DrawTimelineContentScrollbarX,
				DrawTimelineContentScrollbarY;
		};

		// NOTE: Must update input *before* drawing so that the scroll positions won't change
		//		 between having drawn the timeline header and drawing the timeline content.
		//		 But this also means we have to store any of the window focus / active / hover states across frame boundary
		void UpdateInputAtStartOfFrame(ChartContext& context, b8 hasGamePreviewFocus = false);

		// NOTE: Not entirely sure about this but updating *after* all user input seems to make the most sense..?
		void UpdateAllAnimationsAfterUserInput(ChartContext& context);

		void DrawAllAtEndOfFrame(ChartContext& context, const TimelineRegionDrawers& drawers);
	};

	template <GenericList List>
	void ChartTimeline::ExecuteConvertSelectionToEvents(ChartContext& context)
	{
		using TEvent = GenericListStructType<List>;
		static constexpr bool isLongEvent = IsMemberAvailable<TEvent, GenericMember::Beat_Duration>;
		ChartCourse& course = *context.ChartSelectedCourse;

		std::vector<GenericListStructWithType> localItems;
		size_t nonTargetedEventSelectedItemCount = 0;
		ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it) { nonTargetedEventSelectedItemCount += (it.List != List); });
		if (nonTargetedEventSelectedItemCount <= 0)
			return;

		// For long events, use index to migrate vector reallocation
		std::vector<std::conditional_t<isLongEvent, size_t, TEvent*>> eventsThatAlreadyExist; eventsThatAlreadyExist.reserve(nonTargetedEventSelectedItemCount);

		// Long events: copy the entire event list, edit the copied list directly, record index of added items separately
		// Otherwise: read the original event list, write added items on another list
		std::vector<std::conditional_t<isLongEvent, size_t, TEvent>> eventsToAdd = {};
		eventsToAdd.reserve(nonTargetedEventSelectedItemCount);

		std::conditional_t<isLongEvent, BeatSortedList<TEvent>, std::false_type> eventsToEdit = {};
		BeatSortedList<TEvent>* eventList;
		if constexpr (isLongEvent) {
			eventsToEdit = get<List>(course);
			eventList = &eventsToEdit;
		} else {
			eventList = &get<List>(course);
		}

		ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it)
			{
				if (it.List != List)
				{
					const Beat itBeat = GetBeat(it, course);
					if (const auto* area = course.BranchAt(itBeat))
					{
						const auto* last = get<List>(context.ActiveLane()).TryFindLastAtBeat(itBeat);
						auto& item = localItems.emplace_back();
						item.List = List;
						auto& event = get<List>(item.Value);
						event = last ? *last : FallbackEvent<TEvent>;
						SetBeat(itBeat, event);
						if constexpr (isLongEvent) SetBeatDuration(Min(area->End - itBeat, GetGridBeatSnap(CurrentGridBarDivision)), event);
						return;
					}
					if (TEvent* lastEvent = eventList->TryFindLastAtBeat(itBeat); lastEvent != nullptr && GetBeat(*lastEvent) == itBeat) {
						if constexpr (isLongEvent)
							eventsThatAlreadyExist.push_back(lastEvent - &(*eventList)[0]); // vectors guarantee linear addresses
						else
							eventsThatAlreadyExist.push_back(lastEvent);
					} else {
						if constexpr (isLongEvent) {
							// check overlapping to to-be-inserted event's head
							if (lastEvent != nullptr && GetBeat(*lastEvent) + GetBeatDuration(*lastEvent) > itBeat) {
								SetBeatDuration(itBeat - GetBeat(*lastEvent), *lastEvent); // shorten to fit
							}
						}
						TEvent event = (lastEvent != nullptr) ? *lastEvent : FallbackEvent<TEvent>;
						SetBeat(itBeat, event);
						if constexpr (!isLongEvent) {
							eventsToAdd.push_back(std::move(event));
						} else {
							// check overlapping to inserted event's body
							Beat duration = GetGridBeatSnap(CurrentGridBarDivision);
							while (TEvent* checkedEvent = eventList->TryFindOverlappingBeat(itBeat, itBeat + duration, false)) {
								duration = GetBeat(*checkedEvent) - itBeat;
							}
							assert(duration > Beat::Zero());
							SetBeatDuration(duration, event);
							// insert and record as added
							auto [iEvent, isInserted] = eventList->InsertOrIgnore(std::move(event));
							if (isInserted)
								eventsToAdd.push_back(iEvent);
						}
					}
				}
			});

		if (!localItems.empty() || !eventsThatAlreadyExist.empty() || !eventsToAdd.empty())
		{
			if (*Settings.General.ConvertSelectionToScrollChanges_UnselectOld)
				ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it) { SetIsSelected(false, it, course); });

			if (*Settings.General.ConvertSelectionToScrollChanges_SelectNew)
			{
				if constexpr (isLongEvent) {
					for (auto it : eventsThatAlreadyExist) { SetIsSelected(true, eventsToEdit[it]); }
					for (auto it : eventsToAdd) { SetIsSelected(true, eventsToEdit[it]); }
				} else {
					for (auto* it : eventsThatAlreadyExist) { SetIsSelected(true, *it); }
					for (auto& it : eventsToAdd) { SetIsSelected(true, it); }
				}
			}

			std::unique_ptr<Undo::Command> other;
			if (!eventsToAdd.empty()) {
				if constexpr (Commands::TempoMapMemberPointer<TEvent> != nullptr)
					other = std::make_unique<Commands::AddMultipleChartEvents<TEvent>>(&course, &course.TempoMap, std::move(eventsToAdd));
				else if constexpr (!isLongEvent)
					other = std::make_unique<Commands::AddMultipleChartEvents<TEvent>>(&course, &get<List>(course), std::move(eventsToAdd));
				else
					other = std::make_unique<Commands::AddMultipleLongChartEvents<TEvent>>(&course, &get<List>(course), std::move(eventsToEdit));
			}
			context.InsertBranchEvents(localItems, std::move(other));
		}
	}
}
