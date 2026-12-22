#include "chart_editor_timeline.h"
#include "core_io.h"
#include "chart_editor_undo.h"
#include "chart_editor_theme.h"
#include "chart_editor_i18n.h"

namespace PeepoDrumKit
{
	static void DrawTimelineDebugWindowContent(ChartTimeline& timeline, ChartContext& context)
	{
		static constexpr ImGuiColorEditFlags colorEditFlags = ImGuiColorEditFlags_AlphaPreviewHalf;
		static constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_BordersInner;

		Gui::PushID(&timeline);
		defer { Gui::PopID(); };

		Gui::PushStyleColor(ImGuiCol_Text, 0xFFABE1E0);
		Gui::PushStyleColor(ImGuiCol_Border, 0x3EABE1E0);
		Gui::BeginChild("BackgroundChild", Gui::GetContentRegionAvail(), true);
		defer { Gui::EndChild(); Gui::PopStyleColor(2); };

		Gui::UpdateSmoothScrollWindow();

		if (Gui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (Gui::Property::BeginTable(tableFlags))
			{
				Gui::Property::PropertyTextValueFunc("Camera.PositionCurrent", [&] { Gui::SetNextItemWidth(-1.0f); Gui::DragFloat2("##PositionCurrent", timeline.Camera.PositionCurrent.data()); });
				Gui::Property::PropertyTextValueFunc("Camera.PositionTarget", [&] { Gui::SetNextItemWidth(-1.0f); Gui::DragFloat2("##PositionTarget", timeline.Camera.PositionTarget.data()); });
				Gui::Property::PropertyTextValueFunc("Camera.ZoomCurrent", [&] { Gui::SetNextItemWidth(-1.0f); Gui::DragFloat2("##ZoomCurrent", timeline.Camera.ZoomCurrent.data(), 0.01f); });
				Gui::Property::PropertyTextValueFunc("Camera.ZoomTarget", [&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (auto v = timeline.Camera.ZoomTarget; Gui::DragFloat2("##ZoomTarget", v.data(), 0.01f))
						timeline.Camera.SetZoomTargetAroundLocalPivot(v, timeline.ScreenToLocalSpace(vec2(timeline.Regions.Content.GetCenter().x, 0.0f)));
				});
				Gui::Property::EndTable();
			}
		}

		if (Gui::CollapsingHeader("Colors", ImGuiTreeNodeFlags_DefaultOpen))
		{
			struct NamedColorU32Pointer { cstr Label; u32* ColorPtr; u32 Default; };
			static NamedColorU32Pointer namedColors[] =
			{
				{ "Timeline Background", &TimelineBackgroundColor },
				{ "Timeline Out Of Bounds Dim", &TimelineOutOfBoundsDimColor },
				{ "Timeline Waveform Base", &TimelineWaveformBaseColor },
				NamedColorU32Pointer {},
				{ "Timeline Cursor", &TimelineCursorColor },
				{ "Timeline Item Text", &TimelineItemTextColor },
				{ "Timeline Item Text (Shadow)", &TimelineItemTextColorShadow },
				{ "Timeline Item Text (Warning)", &TimelineItemTextColorWarning },
				{ "Timeline Item Text Underline", &TimelineItemTextUnderlineColor },
				{ "Timeline Item Text Underline (Shadow)", &TimelineItemTextUnderlineColorShadow },
				NamedColorU32Pointer {},
				{ "Timeline GoGo Background Border", &TimelineGoGoBackgroundColorBorder },
				{ "Timeline GoGo Background Border (Selected)", &TimelineGoGoBackgroundColorBorderSelected },
				{ "Timeline GoGo Background Outer", &TimelineGoGoBackgroundColorOuter },
				{ "Timeline GoGo Background Inner", &TimelineGoGoBackgroundColorInner },
				NamedColorU32Pointer {},
				{ "Timeline Lyrics Text", &TimelineLyricsTextColor },
				{ "Timeline Lyrics Text (Shadow)", &TimelineLyricsTextColorShadow },
				{ "Timeline Lyrics Background Border", &TimelineLyricsBackgroundColorBorder },
				{ "Timeline Lyrics Background Border (Selected)", &TimelineLyricsBackgroundColorBorderSelected },
				{ "Timeline Lyrics Background Outer", &TimelineLyricsBackgroundColorOuter },
				{ "Timeline Lyrics Background Inner", &TimelineLyricsBackgroundColorInner },
				NamedColorU32Pointer {},
				{ "Timeline JPosScroll Background Border", &TimelineJPOSScrollBackgroundColorBorder },
				{ "Timeline JPosScroll Background Border (Selected)", &TimelineJPOSScrollBackgroundColorBorderSelected },
				{ "Timeline JPosScroll Background Outer", &TimelineJPOSScrollBackgroundColorOuter },
				{ "Timeline JPosScroll Background Inner", &TimelineJPOSScrollBackgroundColorInner },
				NamedColorU32Pointer {},
				{ "Timeline Horizontal Row Line", &TimelineHorizontalRowLineColor },
				{ "Grid Bar Line", &TimelineGridBarLineColor },
				{ "Grid Beat Line", &TimelineGridBeatLineColor },
				{ "Grid Snap Line", &TimelineGridSnapLineColor },
				{ "Grid Snap Line (Tuplet)", &TimelineGridSnapTupletLineColor },
				NamedColorU32Pointer {},
				{ "Box-Selection Background", &TimelineBoxSelectionBackgroundColor },
				{ "Box-Selection Border", &TimelineBoxSelectionBorderColor },
				{ "Box-Selection Fill", &TimelineBoxSelectionFillColor },
				{ "Box-Selection Inner", &TimelineBoxSelectionInnerColor },
				{ "Range-Selection Background", &TimelineRangeSelectionBackgroundColor },
				{ "Range-Selection Border", &TimelineRangeSelectionBorderColor },
				{ "Range-Selection Header Highlight", &TimelineRangeSelectionHeaderHighlightColor },
				{ "Selected Note Box Background", &TimelineSelectedNoteBoxBackgroundColor },
				{ "Selected Note Box Border", &TimelineSelectedNoteBoxBorderColor },
				NamedColorU32Pointer {},
				{ "Timeline Default Line", &TimelineDefaultLineColor },
				{ "Timeline Tempo Change Line", &TimelineTempoChangeLineColor },
				{ "Timeline Tempo Change (Negative Duration) Line", &TimelineTempoChangeNegativeDurationLineColor },
				{ "Timeline Signature Change Line", &TimelineSignatureChangeLineColor },
				{ "Timeline Signature Change (Negative Duration) Line", &TimelineSignatureChangeNegativeDurationLineColor },
				{ "Timeline Scroll Change Line", &TimelineScrollChangeLineColor },
				{ "Timeline Scroll Change (Complex) Line", &TimelineScrollChangeComplexLineColor },
				{ "Timeline Scroll Type Line", &TimelineScrollTypeLineColor },
				{ "Timeline Bar Line Change Line", &TimelineBarLineChangeLineColor },
				{ "Timeline Sudden Change Line", &TimelineSuddenChangeLineColor },
				{ "Timeline Hi-Speed Change Line", &TimelineHiSpeedChangeLineColor },
				{ "Timeline Hi-Speed Change (Complex) Line", &TimelineHiSpeedChangeComplexLineColor },
				{ "Timeline Selected Item Line", &TimelineSelectedItemLineColor },
				NamedColorU32Pointer {},
				{ "Timeline Song Demo Start Marker Fill", &TimelineSongDemoStartMarkerColorFill },
				{ "Timeline Song Demo Start Marker Border", &TimelineSongDemoStartMarkerColorBorder },
				NamedColorU32Pointer {},
				{ "Game Lane Outline Focused", &GameLaneOutlineFocusedColor },
				{ "Game Lane Border", &GameLaneBorderColor },
				{ "Game Lane Bar Line", &GameLaneBarLineColor },
				{ "Game Lane Content Background", &GameLaneContentBackgroundColor },
				{ "Game Lane Footer Background", &GameLaneFooterBackgroundColor },
				{ "Game Lane Hit Circle Inner Fill", &GameLaneHitCircleInnerFillColor },
				{ "Game Lane Hit Circle Inner Outline", &GameLaneHitCircleInnerOutlineColor },
				{ "Game Lane Hit Circle Outer Outline", &GameLaneHitCircleOuterOutlineColor },
				{ "Game Lane Content Background (Go-go time)", &GameLaneContentBackgroundColorGogo },
				{ "Game Lane Hit Circle Inner Fill (Go-go time)", &GameLaneHitCircleInnerFillColorGogo },
				{ "Game Lane Hit Circle Inner Outline (Go-go time)", &GameLaneHitCircleInnerOutlineColorGogo },
				{ "Game Lane Hit Circle Outer Outline (Go-go time)", &GameLaneHitCircleOuterOutlineColorGogo },
				NamedColorU32Pointer {},
				{ "Note Red", &NoteColorRed },
				{ "Note Blue", &NoteColorBlue },
				{ "Note Orange", &NoteColorOrange },
				{ "Note Yellow", &NoteColorYellow },
				{ "Note White", &NoteColorWhite },
				{ "Note Black", &NoteColorBlack },
				{ "Note Drumroll Hit", &NoteColorDrumrollHit },
				{ "Note Balloon Text", &NoteBalloonTextColor },
				{ "Note Balloon Text (Shadow)", &NoteBalloonTextColorShadow },
				{ "Note Combo Text", &NoteComboTextColor },
				{ "Note Combo Text (Shadow)", &NoteComboTextColorShadow },
				{ "Note Combo Text (Not Combo)", &NoteComboTextColorNotCombo },
				{ "Note Combo Text (Not Combo) (Shadow)", &NoteComboTextColorShadowNotCombo },
				NamedColorU32Pointer {},
				{ "Drag Text (Hovered)", &DragTextHoveredColor },
				{ "Drag Text (Active)", &DragTextActiveColor },
				{ "Input Text Warning Text", &InputTextWarningTextColor },
			};

			if (static b8 firstFrame = true; firstFrame) { for (auto& e : namedColors) { e.Default = (e.ColorPtr != nullptr) ? *e.ColorPtr : 0xFFFF00FF; } firstFrame = false; }

			static ImGuiTextFilter colorFilter;
			Gui::SetNextItemWidth(-1.0f);
			if (Gui::InputTextWithHint("##ColorFilter", "Color Filter...", colorFilter.InputBuf, ArrayCount(colorFilter.InputBuf)))
				colorFilter.Build();

			if (Gui::Property::BeginTable(tableFlags))
			{
				i32 passedColorCount = 0;
				for (const auto& namedColor : namedColors)
				{
					if (namedColor.ColorPtr == nullptr || !colorFilter.PassFilter(namedColor.Label))
						continue;

					passedColorCount++;
					Gui::PushID(namedColor.ColorPtr);
					Gui::Property::Property([&]()
					{
						Gui::AlignTextToFramePadding();
						Gui::TextUnformatted(namedColor.Label);
						if (*namedColor.ColorPtr != namedColor.Default)
						{
							Gui::SameLine(ClampBot(Gui::GetContentRegionAvail().x - Gui::GetFontSize(), 1.0f), -1.0f);
							if (Gui::ColorButton("Reset Default", ImColor(namedColor.Default), ImGuiColorEditFlags_None))
								*namedColor.ColorPtr = namedColor.Default;
						}
					});
					Gui::Property::Value([&]() { Gui::SetNextItemWidth(-1.0f); Gui::ColorEdit4_U32(namedColor.Label, namedColor.ColorPtr, colorEditFlags); });
					Gui::PopID();
				}

				if (passedColorCount <= 0) { Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_TextDisabled)); Gui::Property::PropertyText("No matching color found :Sadge:"); Gui::PopStyleColor(); }

				Gui::Property::EndTable();
			}
		}

		if (Gui::CollapsingHeader("Size Variables", ImGuiTreeNodeFlags_DefaultOpen))
		{
			struct NamedVariablePtr { cstr Label; f32* ValuePtr; f32 Default; };
			static NamedVariablePtr namedVariables[] =
			{
				{ "TimelineRowHeight", &TimelineRowHeight, },
				{ "TimelineRowHeightNotes", &TimelineRowHeightNotes, },
				{ "TimelineCursorHeadHeight", &TimelineCursorHeadHeight, },
				{ "TimelineCursorHeadWidth", &TimelineCursorHeadWidth, },
				NamedVariablePtr {},
				{ "TimelineSongDemoStartMarkerWidth", &TimelineSongDemoStartMarkerWidth, },
				{ "TimelineSongDemoStartMarkerHeight", &TimelineSongDemoStartMarkerHeight, },
				{ "TimelineSelectedNoteHitBoxSizeSmall", &TimelineSelectedNoteHitBoxSizeSmall, },
				{ "TimelineSelectedNoteHitBoxSizeBig", &TimelineSelectedNoteHitBoxSizeBig, },
			};

			if (static b8 firstFrame = true; firstFrame) { for (auto& e : namedVariables) { e.Default = (e.ValuePtr != nullptr) ? *e.ValuePtr : 0.0f; } firstFrame = false; }

			static ImGuiTextFilter variableFilter;
			Gui::SetNextItemWidth(-1.0f);
			if (Gui::InputTextWithHint("##VariableFilter", "Variable Filter...", variableFilter.InputBuf, ArrayCount(variableFilter.InputBuf)))
				variableFilter.Build();

			if (Gui::Property::BeginTable(tableFlags))
			{
				i32 passedVariableCount = 0;
				for (const auto& namedVariable : namedVariables)
				{
					if (namedVariable.ValuePtr == nullptr || !variableFilter.PassFilter(namedVariable.Label))
						continue;

					passedVariableCount++;
					Gui::PushID(namedVariable.ValuePtr);
					Gui::Property::Property([&]()
					{
						Gui::AlignTextToFramePadding();
						Gui::TextUnformatted(namedVariable.Label);
						if (*namedVariable.ValuePtr != namedVariable.Default)
						{
							Gui::SameLine(ClampBot(Gui::GetContentRegionAvail().x - Gui::GetFontSize(), 1.0f), -1.0f);
							if (Gui::ColorButton("Reset Default", ImColor(0xFF6384AA), ImGuiColorEditFlags_NoDragDrop))
								*namedVariable.ValuePtr = namedVariable.Default;
						}
					});
					Gui::Property::Value([&]() { Gui::SetNextItemWidth(-1.0f); Gui::DragFloat(namedVariable.Label, namedVariable.ValuePtr, 0.25f); });
					Gui::PopID();
				}

				if (passedVariableCount <= 0) { Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_TextDisabled)); Gui::Property::PropertyText("No matching variable found :Sadge:"); Gui::PopStyleColor(); }

				Gui::Property::EndTable();
			}
		}

		if (Gui::CollapsingHeader("Highlight Region"))
		{
			auto region = [](cstr name, Rect region) { Gui::Selectable(name); if (Gui::IsItemHovered()) { Gui::GetForegroundDrawList()->AddRect(region.TL, region.BR, ImColor(1.0f, 0.0f, 1.0f)); } };
			region("Regions.Window", timeline.Regions.Window);
			region("Regions.SidebarHeader", timeline.Regions.SidebarHeader);
			region("Regions.Sidebar", timeline.Regions.Sidebar);
			region("Regions.ContentHeader", timeline.Regions.ContentHeader);
			region("Regions.Content", timeline.Regions.Content);
			region("Regions.ContentScrollbarX", timeline.Regions.ContentScrollbarX);
			region("Regions.ContentScrollbarY", timeline.Regions.ContentScrollbarY);
		}
	}

	b8 DragTimestamp(const char* label, Time* value, Time speed, Time minValue, Time maxValue, b8 valueUpdatedOutside, std::function<void()> preventDefault, const char *fmt, ImGuiInputTextFlags flags)
	{
		b8 changed = false;
		Gui::PushID(label);

		std::string strDisplayTime = value->ToString();
		if (Time v = *value; Gui::DragScalar(label, ImGuiDataType_Double, &v.Seconds, speed.Seconds, &minValue.Seconds, &maxValue.Seconds, fmt ? fmt : strDisplayTime.c_str(), flags) && !Gui::IsItemBeingEditedAsText()) {
			*value = v;
			changed = true;
		}

		// text input update
		b8& dragActiveAsInputTextLastFrame = *Gui::GetStateStorage()->GetBoolRef(Gui::GetID("DragActiveAsInputTextLastFrame"), false);
		if (Gui::IsItemActiveAsInputText()) {
			if (preventDefault)
				preventDefault(); // prevent triggering hotkeys
			auto id = Gui::GetItemID();
			auto* state = Gui::GetInputTextState(id);
			if (!dragActiveAsInputTextLastFrame || valueUpdatedOutside) {
				std::string strDisplayTime = value->ToString(true) + '\0';
				auto bufSize = state->TextA.size();
				// text input init and/or update time for canceling edit
				for (auto* p : { &state->TextToRevertTo, &state->CallbackTextBackup, !dragActiveAsInputTextLastFrame ? &state->TextA : nullptr }) {
					if (!p)
						break;
					p->resize(strDisplayTime.size());
					std::copy(strDisplayTime.begin(), strDisplayTime.end(), p->begin());
				}
				if (!dragActiveAsInputTextLastFrame) { // text input init; re-select all
					state->TextLen = strDisplayTime.size() - 1; // exclude ending '\0'
					if (state->TextA.size() < bufSize)
						state->TextA.resize(bufSize); // re-increase to buffer limit
					state->SelectAll();
				}
			}
		}
		else if (Gui::IsItemHovered() || Gui::IsItemActive())
			Gui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
		// text input done
		if (dragActiveAsInputTextLastFrame && Gui::IsItemDeactivatedAfterEdit()) {
			auto id = Gui::GetItemID();
			Gui::InputTextDeactivateHook(id);
			if (auto g = ImGui::GetCurrentContext(); g && g->InputTextDeactivatedState.ID == id && !g->InputTextDeactivatedState.TextA.empty()) {
				std::string strNewTime = { g->InputTextDeactivatedState.TextA.begin(), g->InputTextDeactivatedState.TextA.end() };
				auto newTime = Time::FromString(strNewTime.c_str());
				if (std::isfinite(newTime.Seconds)) {
					*value = newTime;
					changed = true;
				}
			}
		}
		dragActiveAsInputTextLastFrame = Gui::IsItemBeingEditedAsText();

		Gui::PopID();
		return changed;
	}
}

namespace PeepoDrumKit
{
	struct TimelineRowLayout
	{
		static constexpr TimelineRowType LastPinnedRow = TimelineRowType::Notes;
		static constexpr size_t PinnedRowCount = EnumToIndex(LastPinnedRow) + 1;

		// The pinned row contains shared notes and the active route. Only the other two routes scroll.
		explicit TimelineRowLayout(const TimelineCamera& camera, bool showBranches)
			: Camera(camera), RowHeight(GuiScale(TimelineRowHeight) * camera.ZoomCurrent.y),
			  NotesHeight(GuiScale(TimelineRowHeightNotes) * camera.ZoomCurrent.y)
		{
			if (showBranches) ScrollingHeight += 2 * (NotesHeight + RowHeight);
		}

		const TimelineCamera& Camera;
		f32 RowHeight, NotesHeight;
		f32 PinnedHeight = (PinnedRowCount - 1) * RowHeight + NotesHeight;
		f32 ScrollingHeight = (EnumCount<TimelineRowType> - EnumToIndex(TimelineRowType::ScrollSpeed)) * RowHeight;

		f32 MaxScroll(f32 contentHeight) const
		{
			return contentHeight > PinnedHeight ? Max(0.0f, ScrollingHeight - (contentHeight - PinnedHeight)) : 0.0f;
		}

		// A selection can start in either section and cross the divider while scrolling.
		vec2 SelectionToWorld(vec2 local) const
		{
			vec2 world = Camera.LocalToWorldSpace(local);
			if (local.y < PinnedHeight)
				world.y = local.y / Camera.ZoomCurrent.y;
			return world;
		}

		vec2 SelectionToLocal(vec2 world) const
		{
			vec2 local = Camera.WorldToLocalSpace(world);
			const f32 y = world.y * Camera.ZoomCurrent.y;
			local.y = y < PinnedHeight ? y : Max(PinnedHeight, local.y);
			return local;
		}
	};

	// TODO: Maybe use f64 for all timeline units? "dvec2"?
	struct ForEachRowData
	{
		TimelineRowType RowType;
		f32 LocalY;
		f32 LocalHeight;
		f32 ClipTop, ClipBottom;
		std::string_view Label;

		b8 IsVisible() const { return ClipTop < ClipBottom && LocalY < ClipBottom && LocalY + LocalHeight > ClipTop; }
	};

	template <typename Func>
	static void ForEachTimelineRow(const ChartTimeline& timeline, BranchType active, Func perRowFunc)
	{
		const TimelineRowLayout layout(timeline.Camera, timeline.ShowBranchRows);
		const f32 contentHeight = timeline.Regions.Content.GetHeight();
		f32 top = 0.0f;
		for (TimelineRowType rowType = {}; rowType < TimelineRowType::Count; IncrementEnum(rowType))
		{
			if (rowType >= TimelineRowType::NoteBranches_First && rowType <= TimelineRowType::BranchAreas)
			{
				if (!timeline.ShowBranchRows || TimelineRowToBranchType(rowType) == active) continue;
			}
			const b8 pinned = rowType <= TimelineRowLayout::LastPinnedRow;
			const f32 localY = pinned ? top : top - timeline.Camera.PositionCurrent.y;
			const f32 height = rowType >= TimelineRowType::Notes && rowType <= TimelineRowType::NoteBranches_Last ? layout.NotesHeight : layout.RowHeight;
			const f32 clipTop = pinned ? 0.0f : layout.PinnedHeight;
			const f32 clipBottom = pinned ? Min(layout.PinnedHeight, contentHeight) : contentHeight;
			perRowFunc(ForEachRowData { rowType, localY, height, clipTop, clipBottom, UI_StrRuntime(TimelineRowTypeNames[EnumToIndex(rowType)]) });
			top += height;
		}
	}

	template <typename Func>
	static void DrawVisibleTimelineRows(const ChartTimeline& timeline, BranchType active, const TimelineRegion& region, u32 separatorColor, Func drawRow)
	{
		ForEachTimelineRow(timeline, active, [&](const ForEachRowData& row)
		{
			if (!row.IsVisible())
				return;

			// Clip ImGui input as well as drawing so sidebar controls can't cover the pinned labels.
			Gui::PushClipRect(region.TL + vec2(0.0f, row.ClipTop), vec2(region.BR.x, region.TL.y + row.ClipBottom), true);
			const f32 y = region.TL.y + row.LocalY + row.LocalHeight;
			if (row.RowType == TimelineRowLayout::LastPinnedRow)
				Gui::GetWindowDrawList()->AddRectFilled(vec2(region.TL.x, y - 3.0f), vec2(region.BR.x, y), IM_COL32(160, 160, 160, 80));
			else
				Gui::GetWindowDrawList()->AddLine(vec2(region.TL.x, y), vec2(region.BR.x, y), separatorColor);
			drawRow(row);
			Gui::PopClipRect();
		});
	}

	// Only skip interior beats when the bar has a single timing segment.
	static std::optional<Time> UniformBarEndTime(const SortedTempoMap& map, const SortedTempoMap::ForEachBeatBarData& it)
	{
		if (!it.IsBar || abs(it.Signature.GetBeatsPerBar()) <= 1)
			return {};
		const Beat end = it.Beat + abs(it.Signature.GetDurationPerBar());
		const auto& timing = map.AccelerationStructure;
		if (&timing.AtBeat(it.Beat) != &timing.AtBeat(end))
			return {};
		return map.BeatToTime(end);
	}

	struct ForEachGridLineData
	{
		Time Time;
		i32 BarIndex;
		b8 IsBar;
		Beat Beat;
		b8 IsEndOfChart;
	};

	template <typename Func>
	static void ForEachTimelineVisibleGridLine(ChartTimeline& timeline, ChartContext& context, Time visibleTimeOverdraw, Func perGridFunc)
	{
		// TODO: Rewrite all of this to correctly handle tempo map changes and take GuiScaleFactor text size into account
		/* // TEMP: */ static constexpr Time GridTimeStep = Time::FromSec(1.0);
		if (GridTimeStep.Seconds <= 0.0)
			return;

		// TODO: Not too sure about the exact values here, these just came from randomly trying out numbers until it looked about right
		const f32 minAllowedSpacing = GuiScale(128.0f);
		const i32 maxSubDivisions = 6;

		// TODO: Go the extra step and add a fade animation for these too
		i32 gridLineSubDivisions = 0;
		for (gridLineSubDivisions = 0; gridLineSubDivisions < maxSubDivisions; gridLineSubDivisions++)
		{
			const f32 localSpaceXPerGridLine = timeline.Camera.WorldToLocalSpaceScale(vec2(timeline.Camera.TimeToWorldSpaceX(GridTimeStep), 0.0f)).x;
			const f32 localSpaceXPerGridLineSubDivided = localSpaceXPerGridLine * static_cast<f32>(gridLineSubDivisions + 1);

			if (localSpaceXPerGridLineSubDivided >= (minAllowedSpacing / (gridLineSubDivisions + 1)))
				break;
		}

		const auto minMaxVisibleTime = timeline.GetMinMaxVisibleTime(visibleTimeOverdraw);
		const i32 gridLineModToSkip = (1 << gridLineSubDivisions);
		u32 gridLineIndex = 0;

		const CourseBeatRange range = context.GetUsedBeatRangeFast();
		const auto& tempoMap = context.ActiveLane().TempoMap;
		tempoMap.ForEachBeatBar([&](const SortedTempoMap::ForEachBeatBarData& it)
		{
			const Time timeIt = tempoMap.BeatToTime(it.Beat);
			const bool pastEnd = !range.Contains(it.Beat);

			if ((gridLineIndex++ % gridLineModToSkip) == 0)
			{
				if (timeIt >= minMaxVisibleTime.Min && timeIt <= minMaxVisibleTime.Max)
					perGridFunc(ForEachGridLineData { timeIt, it.BarIndex, it.IsBar, it.Beat, pastEnd });
			}

			if (timeIt >= minMaxVisibleTime.Max || (it.IsBar && pastEnd))
				return ControlFlow::Break;

			// Skip the interior of offscreen bars and beats spaced less than a pixel apart.
			if (const auto endTime = UniformBarEndTime(tempoMap, it))
			{
				const i32 beatsPerBar = abs(it.Signature.GetBeatsPerBar());
				const f64 spacing = std::abs((*endTime - timeIt).Seconds) * gridLineModToSkip / beatsPerBar;
				if (Max(timeIt, *endTime) < minMaxVisibleTime.Min || spacing < timeline.Camera.TimePerScreenPixel().Seconds)
				{
					gridLineIndex += beatsPerBar - 1;
					return ControlFlow::Continue;
				}
			}
			return ControlFlow::Fallthrough;
		});
	}

	// NOTE: Drawing the waveform on top was originally intended to ensure it is always visible, though it can admittedly looks a bit weird at times...
	enum class WaveformDrawOrder { Background, Foreground };
	static constexpr WaveformDrawOrder TimelineWaveformDrawOrder = WaveformDrawOrder::Background;

	static constexpr f32 NoteHitAnimationDuration = 0.06f;
	static constexpr f32 NoteHitAnimationScaleStart = 1.35f, NoteHitAnimationScaleEnd = 1.0f;
	static constexpr f32 NoteDeleteAnimationDuration = 0.04f;

	static void PlaySoundEffectTypeForNoteType(ChartContext& context, NoteType noteType, TJA::GameType game, Time startTime = Time::Zero(), std::optional<Time> externalClock = {}, f32 pan = 0, i32 hitIndex = 0)
	{
		if (IsLongNote(noteType))
			noteType = RollHitType(noteType, game, hitIndex);
		const auto hit = GetBongoHit(noteType, game);
		if (hit == BongoHit::Clap)
			return context.SfxVoicePool.PlaySound(SoundEffectType::Clap, startTime, externalClock, pan);

		const bool ka = hit == BongoHit::Yellow || (hit == BongoHit::None && IsKaNote(noteType));
		if (!ka)
			context.SfxVoicePool.PlaySound(SoundEffectType::TaikoDon, startTime, externalClock, pan);
		if (ka || hit == BongoHit::Pink || IsKaDonNote(noteType))
			context.SfxVoicePool.PlaySound(SoundEffectType::TaikoKa, startTime, externalClock, pan);
	}

	static b8 IsTimelineCursorVisibleOnScreen(const TimelineCamera& camera, const TimelineRegions& regions, const Time cursorTime, const f32 edgePixelThreshold = 0.0f)
	{
		assert(edgePixelThreshold >= 0.0f);
		for (auto getCursorLocalSpaceX : { &TimelineCamera::TimeToLocalSpaceX, &TimelineCamera::TimeToLocalSpaceX_AtTarget }) {
			const auto cursorLocalSpaceX = std::invoke(getCursorLocalSpaceX, camera, cursorTime);
			if (cursorLocalSpaceX >= edgePixelThreshold && cursorLocalSpaceX <= ClampBot(regions.Content.GetWidth() - edgePixelThreshold, edgePixelThreshold))
				return true;
		}
		return false;
	}

	static Time GetDisplayedTimelineDuration(TimelineCamera& camera, const TimelineRegions& regions, const ChartProject& chart, const ChartCourse& course, std::optional<Time> targetChartDuration = std::nullopt)
	{
		const f32 visibleWidth = regions.Content.GetWidth();
		const Time noScrollDuration = camera.WorldSpaceXToTime(camera.LocalToWorldSpaceScale(vec2{ visibleWidth + 2 * TimelineCameraBaseScrollX, 0 }).x);
		return std::max(targetChartDuration.has_value() ? targetChartDuration.value() : chart.GetUsedDurationFast(course), noScrollDuration);
	}

	static Time GetDisplayedTimelineDuration(TimelineCamera& camera, const TimelineRegions& regions, const ChartContext& context, std::optional<Time> targetChartDuration = std::nullopt)
	{
		return GetDisplayedTimelineDuration(camera, regions, context.Chart, *context.ChartSelectedCourse, targetChartDuration);
	}

	static void ScrollToTimelinePosition(TimelineCamera& camera, const TimelineRegions& regions, const ChartProject& chart, const ChartCourse& course, Time targetTime, std::optional<Time> targetChartDuration = std::nullopt)
	{
		const f32 visibleWidth = regions.Content.GetWidth();

		const Time noScrollDuration = camera.WorldSpaceXToTime(camera.LocalToWorldSpaceScale(vec2{ visibleWidth + 2 * TimelineCameraBaseScrollX, 0}).x);
		const Time targetTimelineDuration = GetDisplayedTimelineDuration(camera, regions, chart, course, targetChartDuration);

		const f32 targetTimelineX = camera.WorldToLocalSpaceScale(vec2(camera.TimeToWorldSpaceX(targetTime), 0.0f)).x + 2.0f;
		const f32 targetTimelineOffset = ConvertRangeRClampInput(Time::Zero(), targetTimelineDuration, TimelineCameraBaseScrollX, -visibleWidth - TimelineCameraBaseScrollX, targetTime);
		const f32 cameraTargetPosition = targetTimelineX + targetTimelineOffset;
		camera.PositionTarget.x = cameraTargetPosition;
	}

	static void ScrollToTimelinePosition(TimelineCamera& camera, const TimelineRegions& regions, const ChartContext& context, Time targetTime, std::optional<Time> targetChartDuration = std::nullopt)
	{
		ScrollToTimelinePosition(camera, regions, context.Chart, *context.ChartSelectedCourse, targetTime, targetChartDuration);
	}

	static void ScrollToTimelinePositionNormalized(TimelineCamera& camera, const TimelineRegions& regions, const ChartProject& chart, const ChartCourse& course, f32 normalizedTargetPosition)
	{
		const Time chartDuration = chart.GetUsedDurationFast(course);
		ScrollToTimelinePosition(camera, regions, chart, course, normalizedTargetPosition * chartDuration, chartDuration);
	}

	static void ScrollToTimelinePositionNormalized(TimelineCamera& camera, const TimelineRegions& regions, const ChartContext& context, f32 normalizedTargetPosition)
	{
		ScrollToTimelinePositionNormalized(camera, regions, context.Chart, *context.ChartSelectedCourse, normalizedTargetPosition);
	}

	static f32 GetNotesWaveAnimationTimeAtIndex(i32 noteIndex, i32 notesCount, i32 direction)
	{
		// TODO: Proper "wave" placement animation (also maybe scale by beat instead of index?)
		const i32 animationIndex = (direction > 0) ? noteIndex : (notesCount - noteIndex);
		const f32 noteCountAnimationFactor = (1.0f / notesCount) * 2.0f;
		return NoteHitAnimationDuration + (animationIndex * (NoteHitAnimationDuration * noteCountAnimationFactor));
	}

	static constexpr BranchType NoteRoute(GenericList list)
	{
		return TimelineRowToBranchType(GenericListToTimelineRow(list));
	}

	static GenericList NoteListForRoute(BranchType route)
	{
		return route == BranchType::Expert ? GenericList::Notes_Expert :
			route == BranchType::Master ? GenericList::Notes_Master : GenericList::Notes_Normal;
	}

	static void SetNotesWaveAnimationTimes(std::vector<GenericListStructWithType>& noteItemsToAnimate, i32 direction = +1)
	{
		i32 notesCount = 0, noteIndex = 0;
		for (auto& item : noteItemsToAnimate) { if (IsNotesList(item.List)) notesCount++; }

		for (auto& item : noteItemsToAnimate)
			if (IsNotesList(item.List))
				item.Value.POD.Note.ClickAnimationTimeDuration = item.Value.POD.Note.ClickAnimationTimeRemaining = GetNotesWaveAnimationTimeAtIndex(noteIndex++, notesCount, direction);
	}

	static f32 GetTimelineNoteScaleFactor(b8 isPlayback, Time cursorTime, Beat cursorBeatOnPlaybackStart, const Note& note, Time noteTime)
	{
		// TODO: Handle AnimationTime > AnimationDuration differently so that range selected multi note placement can have a nice "wave propagation" effect
		if (note.ClickAnimationTimeRemaining > 0.0f)
			return ConvertRange<f32>(note.ClickAnimationTimeDuration, 0.0f, NoteHitAnimationScaleStart, NoteHitAnimationScaleEnd, note.ClickAnimationTimeRemaining);

		if (isPlayback && note.BeatTime >= cursorBeatOnPlaybackStart)
		{
			// TODO: Rewirte cleanup using ConvertRange
			const f32 timeUntilNote = (noteTime - cursorTime).ToSec_F32();
			if (timeUntilNote <= 0.0f && timeUntilNote >= -NoteHitAnimationDuration)
			{
				const f32 delta = (timeUntilNote / -NoteHitAnimationDuration);
				return Lerp(NoteHitAnimationScaleStart, NoteHitAnimationScaleEnd, delta);
			}
		}

		return 1.0f;
	}

	static void DrawTimelineNote(ChartGraphicsResources& gfx, ImDrawList* drawList, vec2 center, f32 scale, NoteType noteType, TJA::GameType game, f32 alpha = 1.0f)
	{
		SprID spr = SprID::Count;
		if (const auto hit = GetBongoHit(noteType, game); hit != BongoHit::None)
			spr = BongoNoteSprite(SprGroup::Timeline, hit);
		else switch (noteType)
		{
		case NoteType::Don: { spr = SprID::Timeline_Note_Don; } break;
		case NoteType::DonBig: { spr = SprID::Timeline_Note_DonBig; } break;
		case NoteType::Ka: { spr = SprID::Timeline_Note_Ka; } break;
		case NoteType::KaBig: { spr = SprID::Timeline_Note_KaBig; } break;
		case NoteType::RollPa:
		case NoteType::Drumroll: { spr = SprID::Timeline_Note_Drumroll; } break;
		case NoteType::RollClap:
		case NoteType::DrumrollBig: { spr = SprID::Timeline_Note_DrumrollBig; } break;
		case NoteType::Balloon: { spr = SprID::Timeline_Note_Balloon; } break;
		case NoteType::BalloonSpecial: { spr = SprID::Timeline_Note_BalloonSpecial; } break;
		case NoteType::DonBigHand: { spr = SprID::Timeline_Note_DonHand; } break;
		case NoteType::KaBigHand: { spr = SprID::Timeline_Note_KaHand; } break;
		case NoteType::KaDon: { spr = SprID::Timeline_Note_KaDon; } break;
		case NoteType::Adlib: { spr = SprID::Timeline_Note_Adlib; } break;
		case NoteType::Fuse: { spr = SprID::Timeline_Note_Fuse; } break;
		case NoteType::Bomb: { spr = SprID::Timeline_Note_Bomb; } break;
		}

		if (IsHandNote(noteType))
			gfx.DrawSprite(drawList, SprID::Timeline_Note_Arms, SprTransform::FromCenter(center, vec2(scale * GuiScaleFactorCurrent)), ImColor(1.0f, 1.0f, 1.0f, alpha));
		gfx.DrawSprite(drawList, spr, SprTransform::FromCenter(center, vec2(scale * GuiScaleFactorCurrent)), ImColor(1.0f, 1.0f, 1.0f, alpha));
	}

	static void DrawTimelineNoteDuration(ChartGraphicsResources& gfx, ImDrawList* drawList, vec2 centerHead, vec2 centerTail, NoteType noteType, TJA::GameType game, f32 alpha = 1.0f)
	{
		SprID spr = SprID::Count;
		if (const auto hit = GetBongoHit(noteType, game); hit != BongoHit::None)
			spr = BongoNoteSprite(SprGroup::Timeline, hit, true);
		else switch (noteType)
		{
		case NoteType::Don: { spr = SprID::Timeline_Note_DrumrollLong; } break;
		case NoteType::DonBig: { spr = SprID::Timeline_Note_DrumrollLongBig; } break;
		case NoteType::Ka: { spr = SprID::Timeline_Note_DrumrollLong; } break;
		case NoteType::KaBig: { spr = SprID::Timeline_Note_DrumrollLongBig; } break;
		case NoteType::RollPa:
		case NoteType::Drumroll: { spr = SprID::Timeline_Note_DrumrollLong; } break;
		case NoteType::RollClap:
		case NoteType::DrumrollBig: { spr = SprID::Timeline_Note_DrumrollLongBig; } break;
		case NoteType::Balloon: { spr = SprID::Timeline_Note_BalloonLong; } break;
		case NoteType::BalloonSpecial: { spr = SprID::Timeline_Note_BalloonLongSpecial; } break;
		case NoteType::DonBigHand: { spr = SprID::Timeline_Note_DrumrollLongBig; } break;
		case NoteType::KaBigHand: { spr = SprID::Timeline_Note_DrumrollLongBig; } break;
		case NoteType::KaDon: { spr = SprID::Timeline_Note_DrumrollLongBig; } break;
		case NoteType::Adlib: { spr = SprID::Timeline_Note_DrumrollLong; } break;
		case NoteType::Fuse: { spr = SprID::Timeline_Note_FuseLong; } break;
		case NoteType::Bomb: { spr = SprID::Timeline_Note_DrumrollLong; } break;
		}

		const SprInfo sprInfo = gfx.GetInfo(spr);
		if (sprInfo.SourceSize.x <= 0.0f) return;

		const f32 longL = Min(centerHead.x, centerTail.x);
		const f32 longR = Max(centerHead.x, centerTail.x);
		const f32 midScaleX = ((longR - longL) / (sprInfo.SourceSize.x)) * 3.0f;

		const SprStretchtOut split = StretchMultiPartSpr(gfx, spr,
			SprTransform::FromCenter((centerHead + centerTail) / 2.0f, vec2(GuiScaleFactorCurrent)), ImColor(1.0f, 1.0f, 1.0f, alpha),
			SprStretchtParam { 1.0f, midScaleX / GuiScaleFactorCurrent, 1.0f }, 3);

		for (size_t i = 0; i < 3; i++)
			gfx.DrawSprite(drawList, split.Quads[i]);
	}

	static void DrawTimelineNoteText(ChartGraphicsResources& gfx, ImDrawList* drawList, vec2 center, vec2 anchor,
		ImFont* font, FontBaseSizes fontBaseSize, f32 scale,
		std::string_view text, u32 textColor, u32 shadowColor, u32 bgColor = 0x00000000)
	{
		const f32 fontSize = (fontBaseSize * scale);
		const vec2 textSize = font->CalcTextSizeA(fontSize, F32Max, -1.0f, Gui::StringViewStart(text), Gui::StringViewEnd(text));
		const vec2 textPosition = (center - textSize * anchor) - vec2(0.0f, 1.0f);

		if ((bgColor & 0xFF000000) != 0)
			drawList->AddRectFilled(textPosition, textPosition + textSize, bgColor);
		Gui::DisableFontPixelSnap(true);
		Gui::AddTextWithDropShadow(drawList, font, fontSize, textPosition, textColor, text, 0.0f, nullptr, shadowColor);
		Gui::DisableFontPixelSnap(false);
	}

	static void DrawTimelineNoteBalloonPopCount(ChartGraphicsResources& gfx, ImDrawList* drawList, vec2 center, f32 scale, i32 popCount)
	{
		DrawTimelineNoteText(gfx, drawList, center, vec2(0.5f), FontMain, FontBaseSizes::Large, scale, std::to_string(popCount), NoteBalloonTextColor, NoteBalloonTextColorShadow);
	}

	static void DrawTimelineNoteCombo(ChartGraphicsResources& gfx, ImDrawList* drawList, vec2 center, f32 scale, i32 combo, b8 isComboNote)
	{
		DrawTimelineNoteText(gfx, drawList, center, vec2(0.5f, 1), FontMain, FontBaseSizes::Medium, scale, std::to_string(combo),
			isComboNote ? NoteComboTextColor : NoteComboTextColorNotCombo,
			isComboNote ? NoteComboTextColorShadow : NoteComboTextColorShadowNotCombo,
			TimelineBackgroundColor);
	}

	struct DrawTimelineRectBaseParam { vec2 TL, BR; f32 TriScaleL, TriScaleR; u32 ColorBorder, ColorOuter, ColorInner; b8 selected; };
	static void DrawTimelineRectBaseWithStartEndTriangles(ImDrawList* drawList, DrawTimelineRectBaseParam param)
	{
		const f32 outerOffset = ClampBot(GuiScale(2.0f), 1.0f);
		const f32 innerOffset = ClampBot(GuiScale(5.0f), 1.0f);
		Rect borderRect = Rect(param.TL, param.BR);

		drawList->AddRectFilled(borderRect.TL, borderRect.BR, param.ColorBorder);

		Rect outerRect = Rect(param.TL + vec2(outerOffset), param.BR - vec2(outerOffset));
		if (outerRect.GetWidth() < 1.0f) {
			// prevent shrinking further but cannot preserve full outline; center and draw as a single line
			outerRect.BR.x = outerRect.TL.x = param.TL.x + ClampBot(borderRect.GetWidth() / 2, 0.0f);
			drawList->AddLine(outerRect.TL, outerRect.BR, param.ColorOuter);
		}
		else {
			drawList->AddRectFilled(outerRect.TL, outerRect.BR, param.ColorOuter);
		}

		Rect innerRect = Rect(param.TL + vec2(innerOffset), param.BR - vec2(innerOffset));
		if (innerRect.GetWidth() > 0) {
			drawList->AddRectFilled(innerRect.TL, innerRect.BR, param.ColorInner);

			const f32 triH = (param.BR.y - param.TL.y) - innerOffset;
			const f32 triW = ClampTop(triH, (param.BR.x - param.TL.x) - innerOffset);
			if (param.TriScaleL > 0.0f)
				drawList->AddTriangleFilled(outerRect.TL, outerRect.TL + vec2(triW, triH), outerRect.TL + vec2(0.0f, triH), param.ColorOuter);
			else if (param.TriScaleL < 0.0f)
				drawList->AddTriangleFilled(outerRect.TL, outerRect.TL + vec2(triW, 0.0f), outerRect.TL + vec2(0.0f, triH), param.ColorOuter);

			if (param.TriScaleR > 0.0f)
				drawList->AddTriangleFilled(outerRect.BR, outerRect.BR - vec2(triW, 0.0f), outerRect.BR - vec2(0.0f, triH), param.ColorOuter);
			else if (param.TriScaleR < 0.0f)
				drawList->AddTriangleFilled(outerRect.BR, outerRect.BR - vec2(triW, triH), outerRect.BR - vec2(0.0f, triH), param.ColorOuter);
		}

		if (param.selected && borderRect.GetWidth() < 2 * outerOffset) { // border would be too thin; re-highlight
			if (borderRect.GetWidth() < 1.0f) { // too thin even if re-highlighted; draw as single line
				borderRect.BR.x = borderRect.TL.x = param.TL.x;
				drawList->AddLine(borderRect.TL, borderRect.BR, param.ColorBorder);
			}
			else {
				drawList->AddRectFilled(borderRect.TL, borderRect.BR, param.ColorBorder);
			}
		}
	}

	static void DrawTimelineGoGoTimeBackground(ImDrawList* drawList, vec2 tl, vec2 br, f32 animationScale, b8 selected)
	{
		const f32 centerX = (br.x + tl.x) * 0.5f;
		tl.x = Lerp(centerX, tl.x, animationScale);
		br.x = Lerp(centerX, br.x, animationScale);
		DrawTimelineRectBaseWithStartEndTriangles(drawList, DrawTimelineRectBaseParam { tl, br, 1.0f, 1.0f, selected ? TimelineGoGoBackgroundColorBorderSelected : TimelineGoGoBackgroundColorBorder, TimelineGoGoBackgroundColorOuter, TimelineGoGoBackgroundColorInner, selected });
	}

	static void DrawTimelineLyricsBackground(ImDrawList* drawList, vec2 tl, vec2 br, b8 selected)
	{
		DrawTimelineRectBaseWithStartEndTriangles(drawList, DrawTimelineRectBaseParam { tl, br, 1.0f, 0.0f, selected ? TimelineLyricsBackgroundColorBorderSelected : TimelineLyricsBackgroundColorBorder, TimelineLyricsBackgroundColorOuter, TimelineLyricsBackgroundColorInner, selected });
	}

	static void DrawTimelineJPOSScrollBackground(ImDrawList* drawList, vec2 tl, vec2 br, b8 selected)
	{
		DrawTimelineRectBaseWithStartEndTriangles(drawList, DrawTimelineRectBaseParam{ tl, br, 1.0f, 1.0f, selected ? TimelineJPOSScrollBackgroundColorBorderSelected : TimelineJPOSScrollBackgroundColorBorder, TimelineJPOSScrollBackgroundColorOuter, TimelineJPOSScrollBackgroundColorInner, selected });
	}

	static void DrawTimelineContentWaveform(const ChartTimeline& timeline, ImDrawList* drawList, Time chartSongOffset, const Audio::WaveformMipChain& waveformL, const Audio::WaveformMipChain& waveformR, f32 waveformAnimation)
	{
		const f32 waveformAnimationScale = Clamp(waveformAnimation, 0.0f, 1.0f);
		const f32 waveformAnimationAlpha = (waveformAnimationScale * waveformAnimationScale);
		const u32 waveformColor = Gui::ColorU32WithAlpha(TimelineWaveformBaseColor, waveformAnimationAlpha * 0.215f * (waveformR.IsEmpty() ? 2.0f : 1.0f));

		const Time waveformTimePerPixel = timeline.Camera.LocalSpaceXToTime(1.0f) - timeline.Camera.LocalSpaceXToTime(0.0f);
		const Time waveformDuration = waveformL.Duration;

		// parallax effect
		const Rect contentRect = timeline.Regions.Content;
		const f32 drawHeight = contentRect.GetHeight();
		const f32 scrollYRange = TimelineRowLayout(timeline.Camera, timeline.ShowBranchRows).MaxScroll(drawHeight);
		const f32 shiftAmount = std::min(drawHeight / 4, scrollYRange / 4);
		f32 drawOffsetY = (drawHeight - drawHeight) / 2;
		if (scrollYRange > 0)
			drawOffsetY += shiftAmount * 2 * (0.5 - timeline.Camera.PositionCurrent.y / scrollYRange);

		const f32 minAmplitude = (2.0f / drawHeight);
		for (size_t waveformIndex = 0; waveformIndex < 2; waveformIndex++)
		{
			const auto& waveform = (waveformIndex == 0) ? waveformL : waveformR;
			if (waveform.IsEmpty())
				continue;

			const auto& waveformMip = waveform.FindClosestMip(waveformTimePerPixel);
			for (i32 visiblePixel = 0; visiblePixel < contentRect.GetWidth(); /*visiblePixel++*/)
			{
				CustomDraw::WaveformChunk chunk;
				const Rect chunkRect = Rect::FromTLSize(timeline.LocalToScreenSpace(vec2(static_cast<f32>(visiblePixel), drawOffsetY)), vec2(static_cast<f32>(CustomDraw::WaveformPixelsPerChunk), drawHeight));

				for (i32 chunkPixel = 0; chunkPixel < CustomDraw::WaveformPixelsPerChunk; chunkPixel++)
				{
					const Time timeAtPixel = timeline.Camera.LocalSpaceXToTime(static_cast<f32>(visiblePixel)) - chartSongOffset;
					const b8 outOfBounds = (timeAtPixel < Time::Zero() || (timeAtPixel > waveformDuration));

					chunk.PerPixelAmplitude[chunkPixel] = outOfBounds ? 0.0f : (waveformAnimationScale * ClampBot(waveform.GetAmplitudeAt(waveformMip, timeAtPixel, waveformTimePerPixel), minAmplitude));
					visiblePixel++;
				}

				CustomDraw::DrawWaveformChunk(drawList, chunkRect, waveformColor, chunk);
			}
		}
	}

	struct DrawTimelineContentItemRowParam
	{
		ChartTimeline& Timeline;
		ChartContext& Context;
		ImDrawList* DrawListContent;
		ChartTimeline::MinMaxTime VisibleTime;
		b8 IsPlayback;
		Time CursorTime;
		Beat CursorBeatOnPlaybackStart;
	};

	// Normal also owns the common notes. Visit their original lists so drawing,
	// box selection and dragging all address the same editable notes.
	template <typename Func>
	static void ForEachRowList(TimelineRowType row, BranchType active, Func visit)
	{
		const auto list = TimelineRowToGenericList(row);
		if (list != GenericList::Count) visit(list);
		if (row == TimelineRowType::Notes && active != BranchType::Normal)
			visit(NoteListForRoute(active));
	}

	template <typename Func>
	static void ForEachTimelineItemRow(const ChartTimeline& timeline, BranchType active, Func visit)
	{
		ForEachTimelineRow(timeline, active, [&](const ForEachRowData& row)
		{
			if (row.RowType == TimelineRowType::BranchAreas) visit(row, GenericList::Count);
			else ForEachRowList(row.RowType, active, [&](GenericList list) { visit(row, list); });
		});
	}

	static bool ApplySelection(ChartTimeline::BoxSelectionAction action, bool selected, bool inside)
	{
		using Action = ChartTimeline::BoxSelectionAction;
		switch (action)
		{
		case Action::Clear: return inside;
		case Action::Add: return selected || inside;
		case Action::Sub: return selected && !inside;
		case Action::XOR: return selected != inside;
		}
		return selected;
	}

	static bool IsNoteOnRow(const ChartContext& context, TimelineRowType row, BranchType source, Beat beat)
	{
		if (source != BranchType::Normal) return true;
		if (context.ChartSelectedBranch == BranchType::Normal) return row == TimelineRowType::Notes;
		return (row == TimelineRowType::Notes) == (context.ChartSelectedCourse->BranchAt(beat) == nullptr);
	}

	static void DrawBranchRow(const DrawTimelineContentItemRowParam& param, const ForEachRowData& row)
	{
		const auto& context = param.Context;
		const auto& course = *context.ChartSelectedCourse;
		const auto& timeline = param.Timeline;
		auto* draw = param.DrawListContent;
		auto x = [&](Beat at) { return timeline.Regions.Content.TL.x + timeline.Camera.TimeToLocalSpaceX(context.BeatToTime(at)); };
		const float top = timeline.Regions.Content.TL.y + row.LocalY;
		const float bottom = top + row.LocalHeight;
		const float textY = top + (row.LocalHeight - Gui::GetFontSize()) * 0.5f;
		const auto route = row.RowType == TimelineRowType::Notes ? context.ChartSelectedBranch : TimelineRowToBranchType(row.RowType);
		using Kind = TJA::ParsedChartCommandType;
		std::map<Beat, std::string> labels;
		auto marker = [&](Beat at, Kind kind, std::string prefix)
		{
			if (kind != Kind::ResetAccuracyValues && kind != Kind::BranchLevelHold) return;
			auto& label = labels[at];
			if (!label.empty()) label += "  ";
			label += prefix + (kind == Kind::ResetAccuracyValues ? "#SECTION" : "#LEVELHOLD");
		};
		const bool points = row.RowType == TimelineRowType::BranchCommands;
		if (points)
		{
			for (const auto& [at, cmd] : course.ExtraCommands) marker(at, cmd.Type, "");
			for (const auto& event : context.ActiveLane().SharedMarkers) marker(event.Display, event.Type, "");
		}
		for (size_t i = 0; i < course.Branches.size(); ++i)
		{
			const auto& area = course.Branches[i];
			const float left = x(area.Start), right = x(area.End);
			if (right < timeline.Regions.Content.TL.x - 1 || left > timeline.Regions.Content.BR.x) continue;
			if (points)
			{
				if (area.Start == area.End) labels[area.Start] += BranchCaption(area);
				for (const auto& cmd : area.Prefix) marker(area.Start, cmd.Type, "");
				for (const auto& path : area.Paths)
					for (const auto& [at, cmd] : path.Commands)
						if (!SharedBranchEvent(cmd.Type)) marker(at, cmd.Type, std::string(BranchNames[EnumToIndex(path.Type)]) + " ");
			}
			else if (row.RowType == TimelineRowType::BranchAreas && left < right)
			{
				DrawTimelineGoGoTimeBackground(draw, vec2(left, top + 3), vec2(right, bottom - 2), area.ExpansionAnimationCurrent, area.IsSelected);
				const auto caption = BranchCaption(area);
				const float labelX = Max(left + GuiScale(12.0f), timeline.Regions.Content.TL.x + GuiScale(5.0f));
				const float end = Min(right - GuiScale(5.0f), timeline.Regions.Content.BR.x);
				if (labelX < end)
				{
					draw->PushClipRect(vec2(labelX, top + 3), vec2(end, bottom - 2), true);
					Gui::AddTextWithDropShadow(draw, vec2(labelX, textY), TimelineItemTextColor, caption, TimelineItemTextColorShadow);
					draw->PopClipRect();
				}
				if (timeline.Regions.Content.IsHovered && Gui::IsMouseHoveringRect(vec2(left, top), vec2(right, bottom)) && Gui::CalcTextSize(caption.c_str()).x > end - labelX)
					Gui::SetTooltip("%s", caption.c_str());
			}
			else if (route != BranchType::Count && left < right)
			{
				const u32 color = area.Reachable(route) ? BranchLaneTint[EnumToIndex(route)] : UnreachableLaneTint;
				draw->AddRectFilled(vec2(left, top), vec2(right, bottom - (row.RowType == TimelineRowType::Notes ? 3 : 1)), color);
				if (const auto* path = area.Path(route); path && path->ShortBy > Beat::Zero())
					draw->AddRectFilled(vec2(x(area.End - path->ShortBy), top), vec2(right, bottom), IM_COL32(38, 38, 38, 240));
			}
		}
		for (auto it = labels.begin(); it != labels.end(); ++it)
		{
			const float left = x(it->first);
			auto next = std::next(it);
			const float right = next == labels.end() ? timeline.Regions.Content.BR.x : x(next->first);
			if (left > timeline.Regions.Content.BR.x || right < timeline.Regions.Content.TL.x) continue;
			draw->AddLine(vec2(left, top + 2), vec2(left, bottom - 2), IM_COL32(131, 207, 221, 245), 2);
			draw->PushClipRect(vec2(left, top), vec2(right, bottom), true);
			draw->AddText(vec2(left + 5, textY), IM_COL32(198, 231, 238, 255), it->second.c_str());
			draw->PopClipRect();
		}
	}

	template <typename T, TimelineRowType RowType>
	static void DrawTimelineContentItemRowT(DrawTimelineContentItemRowParam param, const ForEachRowData& rowIt, const BeatSortedList<T>& list, BranchType source = BranchType::Normal)
	{
		ChartTimeline& timeline = param.Timeline;
		ChartContext& context = param.Context;
		ImDrawList* drawListContent = param.DrawListContent;
		const TimelineCamera& camera = timeline.Camera;
		const ChartTimeline::MinMaxTime visibleTime = param.VisibleTime;

		// TODO: Do culling by first determining min/max visible beat times then use those to continue / break inside loop (although problematic with TimeOffset?)
		if constexpr (std::is_same_v<T, Note>)
		{
			const auto& lane = context.Preview(*context.ChartSelectedCourse, rowIt.RowType == TimelineRowType::Notes ? context.ChartSelectedBranch : source);
			for (const Note& it : list)
			{
				if (!IsNoteOnRow(context, rowIt.RowType, source, it.BeatTime)) continue;
				const Time startTime = context.BeatToTime(it.GetStart()) + it.TimeOffset;
				const Time endTime = (it.BeatDuration > Beat::Zero()) ? context.BeatToTime(it.GetEnd()) + it.TimeOffset : startTime;
				if (endTime < visibleTime.Min || startTime > visibleTime.Max)
					continue;

				const vec2 localTL = vec2(timeline.Camera.TimeToLocalSpaceX(startTime), rowIt.LocalY);
				const vec2 localCenter = localTL + vec2(0.0f, rowIt.LocalHeight * 0.5f);
				vec2 localTR = localTL;
				vec2 localCenterEnd = localCenter;

				const auto game = lane.GameTypeAt(it.BeatTime);
				if (it.BeatDuration > Beat::Zero())
				{
					localTR = vec2(timeline.Camera.TimeToLocalSpaceX(endTime), rowIt.LocalY);
					localCenterEnd = localTR + vec2(0.0f, rowIt.LocalHeight * 0.5f);
					DrawTimelineNoteDuration(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), timeline.LocalToScreenSpace(localCenterEnd), it.Type, game);
				}

				const f32 noteScaleFactor = GetTimelineNoteScaleFactor(param.IsPlayback, param.CursorTime, param.CursorBeatOnPlaybackStart, it, startTime);
				DrawTimelineNote(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), noteScaleFactor, it.Type, game);

				if (IsBalloonNote(it.Type) || it.BalloonPopCount > 0)
					DrawTimelineNoteBalloonPopCount(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), noteScaleFactor, it.BalloonPopCount);

				if (it.IsSelected)
				{
					// NOTE: Draw the note itself with the time offset applied but draw the hitbox at the original beat center
					const f32 localSpaceTimeOffsetX = timeline.Camera.WorldToLocalSpaceScale(vec2(timeline.Camera.TimeToWorldSpaceX(it.TimeOffset), 0.0f)).x;

					const vec2 hitBoxSize = vec2(GuiScale((IsBigNote(it.Type) ? TimelineSelectedNoteHitBoxSizeBig : TimelineSelectedNoteHitBoxSizeSmall)));
					timeline.TempSelectionBoxesDrawBuffer.push_back(ChartTimeline::TempDrawSelectionBox { Rect::FromCenterSize(timeline.LocalToScreenSpace(localCenter - vec2(localSpaceTimeOffsetX, 0.0f)), hitBoxSize), TimelineSelectedNoteBoxBackgroundColor, TimelineSelectedNoteBoxBorderColor });
					if (it.BeatDuration > Beat::Zero())
						timeline.TempSelectionBoxesDrawBuffer.push_back(ChartTimeline::TempDrawSelectionBox{ Rect::FromCenterSize(timeline.LocalToScreenSpace(localCenterEnd - vec2(localSpaceTimeOffsetX, 0.0f)), hitBoxSize), TimelineSelectedNoteBoxBackgroundColor, TimelineSelectedNoteBoxBorderColor });

					DrawTimelineNoteCombo(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter - vec2(localSpaceTimeOffsetX, hitBoxSize.y / 2)), noteScaleFactor, it.TempComboCount, IsComboNote(it.Type));
				}
			}

			if (!timeline.TempDeletedNoteAnimationsBuffer.empty())
			{
				for (const auto& data : timeline.TempDeletedNoteAnimationsBuffer)
				{
					if (data.Branch != source || !IsNoteOnRow(context, rowIt.RowType, source, data.OriginalNote.BeatTime))
						continue;

					const Time startTime = context.BeatToTime(data.OriginalNote.BeatTime) + data.OriginalNote.TimeOffset;
					const Time endTime = startTime;
					if (endTime < visibleTime.Min || startTime > visibleTime.Max)
						continue;

					const vec2 localTL = vec2(camera.TimeToLocalSpaceX(startTime), rowIt.LocalY);
					const vec2 localCenter = localTL + vec2(0.0f, rowIt.LocalHeight * 0.5f);

					const f32 noteScaleFactor = ConvertRange(0.0f, NoteDeleteAnimationDuration, 1.0f, 0.0f, ClampBot(data.ElapsedTimeSec, 0.0f));
					DrawTimelineNote(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), noteScaleFactor, data.OriginalNote.Type, context.ActiveLane().GameTypeAt(data.OriginalNote.BeatTime));
					// TODO: Also animate duration fading out or "collapsing" some other way (?)
				}
			}

			if (!timeline.TempSelectionBoxesDrawBuffer.empty())
			{
				for (const auto& box : timeline.TempSelectionBoxesDrawBuffer)
				{
					drawListContent->AddRectFilled(box.ScreenSpaceRect.TL, box.ScreenSpaceRect.BR, box.FillColor);
					drawListContent->AddRect(box.ScreenSpaceRect.TL, box.ScreenSpaceRect.BR, box.BorderColor);
				}
				timeline.TempSelectionBoxesDrawBuffer.clear();
			}

			// NOTE: Long note placement preview
			if (timeline.LongNotePlacement.IsActive && context.EditableBranch(timeline.LongNotePlacement.GetMin()) == source && IsNoteOnRow(context, rowIt.RowType, source, timeline.LongNotePlacement.GetMin()))
			{
				const Beat minBeatAfter = timeline.LongNotePlacement.GetMin(), maxBeat = timeline.LongNotePlacement.GetMax();
				const vec2 localTL = vec2(timeline.Camera.TimeToLocalSpaceX(context.BeatToTime(minBeatAfter)), rowIt.LocalY);
				const vec2 localCenter = localTL + vec2(0.0f, rowIt.LocalHeight * 0.5f);
				const vec2 localTR = vec2(timeline.Camera.TimeToLocalSpaceX(context.BeatToTime(maxBeat)), rowIt.LocalY);
				const vec2 localCenterEnd = localTR + vec2(0.0f, rowIt.LocalHeight * 0.5f);
				const auto game = context.ActiveLane().GameTypeAt(minBeatAfter);
				DrawTimelineNoteDuration(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), timeline.LocalToScreenSpace(localCenterEnd), timeline.LongNotePlacement.NoteType, game, 0.7f);
				DrawTimelineNote(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), 1.0f, timeline.LongNotePlacement.NoteType, game, 0.7f);

				if (IsBalloonNote(timeline.LongNotePlacement.NoteType))
					DrawTimelineNoteBalloonPopCount(context.Gfx, drawListContent, timeline.LocalToScreenSpace(localCenter), 1.0f, DefaultBalloonPopCount(maxBeat - minBeatAfter, timeline.CurrentGridBarDivision));
			}
		}
		else if constexpr (std::is_same_v<T, GoGoRange>)
		{
			for (const GoGoRange& it : list)
			{
				const Time startTime = context.BeatToTime(it.GetStart());
				const Time endTime = context.BeatToTime(it.GetEnd());
				if (endTime < visibleTime.Min || startTime > visibleTime.Max)
					continue;

				static constexpr f32 margin = 1.0f;
				const vec2 localTL = vec2(camera.TimeToLocalSpaceX(startTime), 0.0f) + vec2(0.0f, rowIt.LocalY + margin);
				const vec2 localBR = vec2(camera.TimeToLocalSpaceX(endTime), 0.0f) + vec2(0.0f, rowIt.LocalY + rowIt.LocalHeight - (margin * 2.0f));
				DrawTimelineGoGoTimeBackground(drawListContent, timeline.LocalToScreenSpace(localTL) + vec2(0.0f, 2.0f), timeline.LocalToScreenSpace(localBR), it.ExpansionAnimationCurrent, it.IsSelected);
			}
		}
		else if constexpr (std::is_same_v<T, LyricChange>)
		{
			const Beat chartBeatDuration = context.GetUsedBeatRangeFast().End();

			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
			for (size_t i = 0; i < list.size(); i++)
			{
				const LyricChange* prevLyric = IndexOrNull(static_cast<i32>(i) - 1, list);
				const LyricChange& thisLyric = list[i];
				const LyricChange* nextLyric = IndexOrNull(i + 1, list);
				if (thisLyric.Lyric.empty() && prevLyric != nullptr && !prevLyric->Lyric.empty())
					continue;

				const Beat nowBeat = (thisLyric.BeatTime <= chartBeatDuration) ? chartBeatDuration : Beat::OpenEnd();
				const Time startTime = context.BeatToTime(thisLyric.BeatTime);
				const Time endTime = context.BeatToTime(thisLyric.Lyric.empty() ? thisLyric.BeatTime : (nextLyric != nullptr) ? nextLyric->BeatTime : nowBeat);
				if (endTime < visibleTime.Min || startTime > visibleTime.Max)
					continue;

				const vec2 localSpaceTL = vec2(camera.TimeToLocalSpaceX(startTime), rowIt.LocalY);
				const vec2 localSpaceBR = vec2(camera.TimeToLocalSpaceX(endTime), rowIt.LocalY + rowIt.LocalHeight);
				const vec2 localSpaceCenter = localSpaceTL + vec2(0.0f, rowIt.LocalHeight * 0.5f);

				const f32 textHeight = Gui::GetFontSize();
				const vec2 textPosition = timeline.LocalToScreenSpace(localSpaceCenter + vec2(4.0f, textHeight * -0.5f));

				Gui::DisableFontPixelSnap(true);
				{
					const Rect lyricsBarRect = Rect(timeline.LocalToScreenSpace(localSpaceTL + vec2(0.0f, 1.0f)), timeline.LocalToScreenSpace(localSpaceBR));

					DrawTimelineLyricsBackground(drawListContent, lyricsBarRect.TL, lyricsBarRect.BR, thisLyric.IsSelected);

					// HACK: Try to at least somewhat visalize the tail being selected, for now
					if (thisLyric.IsSelected || (nextLyric != nullptr && nextLyric->IsSelected))
					{
						const vec2 width = vec2(GuiScale(1.0f), 0.0f);
						drawListContent->AddRectFilled(lyricsBarRect.GetTR() - width, lyricsBarRect.GetBR() + width, (nextLyric != nullptr && nextLyric->IsSelected) ? TimelineLyricsBackgroundColorBorderSelected : TimelineLyricsBackgroundColorBorder);
					}

					static constexpr f32 borderLeft = 2.0f, borderRight = 5.0f;
					const ImVec4 clipRect = { lyricsBarRect.TL.x + borderLeft, lyricsBarRect.TL.y, lyricsBarRect.BR.x - borderRight, lyricsBarRect.BR.y };

					if (Absolute(clipRect.z - clipRect.x) > (borderLeft + borderRight))
						Gui::AddTextWithDropShadow(drawListContent, nullptr, 0.0f, textPosition, TimelineLyricsTextColor, thisLyric.Lyric, 0.0f, &clipRect, TimelineLyricsTextColorShadow);
				}
				Gui::DisableFontPixelSnap(false);
			}
			Gui::PopFont();
		}
		else
		{
			static constexpr f32 compactFormatStringZoomLevelThreshold = 0.25f;
			const b8 useCompactFormat = (camera.ZoomTarget.x < compactFormatStringZoomLevelThreshold);
			const f32 textHeight = Gui::GetFontSize();
			const f32 lineHeight = textHeight * 0.67f; // compact height, might need to adjust for different fonts
			const TempoChange* tempoChangeAtCursor = nullptr;

			for (const auto& it : list)
			{
				const Time startTime = context.BeatToTime(GetBeat(it));
				Time endTime = startTime;
				if constexpr (std::is_same_v<T, JPOSScrollChange>) {
					endTime = startTime + Time::FromSec(it.Duration);
				}
				if (endTime < visibleTime.Min || startTime > visibleTime.Max)
					continue;

				const vec2 localSpaceTL = vec2(camera.TimeToLocalSpaceX(startTime), rowIt.LocalY);
				const vec2 localSpaceBL = localSpaceTL + vec2(0.0f, rowIt.LocalHeight);
				const vec2 localSpaceCenter = localSpaceTL + vec2(0.0f, rowIt.LocalHeight * 0.5f);
				const vec2 textPosition1 = timeline.LocalToScreenSpace(localSpaceCenter + vec2(3.0f, textHeight * -0.5f));
				const vec2 textPosition2 = timeline.LocalToScreenSpace(localSpaceCenter + vec2(3.0f, (textHeight + lineHeight) * -0.5f));

				Gui::DisableFontPixelSnap(true);
				{
					[[maybe_unused]] char b[32]; std::string_view text; u32 lineColor = TimelineDefaultLineColor; u32 textColor = TimelineItemTextColor;
					if constexpr (std::is_same_v<T, TempoChange>) {
						auto signature = TimeSignatureOrDefault(context.ActiveLane().TempoMap.Signature.TryFindLastAtBeat(GetBeat(it)));
						text = std::string_view(b, sprintf_s(b, useCompactFormat ? "%.0f BPM" : "%g BPM", it.Tempo.BPM));
						lineColor = (Sign(signature / it.Tempo.BPM) > 0) ? TimelineTempoChangeLineColor : TimelineTempoChangeNegativeDurationLineColor;
					}
					if constexpr (std::is_same_v<T, TimeSignatureChange>) {
						auto tempo = TempoOrDefault(context.ActiveLane().TempoMap.Tempo.TryFindLastAtBeat(GetBeat(it)));
						text = std::string_view(b, sprintf_s(b, "%d/%d", it.Signature.Numerator, it.Signature.Denominator));
						lineColor = (Sign(it.Signature / tempo.BPM) > 0) ? TimelineSignatureChangeLineColor : TimelineSignatureChangeNegativeDurationLineColor;
						textColor = IsTimeSignatureSupported(it.Signature) ? TimelineItemTextColor : TimelineItemTextColorWarning;
					}
					if constexpr (std::is_same_v<T, ScrollChange>) { text = std::string_view(b, sprintf_s(b, "%sx", it.ScrollSpeed.toStringCompat("x\n").c_str())); lineColor = it.ScrollSpeed.IsReal() ? TimelineScrollChangeLineColor : TimelineScrollChangeComplexLineColor; }
					if constexpr (std::is_same_v<T, BarLineChange>) { text = it.IsVisible ? "On" : "Off"; lineColor = TimelineBarLineChangeLineColor; }
					if constexpr (std::is_same_v<T, GameTypeChange>) { text = TJA::GameTypeName(it.Type); lineColor = TimelineScrollTypeLineColor; }
					if constexpr (std::is_same_v<T, ScrollType>) { text = UI_StrRuntime(ToI18nString(it.Method)); lineColor = TimelineScrollTypeLineColor; }
					if constexpr (std::is_same_v<T, JPOSScrollChange>) { text = std::string_view(b, sprintf_s(b, "%s", it.Move.toStringCompat("\n").c_str())); }
					if constexpr (std::is_same_v<T, SuddenChange>) {
						auto st = TJA::GetSuddenActiveState(it);
						text = std::string_view(b, sprintf_s(b, st.HideRollActive ? "%gs\nHide rolls" : st.MoveActive ? "%gs\n%gs" : "%gs", it.AppearanceOffset.Seconds, it.MovementOffset.Seconds));
						lineColor = st.MoveDelayVisible ? TimelineSuddenChangeDelayMoveLineColor : TimelineSuddenChangeLineColor;
					}
					if constexpr (std::is_same_v<T, HiSpeedChange>) { text = std::string_view(b, sprintf_s(b, "%sx", it.HiSpeed.toStringCompat("x\n").c_str())); lineColor = it.HiSpeed.IsReal() ? TimelineHiSpeedChangeLineColor : TimelineHiSpeedChangeComplexLineColor; }

					const size_t idxNewline = text.find('\n');
					const b8 is2Lines = (idxNewline != text.npos);
					const auto text1 = is2Lines ? std::string_view(text).substr(0, idxNewline) : text;
					const auto text2 = is2Lines ? std::string_view(text).substr(idxNewline + 1) : "";

					const vec2 textSize = vec2(std::max(Gui::CalcTextSize(text1).x, Gui::CalcTextSize(text2).x), is2Lines ? textHeight + lineHeight : textHeight);
					const vec2& textPosition = (idxNewline != text.npos) ? textPosition2 : textPosition1;

					drawListContent->AddRectFilled(vec2(timeline.LocalToScreenSpace(localSpaceTL).x, textPosition.y), textPosition + textSize, TimelineBackgroundColor);
					if constexpr (std::is_same_v<T, JPOSScrollChange>) {
						// draw bar background; still need the simple text background if too narrow
						static constexpr f32 margin = 0.0f;
						const vec2 localTL = vec2(camera.TimeToLocalSpaceX(startTime), 0.0f) + vec2(0.0f, rowIt.LocalY + margin);
						const vec2 localBR = vec2(camera.TimeToLocalSpaceX(endTime), 0.0f) + vec2(0.0f, rowIt.LocalY + rowIt.LocalHeight - (margin * 2.0f));
						DrawTimelineJPOSScrollBackground(drawListContent, timeline.LocalToScreenSpace(localTL) + vec2(0.0f, 2.0f), timeline.LocalToScreenSpace(localBR), it.IsSelected);
					}
					else {
						drawListContent->AddLine(timeline.LocalToScreenSpace(localSpaceTL + vec2(0.0f, 1.0f)), timeline.LocalToScreenSpace(localSpaceBL), it.IsSelected ? TimelineSelectedItemLineColor : lineColor);
					}
					Gui::AddTextWithDropShadow(drawListContent, textPosition, textColor, text1, TimelineItemTextColorShadow);
					if (is2Lines)
						Gui::AddTextWithDropShadow(drawListContent, textPosition + vec2(0, lineHeight), textColor, text2, TimelineItemTextColorShadow);

					if (it.IsSelected)
					{
						const vec2 lineStartEnd[2] = { textPosition + vec2(0.0f, textSize.y), textPosition + textSize };
						drawListContent->AddLine(lineStartEnd[0] + vec2(1.0f), lineStartEnd[1] + vec2(1.0f), TimelineItemTextUnderlineColorShadow);
						drawListContent->AddLine(lineStartEnd[0], lineStartEnd[1], TimelineItemTextUnderlineColor);
					}
				}
				Gui::DisableFontPixelSnap(false);
			}
		}
	}

	static constexpr f32 TimeToScrollbarLocalSpaceX(Time time, const TimelineRegions& regions, Time chartDuration)
	{
		return static_cast<f32>(ConvertRange<f64>(0.0, chartDuration.ToSec(), 0.0, regions.ContentScrollbarX.GetWidth(), time.ToSec()));
	}

	static constexpr f32 TimeToScrollbarLocalSpaceXClamped(Time time, const TimelineRegions& regions, Time chartDuration)
	{
		return Clamp(TimeToScrollbarLocalSpaceX(time, regions, chartDuration), 1.0f, regions.ContentScrollbarX.GetWidth() - 2.0f);
	}

	static void DrawTimelineScrollbarXWaveform(const ChartTimeline& timeline, ImDrawList* drawList, Time chartSongOffset, Time chartDuration, const Audio::WaveformMipChain& waveformL, const Audio::WaveformMipChain& waveformR, f32 waveformAnimation)
	{
		assert(!waveformL.IsEmpty());
		const f32 waveformAnimationScale = Clamp(waveformAnimation, 0.0f, 1.0f);
		const f32 waveformAnimationAlpha = (waveformAnimationScale * waveformAnimationScale);
		const u32 waveformColor = Gui::ColorU32WithAlpha(TimelineWaveformBaseColor, waveformAnimationAlpha * 0.5f * (waveformR.IsEmpty() ? 2.0f : 1.0f));

		const Time waveformTimePerPixel = Time::FromSec(chartDuration.ToSec() / ClampBot(timeline.Regions.ContentScrollbarX.GetWidth(), 1.0f));
		const Time waveformDuration = waveformL.Duration;

		const Rect scrollbarRect = timeline.Regions.ContentScrollbarX;
		const f32 scrollbarHeight = scrollbarRect.GetHeight();

		const f32 minAmplitude = (2.0f / scrollbarHeight);
		for (size_t waveformIndex = 0; waveformIndex < 2; waveformIndex++)
		{
			const auto& waveform = (waveformIndex == 0) ? waveformL : waveformR;
			if (waveform.IsEmpty())
				continue;

			const auto& waveformMip = waveform.FindClosestMip(waveformTimePerPixel);
			for (i32 visiblePixel = 0; visiblePixel < scrollbarRect.GetWidth(); /*visiblePixel++*/)
			{
				CustomDraw::WaveformChunk chunk;
				const Rect chunkRect = Rect::FromTLSize(timeline.LocalToScreenSpace_ScrollbarX(vec2(static_cast<f32>(visiblePixel), 0.5f)), vec2(static_cast<f32>(CustomDraw::WaveformPixelsPerChunk), scrollbarHeight));

				for (i32 chunkPixel = 0; chunkPixel < CustomDraw::WaveformPixelsPerChunk; chunkPixel++)
				{
					const Time timeAtPixel = (waveformTimePerPixel * static_cast<f64>(visiblePixel)) - chartSongOffset;
					const b8 outOfBounds = (timeAtPixel < Time::Zero() || (timeAtPixel > waveformDuration));

					chunk.PerPixelAmplitude[chunkPixel] = outOfBounds ? 0.0f : (waveformAnimationScale * ClampBot(waveform.GetAmplitudeAt(waveformMip, timeAtPixel, waveformTimePerPixel), minAmplitude));
					visiblePixel++;
				}

				CustomDraw::DrawWaveformChunk(drawList, chunkRect, waveformColor, chunk);
			}
		}
	}

	static void DrawTimelineScrollbarXMinimap(const ChartTimeline& timeline, ImDrawList* drawList, const ChartCourse& course, BranchType branch, Time chartDuration)
	{
		const vec2 localNoteRectSize = GuiScale(vec2(2.0f, 4.0f)); // timeline.Regions.ContentScrollbarX.GetHeight() * 0.25f;
		const f32 localNoteCenterY = timeline.Regions.ContentScrollbarX.GetHeight() * /*0.5f*//*0.75f*/0.25f;

		// TODO: Also draw other timeline items... tempo / signature changes, gogo-time etc. (?)
		for (const Note& note : course.GetNotes(branch))
		{
			const f32 localHeadX = TimeToScrollbarLocalSpaceX(course.TempoMap.BeatToTime(note.GetStart()) + note.TimeOffset, timeline.Regions, chartDuration);
			Rect screenNoteRect = Rect::FromCenterSize(timeline.LocalToScreenSpace_ScrollbarX(vec2(localHeadX, localNoteCenterY)), localNoteRectSize);

			if (note.BeatDuration > Beat::Zero())
			{
				const f32 localTailX = TimeToScrollbarLocalSpaceX(course.TempoMap.BeatToTime(note.GetEnd()) + note.TimeOffset, timeline.Regions, chartDuration);
				screenNoteRect.BR.x += (localTailX - localHeadX);
			}

			const auto hit = GetBongoHit(note.Type, course.GameTypeAt(note.BeatTime));
			const u32 color = hit == BongoHit::None ? *NoteTypeToColorMap[EnumToIndex(note.Type)] : BongoHitColor(hit);
			drawList->AddRectFilled(screenNoteRect.TL, screenNoteRect.BR, note.IsSelected ? NoteColorWhite : color);
			// drawList->AddRect(screenNoteRect.TL, screenNoteRect.BR, NoteColorWhite, 0.0f, ImDrawFlags_None, 2.0f);
		}
	}

	static void UpdateTimelinePlaybackAndMetronomneSounds(ChartContext& context, b8 playbackSoundsEnabled, ChartTimeline::MetronomeData& metronome)
	{
		static constexpr Time frameTimeThresholdAtWhichPlayingSoundsMakesNoSense = Time::FromMS(250.0);
		static constexpr Time playbackSoundFutureOffset = Time::FromSec(1.0 / 25.0);

		Time& nonSmoothCursorThisFrame = context.CursorNonSmoothTimeThisFrame;
		Time& nonSmoothCursorLastFrame = context.CursorNonSmoothTimeLastFrame;

		nonSmoothCursorLastFrame = nonSmoothCursorThisFrame;
		nonSmoothCursorThisFrame = (context.SongVoice.GetPosition() + context.Chart.SongOffset);

		const Time elapsedCursorTimeSinceLastUpdate = (nonSmoothCursorLastFrame - nonSmoothCursorThisFrame);
		if (elapsedCursorTimeSinceLastUpdate >= frameTimeThresholdAtWhichPlayingSoundsMakesNoSense)
			return;

		const Time futureOffset = (playbackSoundFutureOffset * Min(context.SongVoice.GetPlaybackSpeed(), 1.0f));

		if (playbackSoundsEnabled)
		{
			auto checkNoteSound = [&](Time noteTime)
			{
				const Time offsetNoteTime = noteTime - futureOffset;
				if (offsetNoteTime < nonSmoothCursorLastFrame)
					return -1; // too early
				if (offsetNoteTime >= nonSmoothCursorThisFrame)
					return 1; // too late
				return 0;
			};
			auto handleNotePlayback = [&](const ChartCourse* course, BranchType branch, const Note& note, i32 nLanes, i32 iLane)
			{
				auto playNoteSound = [&](Time noteTime, i32 hitIndex = 0)
				{
					const f32 pan = (nLanes <= 1) ? 0 : 2.0 * iLane / (nLanes - 1) - 1;
					const Time startTime = Min(nonSmoothCursorThisFrame - noteTime, Time::Zero());
					PlaySoundEffectTypeForNoteType(context, note.Type, course->GameTypeAt(note.BeatTime), startTime, noteTime, pan, hitIndex);
				};
				if (note.BeatDuration > Beat::Zero())
				{
					auto checkLongNoteHits = [&](i32 nHits, auto&& getHitTime)
					{
						auto checkHitTime = [&](i32 iHit) { return checkNoteSound(getHitTime(iHit)); };
						auto range = Range(0, nHits, checkHitTime);
						const b8 inBound = (checkHitTime(0) <= 0 && checkHitTime(nHits) >= 0); // inclusive check to prevent missing hits
						if (!inBound)
							return;

						// binary search for playing hits
						auto [iHitMin, iHitLimit] = std::equal_range(range.begin(), range.end(), 0);
						// skip unhearable voices due to simultaneous voice limit
						for (i32 iHit = std::max(iHitMin.Idx, iHitLimit.Idx - i32{ Audio::AudioEngine::MaxSimultaneousVoices }); iHit < iHitLimit.Idx; ++iHit)
							playNoteSound(getHitTime(iHit), iHit);
					};

					if (IsBalloonNote(note.Type))
					{
						const Time timeHead = course->TempoMap.BeatToTime(note.BeatTime);
						const Time timeEnd = course->TempoMap.BeatToTime(note.GetEnd());
						auto getHitTime = [&](i32 iHit) { return ConvertRange(0, i32{ note.BalloonPopCount }, timeHead, timeEnd, iHit) + note.TimeOffset; };
						checkLongNoteHits(note.BalloonPopCount, getHitTime);
					}
					else
					{
						// assume positive beat progression during roll
						const Beat drummrollBeatInterval = GetGridBeatSnap(*Settings.General.DrumrollAutoHitBarDivision);
						auto getHitTime = [&](i32 iHit) { return course->TempoMap.BeatToTime(note.BeatTime + iHit * drummrollBeatInterval) + note.TimeOffset; };
						checkLongNoteHits(note.BeatDuration / drummrollBeatInterval + 1, getHitTime);
					}
				}
				else
				{
					const Time noteTime = course->TempoMap.BeatToTime(note.BeatTime) + note.TimeOffset;
					if (checkNoteSound(noteTime) == 0)
						playNoteSound(noteTime);
				}
			};

			const i32 nLanes = size(context.ChartsCompared);
			i32 iLane = -1;
			for (auto it = cbegin(context.Chart.Courses); it != cend(context.Chart.Courses); ++it) {
				auto* source = it->get();
				const auto route = context.PreviewRoute(source);
				if (!context.IsChartCompared(source, route)) continue;
				auto* course = &context.Preview(*source, route);
				const auto branch = BranchType::Normal;
				++iLane;

				for (const Note& note : course->GetNotes(branch))
					handleNotePlayback(course, branch, note, nLanes, iLane);
			}
		}

		if (metronome.IsEnabled)
		{
			if (nonSmoothCursorLastFrame != metronome.LastProvidedNonSmoothCursorTime)
			{
				metronome.LastPlayedBeatTime = Time::FromSec(F64Min);
				metronome.HasOnPlaybackStartTimeBeenPlayed = false;
			}
			metronome.LastProvidedNonSmoothCursorTime = nonSmoothCursorThisFrame;

			const Beat cursorBeatStart = context.TimeToBeat(nonSmoothCursorThisFrame);
			const Beat cursorBeatEnd = cursorBeatStart + Beat::FromBars(1);
			const Time cursorTimeOnPlaybackStart = context.CursorTimeOnPlaybackStart;
			constexpr f64 startTolerance = 0.01;

			context.ActiveLane().TempoMap.ForEachBeatBar([&](const SortedTempoMap::ForEachBeatBarData& it)
			{
				if (it.Beat >= cursorBeatEnd)
					return ControlFlow::Break;

				const Time beatTime = context.BeatToTime(it.Beat);
				const Time offsetBeatTime = (beatTime - futureOffset);

				// Keep the playback-start click and all beats in the audio scheduling window.
				if (const auto endTime = UniformBarEndTime(context.ActiveLane().TempoMap, it); endTime && *endTime >= beatTime)
				{
					const bool atStart = !metronome.HasOnPlaybackStartTimeBeenPlayed &&
						(beatTime - cursorTimeOnPlaybackStart).Seconds <= startTolerance && (cursorTimeOnPlaybackStart - *endTime).Seconds <= startTolerance;
					if (!atStart && (*endTime - futureOffset < nonSmoothCursorLastFrame || offsetBeatTime >= nonSmoothCursorThisFrame))
						return ControlFlow::Continue;
				}

				// BUG: This is definitely too lenient and easily falsely triggers 1/16th after a bar start
				// HACK: Imperfect solution for making up for the future offset skipping past the first beat(s) if they are too close to the playback start time
				if (!metronome.HasOnPlaybackStartTimeBeenPlayed && ApproxmiatelySame(beatTime.Seconds, cursorTimeOnPlaybackStart.Seconds, startTolerance))
				{
					metronome.HasOnPlaybackStartTimeBeenPlayed = true;
					metronome.LastPlayedBeatTime = beatTime;
					context.SfxVoicePool.PlaySound(it.IsBar ? SoundEffectType::MetronomeBar : SoundEffectType::MetronomeBeat);
					return ControlFlow::Break;
				}

				if (offsetBeatTime >= nonSmoothCursorLastFrame && offsetBeatTime < nonSmoothCursorThisFrame)
				{
					if (metronome.LastPlayedBeatTime != beatTime)
					{
						metronome.LastPlayedBeatTime = beatTime;
						const Time startTime = Min((nonSmoothCursorThisFrame - beatTime), Time::Zero());
						context.SfxVoicePool.PlaySound(it.IsBar ? SoundEffectType::MetronomeBar : SoundEffectType::MetronomeBeat, startTime);
					}
					return ControlFlow::Break;
				}

				return ControlFlow::Fallthrough;
			});
		}
	}

	void ChartTimeline::DrawGui(ChartContext& context, b8 hasGamePreviewFocus)
	{
		ShowBranchRows = !context.ChartSelectedCourse->Branches.empty();
		UpdateInputAtStartOfFrame(context, hasGamePreviewFocus);
		UpdateAllAnimationsAfterUserInput(context);
		if (QuantizeConflictTimeRemaining > 0.0f)
		{
			Gui::SetTooltip("%s", UI_Str("INFO_QUANTIZE_CONFLICT"));
			QuantizeConflictTimeRemaining -= Gui::DeltaTime();
		}

#if PEEPO_DEBUG // DEBUG: Submit empty window first for more natural tab order sorting
		if (Gui::Begin(UI_WindowName("TAB_TIMELINE_DEBUG"))) { DrawTimelineDebugWindowContent(*this, context); } Gui::End();
#endif

		// NOTE: Big enough to fit both the bar-index, bar-time and some padding
		static constexpr f32 contentAndSidebarHeaderHeight = 34.0f;
		const f32 sidebarWidth = GuiScale(CurrentSidebarWidth);
		const f32 sidebarHeight = GuiScale(contentAndSidebarHeaderHeight);

		const f32 scrollbarXHeight = Gui::GetStyle().ScrollbarSize * 3.0f;
		Regions.Window.Rect() = Rect::FromTLSize(Gui::GetCursorScreenPos(), Gui::GetContentRegionAvail());
		const TimelineRowLayout layout(Camera, ShowBranchRows);
		const f32 contentHeight = Max(0.0f, Regions.Window.GetHeight() - sidebarHeight - scrollbarXHeight);
		const f32 maxScroll = layout.MaxScroll(contentHeight);
		const f32 scrollbarYWidth = maxScroll > 0.0f ? Gui::GetStyle().ScrollbarSize : 0.0f;
		Camera.PositionTarget.y = Clamp(Camera.PositionTarget.y, 0.0f, maxScroll);
		Camera.PositionCurrent.y = Clamp(Camera.PositionCurrent.y, 0.0f, maxScroll);
		Camera.PositionCurrentScrollBar.y = Clamp(Camera.PositionCurrentScrollBar.y, 0.0f, maxScroll);

		Regions.SidebarHeader.Rect() = Rect::FromTLSize(Regions.Window.TL, vec2(sidebarWidth, sidebarHeight));
		Regions.Sidebar.Rect() = Rect::FromTLSize(Regions.SidebarHeader.GetBL(), vec2(sidebarWidth, Regions.Window.GetHeight() - sidebarHeight));
		Regions.ContentHeader.Rect() = Rect(Regions.SidebarHeader.GetTR(), vec2(Regions.Window.BR.x, Regions.SidebarHeader.BR.y));
		Regions.Content.Rect() = Rect::FromTLSize(Regions.ContentHeader.GetBL(), vec2(Max(0.0f, Regions.ContentHeader.GetWidth() - scrollbarYWidth), contentHeight));
		Regions.ContentScrollbarY.Rect() = Rect(Regions.Content.GetTR() + vec2(0.0f, Min(layout.PinnedHeight, contentHeight)), Regions.Content.BR + vec2(scrollbarYWidth, 0.0f));
		Regions.ContentScrollbarX.Rect() = Rect::FromTLSize(Regions.Content.GetBL(), vec2(Regions.ContentHeader.GetWidth(), scrollbarXHeight));

		auto timelineRegionBegin = [](const Rect region, cstr name, b8 padding = false)
		{
			if (!padding) Gui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0.0f, 0.0f });

			Gui::SetCursorScreenPos(region.GetTL());
			Gui::BeginChild(name, region.GetSize(), true, ImGuiWindowFlags_NoScrollbar);

			if (!padding) Gui::PopStyleVar(1);
		};

		auto timelineRegionEnd = []()
		{
			Gui::EndChild();
		};

		Regions.Window.IsFocused = Gui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);

		timelineRegionBegin(Regions.Window, "TimelineWindow");
		{
			const ImGuiHoveredFlags hoveredFlags = BoxSelection.IsActive ? ImGuiHoveredFlags_AllowWhenBlockedByActiveItem : ImGuiHoveredFlags_None;

			TimelineRegionDrawers drawers = {};
			const auto makeDrawer = [&](TimelineRegion& region, cstr label, auto&& preupdate)
			{
				return [&, label](auto&& drawRemaining)
				{
					timelineRegionBegin(region, label);
					preupdate();
					region.IsHovered = Gui::IsWindowHovered(hoveredFlags);
					region.IsFocused = Gui::IsWindowFocused();
					drawRemaining(Gui::GetWindowDrawList());
					timelineRegionEnd();
				};
			};

			drawers.DrawTimelineSideBarHeader = makeDrawer(Regions.SidebarHeader, "TimelineSideBarHeader", [] {});
			drawers.DrawTimelineSideBar = makeDrawer(Regions.Sidebar, "TimelineSideBar", [] {});
			drawers.DrawTimelineContentHeader = makeDrawer(Regions.ContentHeader, "TimelineContentHeader", [] {});

			drawers.DrawTimelineContent = makeDrawer(Regions.Content, "TimelineContent", [&]()
			{
				if (Gui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && !Gui::IsWindowFocused())
				{
					if (Gui::IsMouseClicked(ImGuiMouseButton_Middle) || Gui::IsMouseClicked(ImGuiMouseButton_Right))
						Gui::SetWindowFocus();
				}
			});

			drawers.DrawTimelineContentScrollbarX = makeDrawer(Regions.ContentScrollbarX, "TimelineContentScrollbarX", [] {});
			if (scrollbarYWidth > 0.0f)
				drawers.DrawTimelineContentScrollbarY = makeDrawer(Regions.ContentScrollbarY, "TimelineContentScrollbarY", [] {});
			else
				Regions.ContentScrollbarY.IsHovered = Regions.ContentScrollbarY.IsFocused = false;

			DrawAllAtEndOfFrame(context, drawers);
		}
		timelineRegionEnd();
	}

	void ChartTimeline::StartEndRangeSelectionAtCursor(ChartContext& context)
	{
		if (!context.RangeSelection.IsActive || context.RangeSelection.HasEnd)
		{
			context.RangeSelection.Start = context.RangeSelection.End = RoundBeatToCurrentGrid(context.GetCursorBeat());
			context.RangeSelection.HasEnd = false;
			context.RangeSelection.IsActive = true;
			RangeSelectionExpansionAnimationTarget = 0.0f;
		}
		else
		{
			context.RangeSelection.End = RoundBeatToCurrentGrid(context.GetCursorBeat());
			context.RangeSelection.HasEnd = true;
			RangeSelectionExpansionAnimationTarget = 1.0f;
			if (context.RangeSelection.End == context.RangeSelection.Start)
				context.RangeSelection = {};
		}
	}

	void ChartTimeline::PlayNoteSoundAndHitAnimationsAtBeat(ChartContext& context, Beat cursorBeat)
	{
		b8 soundHasBeenPlayed = false;
		for (Note& note : context.ChartSelectedCourse->GetNotes(context.EditableBranch(cursorBeat)))
		{
			if (note.BeatTime == cursorBeat)
			{
				note.ClickAnimationTimeRemaining = note.ClickAnimationTimeDuration = NoteHitAnimationDuration;
				if (!soundHasBeenPlayed) { PlaySoundEffectTypeForNoteType(context, note.Type, context.ActiveLane().GameTypeAt(note.BeatTime)); soundHasBeenPlayed = true; }
			}
		}
	}

	void ChartTimeline::ExecuteClipboardAction(ChartContext& context, ClipboardAction action)
	{
		static constexpr cstr clipboardTextHeader = "// PeepoDrumKit Clipboard";
		static constexpr auto itemsToClipboardText = [](const std::vector<GenericListStructWithType>& inItems, Beat baseBeat) -> std::string
		{
			std::string out; out.reserve(512); out += clipboardTextHeader; out += " v2 beats\n";
			for (const auto& item : inItems)
			{
				const std::string start = (GetBeat(item) - baseBeat).ToString();
				auto append = [&](std::string_view type, const std::string& fields)
				{
					out += type;
					out += " { " + start + ", " + fields + " };\n";
				};
				const auto& data = item.Value.POD;
				using ASCII::ToString;
				switch (item.List)
				{
				case GenericList::TempoChanges: append("Tempo", ToString(data.Tempo.Tempo.BPM)); break;
				case GenericList::SignatureChanges:
					append("TimeSignature", ToString(data.Signature.Signature.Numerator) + ", " + ToString(data.Signature.Signature.Denominator));
					break;
				case GenericList::Notes_Normal:
				case GenericList::Notes_Expert:
				case GenericList::Notes_Master:
					append("Note", data.Note.BeatDuration.ToString() + ", " + std::to_string(static_cast<i32>(data.Note.Type)) +
						", " + ToString(data.Note.BalloonPopCount) + ", " + ToString(data.Note.TimeOffset.ToMS()));
					break;
				case GenericList::ScrollChanges: append("ScrollSpeed", ToString(data.Scroll.ScrollSpeed)); break;
				case GenericList::BarLineChanges: append("BarLine", data.BarLine.IsVisible ? "1" : "0"); break;
				case GenericList::GoGoRanges: append("GoGo", data.GoGo.BeatDuration.ToString()); break;
				case GenericList::Lyrics: append("Lyric", item.Value.NonTrivial.Lyric.Lyric); break;
				case GenericList::GameTypeChanges: append("GameType", std::to_string(EnumToIndex(data.GameType.Type))); break;
				case GenericList::ScrollType: append("ScrollType", std::to_string(static_cast<i32>(data.ScrollType.Method))); break;
				case GenericList::JPOSScroll: append("JPOSScroll", ToString(data.JPOSScroll.Move) + ", " + ToString(data.JPOSScroll.Duration)); break;
				case GenericList::Sudden:
					append("Sudden", ToString(data.Sudden.AppearanceOffset.Seconds) + ", " + ToString(data.Sudden.MovementOffset.Seconds) + ", " + std::to_string(data.Sudden.HideRoll));
					break;
				case GenericList::HiSpeedChanges: append("HiSpeed", ToString(data.HiSpeed.HiSpeed)); break;
				default: assert(false); break;
				}
			}

			if (!out.empty() && out.back() == '\n')
				out.erase(out.end() - 1);

			return out;
		};
		static constexpr auto itemsFromClipboardText = [](std::string_view clipboardText) -> std::vector<GenericListStructWithType>
		{
			std::vector<GenericListStructWithType> out;
			if (!ASCII::StartsWith(clipboardText, clipboardTextHeader))
				return out;

			i32 legacyTicks = 0;
			if (!ASCII::StartsWith(clipboardText, "// PeepoDrumKit Clipboard v2 beats"))
			{
				const auto choice = Shell::ShowMessageBox("Was this copied from the 40,320-tick editor?\nYes = 40,320 per bar\nNo = 20,160 per bar (master)\nCancel = skip paste",
					"Legacy clipboard timing", Shell::MessageBoxButtons::YesNoCancel, Shell::MessageBoxIcon::Question, ApplicationHost::GlobalState.NativeWindowHandle);
				if (choice != Shell::MessageBoxResult::Yes && choice != Shell::MessageBoxResult::No) return out;
				legacyTicks = choice == Shell::MessageBoxResult::Yes ? Beat::LegacyTicksPerBeat : 5040;
			}
			bool valid = true;
			ASCII::ForEachLineInMultiLineString(clipboardText, false, [&](std::string_view line)
			{
				if (line.empty() || ASCII::StartsWith(line, "//"))
					return;

				line = ASCII::TrimSuffix(ASCII::TrimSuffix(line, "\r"), "\n");
				const size_t openIndex = line.find_first_of('{');
				const size_t closeIndex = line.find_last_of('}');
				if (openIndex == std::string_view::npos || closeIndex == std::string_view::npos || closeIndex <= openIndex)
					return;

				const std::string_view itemType = ASCII::Trim(line.substr(0, openIndex));
				const std::string_view itemParam = ASCII::Trim(line.substr(openIndex + sizeof('{'), (closeIndex - openIndex) - sizeof('}')));

				if (itemType == "Lyric")
				{
					auto& newItem = out.emplace_back(); newItem.List = GenericList::Lyrics;
					auto& newItemValue = newItem.Value.NonTrivial.Lyric;

					const size_t commaIndex = itemParam.find_first_of(',');
					if (commaIndex != std::string_view::npos)
					{
						const std::string_view beatSubStr = ASCII::Trim(itemParam.substr(0, commaIndex));
						const std::string_view lyricSubStr = ASCII::Trim(itemParam.substr(commaIndex + sizeof(',')));

						valid &= Beat::TryParse(beatSubStr, newItemValue.BeatTime, legacyTicks);
						newItemValue.Lyric = lyricSubStr;
					}
				}
				else
				{
					Beat start{}, duration{};
					struct { i32 I32; f32 F32; f64 F64; Complex CPX; b8 IsValidI32, IsValidF32, IsValidCPX; } parsedParams[6] = {};
					ASCII::ForEachInCommaSeparatedList(itemParam, [&, paramIndex = 0](std::string_view v) mutable
					{
						if (paramIndex < ArrayCount(parsedParams))
						{
							if (v = ASCII::Trim(v); !v.empty())
							{
								if (paramIndex == 0 || (paramIndex == 1 && (itemType == "Note" || itemType == "GoGo")))
								{
									valid &= Beat::TryParse(v, paramIndex == 0 ? start : duration, legacyTicks);
									++paramIndex;
									return;
								}
								parsedParams[paramIndex].IsValidI32 = ASCII::TryParse(v, parsedParams[paramIndex].I32);
								ASCII::TryParse(v, parsedParams[paramIndex].F64);
								parsedParams[paramIndex].IsValidF32 = ASCII::TryParse(v, parsedParams[paramIndex].F32);
								parsedParams[paramIndex].IsValidCPX = ASCII::TryParse(v, parsedParams[paramIndex].CPX);
							}
						}
						paramIndex++;
					});

					if (itemType == "Tempo")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::TempoChanges;
						auto& newItemValue = newItem.Value.POD.Tempo;
						newItemValue = TempoChange {};
						newItemValue.Beat = start;
						newItemValue.Tempo.BPM = parsedParams[1].F32;
					}
					else if (itemType == "TimeSignature")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::SignatureChanges;
						auto& newItemValue = newItem.Value.POD.Signature;
						newItemValue = TimeSignatureChange {};
						newItemValue.Beat = start;
						newItemValue.Signature.Numerator = parsedParams[1].I32;
						newItemValue.Signature.Denominator = parsedParams[2].I32;
						valid &= IsTimeSignatureSupported(newItemValue.Signature);
					}
					else if (itemType == "Note")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::Notes_Normal;
						auto& newItemValue = newItem.Value.POD.Note;
						newItemValue = Note {};
						newItemValue.BeatTime = start;
						newItemValue.BeatDuration = duration;
						newItemValue.Type = static_cast<NoteType>(parsedParams[2].I32);
						newItemValue.BalloonPopCount = parsedParams[3].I32;
						newItemValue.TimeOffset = Time::FromMS(parsedParams[4].F64);
					}
					else if (itemType == "ScrollSpeed")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::ScrollChanges;
						auto& newItemValue = newItem.Value.POD.Scroll;
						newItemValue = ScrollChange {};
						newItemValue.BeatTime = start;
						newItemValue.ScrollSpeed = parsedParams[1].CPX;
					}
					else if (itemType == "BarLine")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::BarLineChanges;
						auto& newItemValue = newItem.Value.POD.BarLine;
						newItemValue = BarLineChange {};
						newItemValue.BeatTime = start;
						newItemValue.IsVisible = (parsedParams[1].I32 != 0);
					}
					else if (itemType == "GoGo")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::GoGoRanges;
						auto& newItemValue = newItem.Value.POD.GoGo;
						newItemValue = GoGoRange {};
						newItemValue.BeatTime = start;
						newItemValue.BeatDuration = duration;
					}
					else if (itemType == "GameType" && parsedParams[1].IsValidI32 && parsedParams[1].I32 >= 0 && parsedParams[1].I32 < EnumCountI32<TJA::GameType>)
					{
						auto& newItem = out.emplace_back();
						newItem.List = GenericList::GameTypeChanges;
						newItem.Value.POD.GameType = { start, static_cast<TJA::GameType>(parsedParams[1].I32) };
					}
					else if (itemType == "ScrollType")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::ScrollType;
						auto& newItemValue = newItem.Value.POD.ScrollType;
						newItemValue = ScrollType{};
						newItemValue.BeatTime = start;
						newItemValue.Method = static_cast<ScrollMethod>(parsedParams[1].I32);
					}
					else if (itemType == "JPOSScroll")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::JPOSScroll;
						auto& newItemValue = newItem.Value.POD.JPOSScroll;
						newItemValue = JPOSScrollChange{};
						newItemValue.BeatTime = start;
						newItemValue.Move = parsedParams[1].CPX;
						newItemValue.Duration = parsedParams[2].F32;
					}
					else if (itemType == "Sudden")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::Sudden;
						auto& newItemValue = newItem.Value.POD.Sudden;
						newItemValue = SuddenChange{};
						newItemValue.BeatTime = start;
						newItemValue.AppearanceOffset = Time::FromSec(parsedParams[1].F64);
						newItemValue.MovementOffset = Time::FromSec(parsedParams[2].F64);
						newItemValue.HideRoll = parsedParams[3].I32;
					}
					else if (itemType == "HiSpeed")
					{
						auto& newItem = out.emplace_back(); newItem.List = GenericList::HiSpeedChanges;
						auto& newItemValue = newItem.Value.POD.HiSpeed;
						newItemValue = HiSpeedChange{};
						newItemValue.Beat = start;
						newItemValue.HiSpeed = parsedParams[1].CPX;
					}
#if PEEPO_DEBUG
					else { assert(false); }
#endif
				}
			});
			if (!valid) out.clear();
			return out;
		};
		const bool deletingAreas = action == ClipboardAction::Delete && context.ChartSelectedCourse->HasSelectedBranches();
		std::vector<size_t> indices;
		auto copyAllSelectedItems = [&](const ChartCourse& course) -> std::vector<GenericListStructWithType>
		{
			std::vector<GenericListStructWithType> out;
			size_t selectionCount = 0; ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it) { selectionCount++; });
			if (selectionCount > 0)
			{
				out.reserve(selectionCount);
				ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it)
				{
					// RemoveBranches already owns the two alternate note lists in its undo action.
					if (deletingAreas && (it.List == GenericList::Notes_Expert || it.List == GenericList::Notes_Master)) return;
					if (action != ClipboardAction::Copy) indices.push_back(it.Index);
					auto& itemValue = out.emplace_back();
					itemValue.List = it.List;
					TryGetGenericStruct(course, it.List, it.Index, itemValue.Value);
				});
			}
			return out;
		};
		static constexpr auto findBaseBeat = [](const std::vector<GenericListStructWithType>& items)
		{
			Beat minBase = Beat::OpenEnd();
			for (const auto& item : items)
				minBase = Min(GetBeat(item), minBase);
			return !minBase.IsOpenEnd() ? minBase : Beat::Zero();
		};

		ChartCourse& course = *context.ChartSelectedCourse;
		switch (action)
		{
		case ClipboardAction::Cut:
		{
			if (auto selectedItems = copyAllSelectedItems(course); !selectedItems.empty())
			{
				size_t selectedNoteIndex = 0;
				for (const auto& item : selectedItems)
				{
					if (IsNotesList(item.List))
					{
						TempDeletedNoteAnimationsBuffer.push_back(
							DeletedNoteAnimation { item.Value.POD.Note, NoteRoute(item.List), ConvertRange(0.0f, static_cast<f32>(selectedItems.size()), 0.0f, -0.08f, static_cast<f32>(selectedNoteIndex)) });
						selectedNoteIndex++;
					}
				}

				Gui::SetClipboardText(itemsToClipboardText(selectedItems, findBaseBeat(selectedItems)).c_str());
				context.Undo.Execute<Commands::ClipboardEdit>(&course, action, std::move(selectedItems), std::move(indices));
			}
		} break;
		case ClipboardAction::Copy:
		{
			if (auto selectedItems = copyAllSelectedItems(course); !selectedItems.empty())
			{
				// TODO: Maybe also animate original notes being copied (?)
				Gui::SetClipboardText(itemsToClipboardText(selectedItems, findBaseBeat(selectedItems)).c_str());
			}
		} break;
		case ClipboardAction::Paste:
		{
			std::vector<GenericListStructWithType> clipboardItems = itemsFromClipboardText(Gui::GetClipboardTextView());
			if (!clipboardItems.empty())
			{
				const Beat baseBeat = FloorBeatToCurrentGrid(context.GetCursorBeat()) - findBaseBeat(clipboardItems);
				for (auto& item : clipboardItems)
				{
					SetBeat(GetBeat(item) + baseBeat, item);
					if (IsNotesList(item.List)) item.List = NoteListForRoute(context.EditableBranch(GetBeat(item)));
				}

				// Preserve the text order of commands at the same beat. Each accepted
				// insertion shifts later positions in the same row by one.
				std::stable_sort(clipboardItems.begin(), clipboardItems.end(), [](const auto& a, const auto& b)
				{
					return a.List != b.List ? a.List < b.List : GetBeat(a) < GetBeat(b);
				});
				GenericList previousList = GenericList::Count;
				Beat previousStart{}, previousEnd{};
				size_t inserted = 0;
				std::vector<GenericListStructWithType> localItems;
				indices.reserve(clipboardItems.size());
				erase_remove_if(clipboardItems, [&](const GenericListStructWithType& item)
				{
					const Beat start = GetBeat(item), end = start + GetBeatDuration(item);
					if (IsNotesList(item.List) && !course.CanPlaceNote(NoteRoute(item.List), start, end)) return true;
					if (!IsNotesList(item.List) && course.BranchAt(start))
					{
						localItems.push_back(item);
						return true;
					}
					const bool strict = ListIsStartAfterLastEndRequired(item.List);
					if (start < Beat::Zero() || start.IsOpenEnd() || end < start)
						return true;
					if (previousList != item.List)
						inserted = 0;
					else if (ListHasDurations(item.List) && !CheckNoOverlappingBeat(previousStart, previousEnd, start, end, strict, true, true))
						return true;

					return ApplySingleGenericList(item.List, [&](const auto& list)
					{
						if (list.TryFindOverlappingBeatUntrusted(start, end, strict, true, true))
							return true;
						indices.push_back(LinearlySearchForInsertionIndex(list, start) + inserted++);
						previousList = item.List;
						previousStart = start;
						previousEnd = end;
						return false;
					}, true, course);
				});

				std::unique_ptr<Undo::Command> paste;
				if (!clipboardItems.empty())
				{
					SetNotesWaveAnimationTimes(clipboardItems, +1);

					b8 isFirstNote = true;
					for (const auto& item : clipboardItems)
						if (isFirstNote && IsNotesList(item.List)) { PlaySoundEffectTypeForNoteType(context, item.Value.POD.Note.Type, context.ActiveLane().GameTypeAt(item.Value.POD.Note.BeatTime)); isFirstNote = false; }

					paste = std::make_unique<Commands::ClipboardEdit>(&course, action, std::move(clipboardItems), std::move(indices));
				}
				context.InsertBranchEvents(localItems, std::move(paste));
			}
		} break;
		case ClipboardAction::Delete:
		{
			std::unique_ptr<Undo::Command> remove;
			if (auto selectedItems = copyAllSelectedItems(course); !selectedItems.empty())
			{
				for (const auto& item : selectedItems)
				{
					if (IsNotesList(item.List))
						TempDeletedNoteAnimationsBuffer.push_back(DeletedNoteAnimation { item.Value.POD.Note, NoteRoute(item.List), 0.0f });
				}

				remove = std::make_unique<Commands::ClipboardEdit>(&course, action, std::move(selectedItems), std::move(indices));
			}
			if (deletingAreas) context.RemoveBranches(SIZE_MAX, std::move(remove));
			else if (remove) context.Undo.TryMergeOrExecute(std::move(remove));
		} break;
		default: { assert(false); } break;
		}
	}

	void ChartTimeline::ExecuteSelectionAction(ChartContext& context, SelectionAction action, const SelectionActionParam& param)
	{
		ChartCourse& course = *context.ChartSelectedCourse;
		for (auto& area : course.Branches)
		{
			if (area.Start == area.End && action != SelectionAction::UnselectAll) continue;
			switch (action)
			{
			case SelectionAction::SelectAll: area.IsSelected = true; break;
			case SelectionAction::UnselectAll: area.IsSelected = false; break;
			case SelectionAction::InvertAll: area.IsSelected = !area.IsSelected; break;
			case SelectionAction::SelectToEnd: if (area.Start >= context.GetCursorBeat()) area.IsSelected = true; break;
			case SelectionAction::SelectAllWithinRangeSelection:
				if (context.RangeSelection.IsActiveAndHasEnd() && area.Start < context.RangeSelection.GetMax() && area.End > context.RangeSelection.GetMin())
					area.IsSelected = true;
				break;
			default: break;
			}
		}
		switch (action)
		{
		default: { assert(false); } break;
		case SelectionAction::SelectAll: { ForEachChartItem(course, [&](const ForEachChartItemData& it) { SetIsSelected(true, it, course); }); } break;
		case SelectionAction::UnselectAll: { ForEachChartItem(course, [&](const ForEachChartItemData& it) { SetIsSelected(false, it, course); }); } break;
		case SelectionAction::InvertAll: { ForEachChartItem(course, [&](const ForEachChartItemData& it) { SetIsSelected(!GetIsSelected(it, course), it, course); }); } break;
		case SelectionAction::SelectToEnd:
			ForEachChartItem(course, [&](const ForEachChartItemData& it)
			{
				if (GetBeat(it, course) >= context.GetCursorBeat())
					SetIsSelected(true, it, course);
			});
			break;
		case SelectionAction::SelectAllWithinRangeSelection:
		{
			if (context.RangeSelection.IsActiveAndHasEnd())
			{
				const Beat rangeSelectionMin = context.RangeSelection.GetMin();
				const Beat rangeSelectionMax = context.RangeSelection.GetMax();
				ForEachChartItem(course, [&](const ForEachChartItemData& it)
				{
					const Beat itStart = GetBeat(it, course);
					const Beat itEnd = itStart + GetBeatDuration(it, course);
					if ((itStart <= rangeSelectionMax) && (itEnd >= rangeSelectionMin))
						SetIsSelected(true, it, course);
				});
			}
		} break;
		case SelectionAction::PerRowShiftSelected:
		{
			struct ItemProxy
			{
				ChartCourse& Course; GenericList List; i32 Index;
				inline b8 Exists() const { return (Index >= 0); }
				constexpr b8 IsSelected() const { return GetOrEmpty<GenericMember::B8_IsSelected>(Course, List, Index); }
				constexpr void IsSelected(b8 isSelected) { TrySet<GenericMember::B8_IsSelected>(Course, List, Index, isSelected); }
				inline static ItemProxy At(ChartCourse& course, GenericList list, i32 listCount, i32 i) { return ItemProxy { course, list, (i >= 0) && (i < listCount) ? i : -1 }; }
			};

			for (GenericList list = {}; list < GenericList::Count; IncrementEnum(list))
			{
				const i32 listCount = static_cast<i32>(GetGenericListCount(course, list));
				if (param.ShiftDelta > 0)
				{
					for (i32 i = listCount - 1; i >= 0; i--)
					{
						ItemProxy thisIt = ItemProxy::At(course, list, listCount, i);
						ItemProxy nextIt = ItemProxy::At(course, list, listCount, i + 1);
						if (nextIt.Exists() && thisIt.IsSelected())
							nextIt.IsSelected(true);
						thisIt.IsSelected(false);
					}
				}
				else if (param.ShiftDelta < 0)
				{
					for (i32 i = 0; i < listCount; i++)
					{
						ItemProxy thisIt = ItemProxy::At(course, list, listCount, i);
						ItemProxy prevIt = ItemProxy::At(course, list, listCount, i - 1);
						if (prevIt.Exists() && thisIt.IsSelected())
							prevIt.IsSelected(true);
						thisIt.IsSelected(false);
					}
				}
			}
		} break;
		case SelectionAction::PerRowSelectPattern:
		{
			if (param.Pattern == nullptr || param.Pattern[0] == '\0')
				break;

			const std::string_view pattern = param.Pattern;
			for (GenericList list = {}; list < GenericList::Count; IncrementEnum(list))
			{
				for (size_t i = 0, patternIndex = 0; i < GetGenericListCount(course, list); i++)
				{
					if (const ForEachChartItemData it = { list, i }; GetIsSelected(it, course))
					{
						if (pattern[patternIndex] != 'x')
							SetIsSelected(false, it, course);
						if (++patternIndex >= pattern.size())
							patternIndex = 0;
					}
				}
			}
		} break;
		}
	}

	struct ScaleChartItemRatios {
		b8 byTempo, keepTimePos, keepItemDur, keepEventValue, quantizeItem;
		std::array<i32, 2> ratioBeat;
		std::array<i32, 2> ratioBeatAbs;
		b8 reverseBeat;
	};
	static ScaleChartItemRatios GetScaleChartItemRatios(const TransformActionParam& param)
	{
		b8 byTempo = *Settings.General.TransformScale_ByTempo;
		b8 keepTimePos = *Settings.General.TransformScale_KeepTimePosition;
		b8 keepItemDur = *Settings.General.TransformScale_KeepItemDuration;
		b8 keepEventValue = *Settings.General.TransformScale_KeepEventValue;
		b8 quantizeItem = *Settings.General.TransformScale_QuantizeToGrid;
		std::array ratioBeat = { param.TimeRatio[0], param.TimeRatio[1] };
		if (byTempo) {
			if (keepTimePos) // scale tempo, adjust beat to compensate
				std::swap(ratioBeat[0], ratioBeat[1]);
			else // just scale tempo
				ratioBeat[0] = ratioBeat[1] = 1;
		}
		std::array ratioBeatAbs = { abs(ratioBeat[0]), abs(ratioBeat[1]) };
		if (byTempo || keepTimePos)
			ratioBeat = ratioBeatAbs; // reverse scroll instead
		b8 reverseBeat = !(byTempo || keepTimePos) && Sign(ratioBeat[0]) * Sign(ratioBeat[1]) < 0;
		return { byTempo, keepTimePos, keepItemDur, keepEventValue, quantizeItem, ratioBeat, ratioBeatAbs, reverseBeat };
	}

	template <typename ArrP>
	static b8 ScaleChartItemValues(GenericListStructWithType& item, const ArrP& ratioParam, const ScaleChartItemRatios& r)
	{
		static_assert(std::size(decltype(ratioParam){}) == 2 && std::size(decltype(r.ratioBeat){}) == 2);

		if (ratioParam[0] == ratioParam[1])
			return false; // no change

		b8 changed = false;
		if (Time v; !r.keepTimePos && TryGet<GenericMember::Time_Offset>(item, v) && v != Time::Zero()) {
			TrySet<GenericMember::Time_Offset>(item, v * ratioParam[0] / ratioParam[1]);
			changed = true;
		}
		for (auto member : { GenericMember::Time_AppearanceOffset, GenericMember::Time_MovementOffset }) {
			if (Time v; !r.keepTimePos && !r.keepEventValue && TryGet(item, member, v) && v != Time::Zero() && std::isfinite(v.Seconds)) {
				TrySet(item, member, v * std::abs(static_cast<f64>(ratioParam[0]) / ratioParam[1]));
				changed = true;
			}
		}
		if (Tempo v; TryGet<GenericMember::Tempo_V>(item, v)) {
			changed = true;
			if (r.byTempo) // scale beat interval (60/BPM)
				v.BPM = v.BPM * ratioParam[1] / ratioParam[0];
			else if (r.keepTimePos) // scale beat, adjust beat interval (60/BPM) to compensate
				v.BPM = v.BPM * ratioParam[0] / ratioParam[1];
			else
				changed = false;
			TrySet<GenericMember::Tempo_V>(item, v);
		}
		if (TimeSignature v; !r.keepEventValue && TryGet<GenericMember::TimeSignature_V>(item, v)) {
			if (std::abs(r.ratioBeat[0]) != std::abs(r.ratioBeat[1])) {
				const auto denomOrig = v.Denominator;
				v = SignatureFromDuration(v.GetDurationPerBar() * std::abs(r.ratioBeat[0]) / std::abs(r.ratioBeat[1]));
				v.Simplify(denomOrig); // use original denominator if possible
				changed = true;
			}
			if ((r.byTempo || r.keepTimePos) && Sign(ratioParam[0]) * Sign(ratioParam[1]) < 0) { // flip sign when BPM does
				v.Numerator *= -1;
				changed = true;
			}
			TrySet<GenericMember::TimeSignature_V>(item, v);
		}
		return changed;
	}

	template <typename ArrP>
	static auto FragmentChartItem(const GenericListStructWithType& item, Beat beatDuration, Beat beatSplit, const ArrP& ratioParam, const ScaleChartItemRatios& r)
	{
		std::vector<std::tuple<GenericListStructWithType, Beat, b8>> res = {}; // {itemSplit, beatDurationSplit, isSplitPoint}
		Beat beatHead = GetBeat(item), beatEnd = beatHead + beatDuration;
		Beat beatMin = std::min(beatHead, beatEnd), beatMax = std::max(beatHead, beatEnd);
		if (!(beatSplit > beatMin && beatSplit < beatMax))
			return res;

		if (TimeSignature v; !r.keepEventValue && TryGet<GenericMember::TimeSignature_V>(item, v)) {

			if (r.reverseBeat || std::abs(r.ratioBeat[0]) != std::abs(r.ratioBeat[1]) // scaled
				|| ((r.byTempo || r.keepTimePos) && Sign(ratioParam[0]) * Sign(ratioParam[1]) < 0) // flip sign when BPM does
				) {
				Beat beatPerBar = abs(v.GetDurationPerBar());
				Beat beatEffectPre = (beatPerBar == Beat::Zero()) ? beatMin : beatMin + FloorBeatToGrid(beatSplit - beatMin, beatPerBar);

				// /|| - - - - //| - - - - /| - - - - /|| -> process as usual; no fragmenting
				if (beatEffectPre != beatSplit) {
					// /|| - - - - /| - - -//- /| - - - - /||, ||: time sig change, |: measure border, -: beat, //: split, /: wanted measure border
					res.emplace_back(item, Beat::Zero(), false);
					if (beatEffectPre != beatMin) {
						// -> /|| - - - - /|| - - -//- /| - - - - /||
						res.emplace_back(item, Beat::Zero(), false);
						SetBeat(beatEffectPre, get<0>(res.back()));
					}
					// -> /|| - - - - /|| - - -//| - / - - | - - /(||), (||): mid-measure time sig change (unspecified behavior on defined measure)
					TimeSignature vPre = SignatureFromDuration(beatSplit - beatEffectPre, Sign(v));
					vPre.Simplify(v.Denominator);
					TrySet<GenericMember::TimeSignature_V>(get<0>(res.back()), vPre);
					// -> /|| - - - - /|| - - -//|| - / - - - | - /(||)
					res.emplace_back(item, Beat::Zero(), true);
					SetBeat(beatSplit, get<0>(res.back()));
					// -> /|| - - - - /|| - - -//|| - /| - | - | - | - /||
					TimeSignature vPost = SignatureFromDuration(beatEffectPre + beatPerBar - beatSplit, Sign(v));
					vPost.Simplify(v.Denominator);
					TrySet<GenericMember::TimeSignature_V>(get<0>(res.back()), vPost);
					if (Beat beatEffectPost = beatEffectPre + beatPerBar; beatEffectPost < beatMax) {
						// -> /|| - - - - /|| - - -//|| - /|| - - - - /||, done
						res.emplace_back(item, Beat::Zero(), false);
						SetBeat(beatEffectPost, get<0>(res.back()));
					}

					// calculate duration
					for (size_t i = 1; i < std::size(res); ++i) {
						auto& [itemPrev, beatDurationPrev, _] = res[i - 1];
						beatDurationPrev = GetBeat(get<0>(res[i])) - GetBeat(itemPrev);
					}
					auto& [itemLast, beatDurationLast, _] = res.back();
					beatDurationLast = beatMax - GetBeat(itemLast);
				}
			}
		}
		return res;
	}

	template <typename ArrB, typename ArrP, std::enable_if_t<expect_type_v<decltype(std::declval<ArrB>()[0]), Beat>, b8> = true>
	static auto FragmentChartItem(const GenericListStructWithType& item, Beat beatDuration, ArrB&& beatSplits, const ArrP& ratioParam, const ScaleChartItemRatios& r)
	{
		b8 fragmented = false;
		std::vector res = { std::tuple{ item, beatDuration, false } }; // {itemSplit, beatDurationSplit, isSplitPoint}
		for (Beat beatSplit : beatSplits) {
			decltype(res) fragmentsI = {};
			for (auto& fragJ : res) {
				auto& [itemJ, beatDurationJ, isSplitPointJ] = fragJ;
				auto fragmentsJ = FragmentChartItem(itemJ, beatDurationJ, beatSplit, ratioParam, r);
				if (fragmentsJ.empty()) {
					fragmentsI.push_back(std::move(fragJ));
				} else {
					auto& isSplitPointJ0 = get<2>(fragmentsJ[0]);
					isSplitPointJ0 |= isSplitPointJ;
					std::move(begin(fragmentsJ), end(fragmentsJ), std::back_insert_iterator(fragmentsI));
					fragmented = true;
				}
			}
			res = std::move(fragmentsI);
		}
		return fragmented ? res : (res = {});
	}

	static auto MergeChartItem(const GenericListStructWithType& itemX, Beat beatDurationX, const GenericListStructWithType& itemY, Beat beatDurationY, b8 keepTimeSignature)
	{
		assert(GetBeat(itemX) <= GetBeat(itemY) && "unhandled item order");

		std::vector<GenericListStructWithType> res = {};
		if (itemX.List != itemY.List)
			return res;
		if ((beatDurationX > Beat::Zero()) != (beatDurationY > Beat::Zero())) // cannot determine head
			return res;

		Beat beatHeadX = GetBeat(itemX), beatEndX = beatHeadX + beatDurationX;
		Beat beatMinX = std::min(beatHeadX, beatEndX), beatMaxX = std::max(beatHeadX, beatEndX);
		Beat beatHeadY = GetBeat(itemY), beatEndY = beatHeadY + beatDurationY;
		Beat beatMinY = std::min(beatHeadY, beatEndY), beatMaxY = std::max(beatHeadY, beatEndY);
		if (beatMaxX != beatMinY)
			return res;
		Beat beatMid = beatMaxX;

		if (TimeSignature vX, vY; !keepTimeSignature && TryGet<GenericMember::TimeSignature_V>(itemX, vX) && TryGet<GenericMember::TimeSignature_V>(itemY, vY)) {
			if (Sign(vX) * Sign(vY) >= 0) { // only zero or same-direction time sigs are mergeable
				Beat beatPerBarX = abs(vX.GetDurationPerBar()), beatPerBarY = abs(vY.GetDurationPerBar());
				Beat beatEffectPre = (beatPerBarX == Beat::Zero()) ? beatMinX : beatMinX + FloorBeatToGrid(beatMid - beatMinX, beatPerBarX);
				TimeSignature vPre = vX;

				// /|| - - - - /| - - -//|| - - /| - - /||, ||: time sig change, |: measure border, -: beat, //: merge, /: wanted measure border
				res.push_back(itemX);
				if (beatEffectPre == beatMid) // split before merge, not at merge
					beatEffectPre -= beatPerBarX;
				if (beatEffectPre > beatMinX && beatEffectPre != beatMid) {
					// -> /|| - - - - /|| - - -//(||) - | - / - | - /(||), (||): mid-measure time sig change (unspecified behavior on defined measure)
					res.push_back(itemX);
					SetBeat(beatEffectPre, res.back());
				}
				if (beatEffectPre != beatMinX) {
					vPre = SignatureFromDuration(beatMid - std::max(beatMinX, beatEffectPre), Sign(vX));
					vPre.Simplify(vX.Denominator);
				}
				// -> /|| - - - - /|| - - -//- - /| - - /(||)
				TimeSignature vMerged = SignatureFromDuration(vPre.GetDurationPerBar() + vY.GetDurationPerBar()).GetSimplified(vX.Denominator);
				TrySet<GenericMember::TimeSignature_V>(res.back(), vMerged);
				if (vMerged == vX && std::size(res) > 1)
					res.pop_back();
				if (Beat beatEffectPost = beatMid + beatPerBarY; beatEffectPost < beatMaxY) {
					// -> /|| - - - - /|| - - -//- - /|| - - /||, done
					res.push_back(itemY);
					SetBeat(beatEffectPost, res.back());
				}
			}
		}
		return res;
	}

	template <typename ArrB, typename ArrP, typename Func>
	static auto RefragmentChartItem(const GenericListStructWithType& item, const Beat origBeatDuration, ArrB&& beatSplits, const ArrP& ratioParam, const ScaleChartItemRatios& r, Func&& mapFragment)
	{
		std::vector<GenericListStructWithType> res = {};
		std::vector<i8> mergeWays = {};
		auto fragments = FragmentChartItem(item, origBeatDuration, beatSplits, ratioParam, r);
		b8 needSplitByMap = fragments.empty();
		if (needSplitByMap)
			fragments = { std::tuple{ item, origBeatDuration, false } };

		for (size_t i = 0; i < std::size(fragments); ++i) {
			auto& [itemI, beatDurationI, isSplitPointI] = fragments[i];
			const auto [hasPast, hasPresent, hasFuture] = mapFragment(itemI, beatDurationI, needSplitByMap, res);
			if (!needSplitByMap) {
				i32 nFragments = (static_cast<i32>(hasPast) + hasPresent + hasFuture);
				assert(nFragments <= 1 && "Fragment failed. Expected exactly 1 or no items to be inserted per fragment");
				if (nFragments > 0)
					mergeWays.push_back(!isSplitPointI ? 0 : (r.reverseBeat && hasPresent) ? 1 : -1);
			}
		}

		if (needSplitByMap)
			return res;

		// index of merged items in beat order
		std::vector<i8> orderToIdxItems (size(mergeWays));
		std::iota(begin(orderToIdxItems), end(orderToIdxItems), 0);
		std::sort(begin(orderToIdxItems), end(orderToIdxItems), [&](size_t i, size_t j)
		{
			return GetBeat(res[i]) < GetBeat(res[j]);
		});
		{ // rearrange added items in beat order
			decltype(res) itemToAddOrdered = {};
			itemToAddOrdered.reserve(size(res));
			for (auto idx : orderToIdxItems)
				itemToAddOrdered.push_back(std::move(res[idx]));
			res = std::move(itemToAddOrdered);
		}

		for (size_t i = size(res); i-- > 0;) { // merge from back to allow removing and inserting
			const auto mergeWay = mergeWays[orderToIdxItems[i]];
			if (mergeWay == 0)
				continue;
			auto ordI = i, ordJ = i + Sign(mergeWay);
			if (!(ordJ >= 0 && ordJ < size(mergeWays))) // only merge between fragments
				continue;
			if (ordI > ordJ)
				std::swap(ordI, ordJ);
			const auto& itemI = res[ordI], & itemJ = res[ordJ];
			const auto idxI = orderToIdxItems[ordI], idxJ = orderToIdxItems[ordJ];
			const auto& fragI = fragments[idxI], & fragJ = fragments[idxJ];
			auto mergedItems = MergeChartItem(itemI, get<1>(fragI), itemJ, get<1>(fragJ), r.keepEventValue);
			if (!mergedItems.empty()) {
				if (mergeWays[idxI] > 0)
					mergeWays[idxI] = 0; // already merged
				res.erase(begin(res) + ordI, begin(res) + ordJ + 1);
				std::move(std::begin(mergedItems), std::end(mergedItems), std::insert_iterator(res, begin(res) + ordI));
			}
		}

		return res;
	}

	// Check the final positions before the undo command can merge duplicate beats or replace an existing item.
	static b8 HasQuantizeConflict(const ChartCourse& course, const std::vector<GenericListStructWithType>& removed,
		const std::vector<GenericListStructWithType>& added)
	{
		struct Row
		{
			std::set<Beat> Removed;
			std::map<Beat, Beat> Destinations;

			b8 Overlaps(GenericList list, Beat start, Beat end) const
			{
				// Undo keys events by start beat. Include zero-length events at
				// another event's head even on rows whose intervals may touch.
				const auto separated = GetCheckNoOverlappingBeat(ListIsStartAfterLastEndRequired(list), true, true);
				const auto next = Destinations.lower_bound(start);
				if (next != Destinations.end() && !separated(start, end, next->first, next->second))
					return true;
				if (next == Destinations.begin())
					return false;
				const auto& [previousStart, previousEnd] = *std::prev(next);
				return !separated(previousStart, previousEnd, start, end);
			}
		};

		Row rows[EnumCount<GenericList>];
		for (const auto& item : removed)
			rows[EnumToIndex(item.List)].Removed.insert(GetBeat(item));

		// Proposed destinations must be disjoint even when both items are selected.
		for (const auto& item : added)
		{
			auto& row = rows[EnumToIndex(item.List)];
			const Beat start = GetBeat(item);
			if (start < Beat::Zero() || start.IsOpenEnd())
				return true;
			if (item.List == GenericList::SignatureChanges && !IsTimeSignatureSupported(item.Value.POD.Signature.Signature)) return true;
			const Beat end = start + GetBeatDuration(item);
			if ((item.List == GenericList::GoGoRanges || (IsNotesList(item.List) && IsLongNote(item.Value.POD.Note.Type))) && end <= start) return true;
			if (IsNotesList(item.List) && !course.CanPlaceNote(NoteRoute(item.List), start, end)) return true;
			if (row.Overlaps(item.List, start, end))
				return true;
			row.Destinations.emplace(start, end);
		}

		// Ignore the original positions being vacated, including items moved by a range transform.
		b8 conflict = false;
		ApplyForEachGenericList([&](GenericList list, const auto& items)
		{
			const auto& row = rows[EnumToIndex(list)];
			if (conflict || (row.Destinations.empty() && row.Removed.empty()))
				return;
			for (size_t i = 0; i < items.size(); ++i)
			{
				const Beat start = GetBeat(items[i]);
				if (row.Removed.count(start))
				{
					// Imported commands can share a start. RemoveAtBeat and
					// InsertOrUpdate cannot round-trip that group through undo.
					if (i + 1 < items.size() && GetBeat(items[i + 1]) == start)
					{
						conflict = true;
						return;
					}
					continue;
				}
				if (row.Overlaps(list, start, start + GetBeatDuration(items[i])))
				{
					conflict = true;
					break;
				}
			}
		}, course);
		return conflict;
	}

	void ChartTimeline::ExecuteTransformAction(ChartContext& context, TransformAction action, const TransformActionParam& param)
	{
		// Shortcuts and custom ratios can invoke the action without going through the menu.
		if ((action == TransformAction::ScaleItemTime || action == TransformAction::ScaleRangeTime) &&
			!TransformActionParam::CanScaleTime(param.TimeRatio[0], param.TimeRatio[1]))
			return;

		ChartCourse& course = *context.ChartSelectedCourse;
		auto canApplyTransform = [&](const auto& removed, const auto& added)
		{
			if (HasQuantizeConflict(course, removed, added))
			{
				QuantizeConflictTimeRemaining = 2.5f;
				return false;
			}
			QuantizeConflictTimeRemaining = 0.0f;
			for (const auto& it : added) if (IsNotesList(it.List)) { PlaySoundEffectTypeForNoteType(context, it.Value.POD.Note.Type, context.ActiveLane().GameTypeAt(it.Value.POD.Note.BeatTime)); break; }
			return true;
		};
		switch (action)
		{
		default: { assert(false); } break;
		case TransformAction::FlipNoteType:
		{
			for (BranchType branch = {}; branch < BranchType::Count; IncrementEnum(branch))
			{
				size_t selectedNoteCount = 0;
				SortedNotesList& notes = context.ChartSelectedCourse->GetNotes(branch);
				for (const Note& note : notes) { if (note.IsSelected && IsNoteFlippable(note.Type)) selectedNoteCount++; }
				if (selectedNoteCount <= 0)
					continue;

				std::vector<Commands::ChangeMultipleNoteTypes::Data> noteTypesToChange;
				noteTypesToChange.reserve(selectedNoteCount);

				for (Note& note : notes)
				{
					if (note.IsSelected && IsNoteFlippable(note.Type))
					{
						auto& data = noteTypesToChange.emplace_back();
						data.Index = ArrayItToIndex(&note, &notes[0]);
						data.NewValue = FlipNote(note.Type);
						note.ClickAnimationTimeRemaining = note.ClickAnimationTimeDuration = NoteHitAnimationDuration;
					}
				}

				PlaySoundEffectTypeForNoteType(context, noteTypesToChange[0].NewValue, context.ActiveLane().GameTypeAt(notes[noteTypesToChange[0].Index].BeatTime));
				context.Undo.Execute<Commands::ChangeMultipleNoteTypes_FlipTypes>(&course, &notes, std::move(noteTypesToChange));
				context.Undo.DisallowMergeForLastCommand();
			}
		} break;
		case TransformAction::ToggleNoteSize:
		{
			for (BranchType branch = {}; branch < BranchType::Count; IncrementEnum(branch))
			{
				size_t selectedNoteCount = 0;
				SortedNotesList& notes = context.ChartSelectedCourse->GetNotes(branch);
				for (const Note& note : notes) { if (note.IsSelected && context.ActiveLane().GameTypeAt(note.BeatTime) == TJA::GameType::Taiko) selectedNoteCount++; }
				if (selectedNoteCount <= 0)
					continue;

				std::vector<Commands::ChangeMultipleNoteTypes::Data> noteTypesToChange;
				noteTypesToChange.reserve(selectedNoteCount);

				for (Note& note : notes)
				{
					if (note.IsSelected && context.ActiveLane().GameTypeAt(note.BeatTime) == TJA::GameType::Taiko)
					{
						auto& data = noteTypesToChange.emplace_back();
						data.Index = ArrayItToIndex(&note, &notes[0]);
						data.NewValue = ToggleNoteSize(note.Type);
						note.ClickAnimationTimeRemaining = note.ClickAnimationTimeDuration = NoteHitAnimationDuration;
					}
				}

				PlaySoundEffectTypeForNoteType(context, noteTypesToChange[0].NewValue, context.ActiveLane().GameTypeAt(notes[noteTypesToChange[0].Index].BeatTime));
				context.Undo.Execute<Commands::ChangeMultipleNoteTypes_ToggleSizes>(&course, &notes, std::move(noteTypesToChange));
				context.Undo.DisallowMergeForLastCommand();
			}
		} break;
		case TransformAction::ScaleItemTime:
		{
			if (param.TimeRatio[0] == param.TimeRatio[1] && !*Settings.General.TransformScale_QuantizeToGrid)
				break;
			size_t selectedItemCount = 0; ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it) { selectedItemCount++; });
			if (selectedItemCount <= 0)
				return;

			auto r = GetScaleChartItemRatios(param);
			static constexpr auto scale = [](const auto& now, const auto& first, const auto& ratio) { return (((now - first) / ratio[1]) * ratio[0]) + first; };

			b8 isFirst = true; Beat firstBeat = {}, minBeatBefore = {}, minBeatAfter = {};
			std::vector<GenericListStructWithType> itemsToRemove; itemsToRemove.reserve(selectedItemCount);
			std::vector<GenericListStructWithType> itemsToAdd; itemsToAdd.reserve(selectedItemCount);
			std::vector<size_t> idxItemsToAlignToStart; // move last selected item to start for reversing end-unbounded items
			ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it)
			{
				const Beat origBeat = GetBeat(it, course);
				const Beat roundedOrigBeat = r.quantizeItem ? RoundBeatToCurrentGrid(origBeat) : origBeat; // only for determining the before range
				if (isFirst) { minBeatAfter = minBeatBefore = roundedOrigBeat; firstBeat = origBeat; isFirst = false; }
				else if (roundedOrigBeat < minBeatBefore) // Happens because ForEachSelectedChartItem is not in ascending order across rows
					minBeatBefore = roundedOrigBeat;

				auto& itemToRemove = itemsToRemove.emplace_back();
				itemToRemove.List = it.List;
				TryGetGenericStruct(course, it.List, it.Index, itemToRemove.Value);

				itemsToAdd.push_back(itemToRemove);
				auto& itemToAdd = itemsToAdd.back();
				Beat nowBeat = scale(origBeat, firstBeat, r.ratioBeat);
				if (r.quantizeItem)
					nowBeat = RoundBeatToCurrentGrid(nowBeat);
				SetBeat(nowBeat, itemToAdd);

				Beat origBeatDuration = GetBeatDuration(itemToAdd);
				if (r.reverseBeat && !ListIsItemEndBounded(it.List)) { // use the next item as the end for reversing end-unbounded items
					Beat origBeatLastEffect = GetLastEffectBeat(course, it.List, it.Index);
					if (origBeatLastEffect > origBeat) {
						origBeatDuration = origBeatLastEffect - origBeat;
						if (!idxItemsToAlignToStart.empty() && itemsToAdd[idxItemsToAlignToStart.back()].List == it.List)
							idxItemsToAlignToStart.back() = itemsToAdd.size() - 1;
						else
							idxItemsToAlignToStart.push_back(itemsToAdd.size() - 1);
					}
					if (nowBeat < minBeatAfter) // only consider item head for realigning region
						minBeatAfter = nowBeat;
				}

				if (origBeatDuration > Beat::Zero()) {
					if (!r.keepItemDur || !ListIsItemEndBounded(it.List)) {
						Beat nowBeatDuration = scale(origBeatDuration, Beat::Zero(), r.ratioBeatAbs);
						if (r.quantizeItem)
							nowBeatDuration = RoundBeatToCurrentGrid(nowBeat + nowBeatDuration) - nowBeat;
						SetBeatDuration(nowBeatDuration, itemToAdd);
						if (r.reverseBeat)
							SetBeat(nowBeat -= nowBeatDuration, itemToAdd);
					}
				}
				if (const auto [hasTimeDuration, origTimeDuration] = GetTimeDuration(itemToAdd); hasTimeDuration) {
					if (!(r.keepItemDur || r.keepTimePos)) {
						Beat nowBeatHead = nowBeat;
						Time timeDuration = scale(origTimeDuration, Time::Zero(), r.ratioBeatAbs);
						if (r.reverseBeat) {
							const Beat origEndBeat = context.TimeToBeat(context.BeatToTime(origBeat) + origTimeDuration, true); // in original timing
							nowBeatHead = scale(origEndBeat, firstBeat, param.TimeRatio);
							if (r.quantizeItem)
								nowBeatHead = RoundBeatToCurrentGrid(nowBeatHead);
							SetBeat(nowBeatHead, itemToAdd);
							nowBeat = std::min(nowBeat, nowBeatHead); // in case of negative time duration
						}
						if (r.quantizeItem)
							timeDuration = context.BeatToTime(RoundBeatToCurrentGrid(nowBeatHead + context.TimeToBeat(timeDuration, true))) - context.BeatToTime(nowBeatHead);
						SetTimeDuration(timeDuration, itemToAdd);
					}
				}
				ScaleChartItemValues(itemToAdd, param.TimeRatio, r);
				if (!(r.reverseBeat && !ListIsItemEndBounded(it.List)) && nowBeat < minBeatAfter) // handle overlapping items with varying lengths from different row
					minBeatAfter = nowBeat;

				if (IsNotesList(itemToAdd.List))
					itemToAdd.Value.POD.Note.ClickAnimationTimeRemaining = itemToAdd.Value.POD.Note.ClickAnimationTimeDuration = NoteHitAnimationDuration;
			});

			if (!itemsToRemove.empty() || !itemsToAdd.empty())
			{
				if (minBeatBefore != minBeatAfter) { // realign region to originally earliest item
					for (auto& it : itemsToAdd)
						SetBeat(GetBeat(it) + minBeatBefore - minBeatAfter, it);
				}
				for (auto& idx : idxItemsToAlignToStart)
					SetBeat(minBeatBefore, itemsToAdd[idx]);

				if (!canApplyTransform(itemsToRemove, itemsToAdd))
					return;
				if (r.reverseBeat)
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_ReverseItems>(&course, std::move(itemsToRemove), std::move(itemsToAdd));
				else if (r.ratioBeat[0] < r.ratioBeat[1])
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_CompressItems>(&course, std::move(itemsToRemove), std::move(itemsToAdd));
				else if (r.ratioBeat[0] == r.ratioBeat[1])
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_QuantizeItems>(&course, std::move(itemsToRemove), std::move(itemsToAdd));
				else
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_ExpandItems>(&course, std::move(itemsToRemove), std::move(itemsToAdd));
				context.Undo.DisallowMergeForLastCommand();
			}
		} break;
		case TransformAction::ScaleRangeTime:
		{
			if (param.TimeRatio[0] == param.TimeRatio[1] && !*Settings.General.TransformScale_QuantizeToGrid)
				break;
			if (!context.RangeSelection.IsActiveAndHasEnd())
				return;

			auto r = GetScaleChartItemRatios(param);
			const b8 keepEventValue = *Settings.General.TransformScale_KeepEventValue;
			enum RangeSide : u8 { Past, Present, Future, Count };
			static constexpr auto scale = [](const auto& now, const auto& first, const auto& ratio) { return (((now - first) / ratio[1]) * ratio[0]) + first; };

			const Beat firstBeat = context.RangeSelection.GetMin(), latestBeat = context.RangeSelection.GetMax();
			Beat minBeatAfter = firstBeat, maxBeatAfter = scale(latestBeat, firstBeat, r.ratioBeat);
			if (minBeatAfter > maxBeatAfter)
				std::swap(minBeatAfter, maxBeatAfter);

			auto getRangeSide = [&](Beat origBeat) { return (origBeat > latestBeat) ? RangeSide::Future : (origBeat >= firstBeat) ? RangeSide::Present : RangeSide::Past; };
			auto getRangeSideToFtr = [&](Beat origBeat) { return (origBeat >= latestBeat) ? RangeSide::Future : (origBeat >= firstBeat) ? RangeSide::Present : RangeSide::Past; };

			const auto scaleBeatIn = [&](const auto& beat) { return scale(beat, firstBeat, r.ratioBeat) + (firstBeat - minBeatAfter); };
			const auto scaleBeatAfter = [&](const auto& beat) { return beat + (maxBeatAfter - latestBeat) + (firstBeat - minBeatAfter); };

			b8 collapsedEvent = false;
			std::vector<GenericListStructWithType> itemsToRemove;
			std::vector<GenericListStructWithType> itemsToAdd;
			ForEachChartItem(course, [&](const ForEachChartItemData& it)
			{
				const Beat origBeat = GetBeat(it, course);
				auto& itemToRemove = itemsToRemove.emplace_back();
				itemToRemove.List = it.List;
				TryGetGenericStruct(course, it.List, it.Index, itemToRemove.Value);

				std::vector<GenericListStructWithType> itemToAdd = {};

				b8 changed = false;
				if (getRangeSide(origBeat) == RangeSide::Future) {
					Beat nowBeat = scaleBeatAfter(origBeat);
					if (nowBeat != origBeat) {
						SetBeat(nowBeat, (itemToAdd.push_back(itemToRemove), itemToAdd.back()));
						changed = true;
					}
				} else {
					auto splitAndScale = [&](const GenericListStructWithType& item, const Beat origBeat, const Beat origBeatDuration, b8 needSplit, auto&& splitItems, auto&& setItemHeadAndEnd)
					{
						const b8 reverseDuration = (origBeatDuration < Beat::Zero());
						const Beat origBeatEnd = origBeat + origBeatDuration;

						const auto headSide = needSplit ? getRangeSide(origBeat) : getRangeSideToFtr(origBeat);
						const auto endSide = needSplit ? getRangeSide(origBeatEnd) : headSide;

						// to calculate using non-negative duration
						const auto& origBeatMin = std::min(origBeat, origBeatEnd), origBeatMax = std::max(origBeat, origBeatEnd);
						const auto& minSide = std::min(headSide, endSide), maxSide = std::max(headSide, endSide);

						// split: s-[->(e … s)-]>e → s₁->e₁[s₂->(e₂ … s₃)->e₃]s₄->e₄
						b8 hasPast = (minSide == RangeSide::Past);
						b8 hasPresent = (minSide <= RangeSide::Present && maxSide >= RangeSide::Present);
						b8 hasFuture = (maxSide == RangeSide::Future);

						const Beat beatMinPst = origBeatMin;
						const Beat beatMaxPst = std::min(firstBeat, origBeatMax);
						const Beat beatMinFtr = scaleBeatAfter(std::max(latestBeat, origBeatMin));
						const Beat beatMaxFtr = origBeatMax.IsOpenEnd() ? origBeatMax : scaleBeatAfter(origBeatMax); // for endless events

						// reverse: move s₄ to effective first beat
						Beat beatMinFtrMoved = beatMinFtr;
						if (r.reverseBeat && hasFuture && !ListIsItemEndBounded(item.List)) {
							Beat origBeatFirstEffect = GetFirstEffectBeatAfter<false>(course, item.List, latestBeat);
							if (origBeatFirstEffect < origBeatEnd)
								beatMinFtrMoved = scaleBeatAfter(std::max(origBeatFirstEffect, origBeatMin));
							else
								hasFuture = false; // no space to insert
						}

						if (!ListIsItemEndBounded(item.List)) { // prevent 0-duration events if duration is implicit
							if (beatMaxPst <= beatMinPst)
								hasPast = false;
							if (beatMaxFtr <= beatMinFtr)
								hasFuture = false;
						}

						if (hasPresent) {
							auto maxSidePrs = RangeSide::Present;
							// Only snap endpoints inside the range.
							const Beat roundedBeatMin = r.quantizeItem && origBeatMin >= firstBeat ? RoundBeatToCurrentGrid(origBeatMin) : origBeatMin;
							const Beat roundedBeatMax = r.quantizeItem && origBeatMax <= latestBeat ? RoundBeatToCurrentGrid(origBeatMax) : origBeatMax;
							Beat beatHeadPrs = scaleBeatIn(std::max(firstBeat, roundedBeatMin));
							Beat beatEndPrs = scaleBeatIn(std::min(latestBeat, roundedBeatMax));
							Beat beatMinPrs = std::min(beatHeadPrs, beatEndPrs), beatMaxPrs = std::max(beatHeadPrs, beatEndPrs); // handle reversing
							// merge if the original item was single note or the resulting items have the same value
							splitItems.push_back(item);
							b8 changedIn = ScaleChartItemValues(splitItems.back(), param.TimeRatio, r);
							if (!changedIn) {
								if (hasPast && beatMaxPst == beatMinPrs) {
									beatMinPrs = beatMinPst;
									hasPast = false;
								}
								if (hasFuture && beatMinFtr == beatMaxPrs) {
									maxSidePrs = RangeSide::Future;
									beatMaxPrs = beatMaxFtr;
									hasFuture = false;
								}
							}
							if (!ListIsItemEndBounded(item.List) && beatMaxPrs - beatMinPrs == Beat::Zero()) {
								splitItems.pop_back();
								hasPresent = false;
							} else {
								setItemHeadAndEnd(beatMinPrs, beatMaxPrs, reverseDuration, maxSide, maxSidePrs, splitItems.back());
							}
						}
						if (hasPast)
							setItemHeadAndEnd(beatMinPst, beatMaxPst, reverseDuration, maxSide, RangeSide::Past, (splitItems.push_back(item), splitItems.back()));
						if (hasFuture)
							setItemHeadAndEnd(beatMinFtrMoved, beatMaxFtr, reverseDuration, maxSide, RangeSide::Future, (splitItems.push_back(item), splitItems.back()));
						changed = true;

						return std::array{ hasPast, hasPresent, hasFuture };
					};

					Beat origBeatDuration = GetBeatDuration(itemToRemove);
					// At 1:1 only the event heads move. Keep every head for the collision check, even
					// when two adjacent changes would snap to the same beat.
					if (!ListIsItemEndBounded(it.List) && param.TimeRatio[0] != param.TimeRatio[1]) {
						Beat origBeatLastEffect = GetLastEffectBeat(course, it.List, it.Index);
						if (origBeatLastEffect > origBeat)
							origBeatDuration = origBeatLastEffect - origBeat;
					}
					if (origBeatDuration > Beat::Zero()) {
						if (!r.keepItemDur || !ListIsItemEndBounded(it.List)) {
							auto fragments = RefragmentChartItem(itemToRemove, origBeatDuration, std::array{ firstBeat, latestBeat }, param.TimeRatio, r,
								[&](const GenericListStructWithType& itemI, Beat& beatDurationI, b8 needSplit, auto&& fragments)
								{
									return splitAndScale(itemI, GetBeat(itemI), beatDurationI, needSplit, fragments, [&](Beat head, Beat end, b8 reverse, RangeSide maxSideItem, RangeSide maxSideSet, GenericListStructWithType& item)
									{
										auto duration = end - head;
										SetBeat(reverse ? end : head, item);
										SetBeatDuration(beatDurationI = (reverse ? -duration : duration), item);
									});
								});
							std::move(begin(fragments), end(fragments), std::back_insert_iterator(itemToAdd));
						}
					}

					if (const auto [hasTimeDuration, origTimeDuration] = GetTimeDuration(itemToRemove); hasTimeDuration) {
						if (!(r.keepItemDur || r.keepTimePos)) {
							const Beat origEndBeat = context.TimeToBeat(context.BeatToTime(origBeat) + origTimeDuration, true); // in original timing
							const Time origTimeExtra = context.BeatToTime(origEndBeat) - (context.BeatToTime(origBeat) + origTimeDuration);
							const auto [hasPast, hasPresent, hasFuture] = splitAndScale(itemToRemove, origBeat, origEndBeat - origBeat, true, itemToAdd, [&](Beat head, Beat end, b8 reverse, RangeSide maxSideItem, RangeSide maxSideSet, GenericListStructWithType& item)
							{
								auto duration = context.BeatToTime(end) - context.BeatToTime(head);
								if (maxSideSet == maxSideItem)
									duration += (maxSideSet == RangeSide::Present) ? scale(origTimeExtra, Time::Zero(), param.TimeRatio) : origTimeExtra;
								SetBeat(reverse ? end : head, item);
								SetTimeDuration(reverse ? -duration : duration, item);
							});
						}
					}

					if (!changed && getRangeSide(origBeat) == RangeSide::Present) {
						Beat nowBeat = scaleBeatIn(origBeat);
						if (r.quantizeItem)
							nowBeat = RoundBeatToCurrentGrid(nowBeat);
						itemToAdd.push_back(itemToRemove);
						SetBeat(nowBeat, itemToAdd.back());
						changed |= (nowBeat != origBeat);
						changed |= ScaleChartItemValues(itemToAdd[0], param.TimeRatio, r);
					}
				}

				// actually insert items
				if (!changed) {
					itemsToRemove.pop_back();
					return;
				}
				if (r.quantizeItem && !ListIsItemEndBounded(it.List) && itemToAdd.empty())
					collapsedEvent = true;
				for (auto& item : itemToAdd) {
					if (IsNotesList(it.List))
						item.Value.POD.Note.ClickAnimationTimeRemaining = item.Value.POD.Note.ClickAnimationTimeDuration = NoteHitAnimationDuration;
					itemsToAdd.push_back(std::move(item));
				}
			});

			if (collapsedEvent)
			{
				QuantizeConflictTimeRemaining = 2.5f;
				return;
			}
			if (!itemsToRemove.empty() || !itemsToAdd.empty())
			{
				if (firstBeat != minBeatAfter) { // realign region to earliest item
					maxBeatAfter += firstBeat - minBeatAfter;
					minBeatAfter = firstBeat;
				}

				if (r.reverseBeat) { // for range reversing, it is possible for long events to be reversed into negative beats; clip at beat 0
					for (auto& it : itemsToAdd) {
						if (Beat beat = GetBeat(it); beat < Beat::Zero()) {
							SetBeat(Beat::Zero(), it);
							if (Beat beatDuration = GetBeatDuration(it); beatDuration > Beat::Zero())
								SetBeatDuration(beatDuration + beat, it);
							if (auto [hasTimeDuration, timeDuration] = GetTimeDuration(it); hasTimeDuration) {
								const Time zeroTime = context.BeatToTime(Beat::Zero());
								const Time startTime = context.BeatToTime(beat);
								SetTimeDuration(timeDuration - (zeroTime - startTime), it);
							}
						}
					}
				}

				if (!canApplyTransform(itemsToRemove, itemsToAdd))
					return;
				std::pair selectedRange = { &context.RangeSelection.Start, &context.RangeSelection.End };
				std::pair newRange = { minBeatAfter, maxBeatAfter };

				if (r.reverseBeat)
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_ReverseRange>(selectedRange, newRange, &course, std::move(itemsToRemove), std::move(itemsToAdd));
				else if (abs(param.TimeRatio[0]) < abs(param.TimeRatio[1]))
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_CompressRange>(selectedRange, newRange, &course, std::move(itemsToRemove), std::move(itemsToAdd));
				else if (param.TimeRatio[0] == param.TimeRatio[1])
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_QuantizeRange>(selectedRange, newRange, &course, std::move(itemsToRemove), std::move(itemsToAdd));
				else
					context.Undo.Execute<Commands::RemoveThenAddMultipleGenericItems_ExpandRange>(selectedRange, newRange, &course, std::move(itemsToRemove), std::move(itemsToAdd));
				context.Undo.DisallowMergeForLastCommand();
			}
		} break;
		}
	}

	void ChartTimeline::DrawGridBarDivision(f32 width)
	{
		// Keep typed digits separate until Enter or focus loss so Escape restores the original value.
		constexpr cstr label = "##GridBarDivision";
		if (!Gui::TempInputIsActive(Gui::GetID(label)))
			GridDivisionInput = CurrentGridBarDivision;

		Gui::SetNextItemWidth(width);
		const b8 edited = Gui::DragInt(label, &GridDivisionInput, 0.25f, 1, MaxGridBarDivision, "1 / %d");
		if (Gui::IsItemBeingEditedAsText())
		{
			Regions.Window.IsFocused = false;
			if (!IsValidGridBarDivision(GridDivisionInput))
				Gui::SetTooltip("Enter a grid division between 1 and %d.", MaxGridBarDivision);
		}
		else
		{
			if ((edited || Gui::IsItemDeactivatedAfterEdit()) && IsValidGridBarDivision(GridDivisionInput))
				CurrentGridBarDivision = GridDivisionInput;
			if (Gui::IsItemHovered() || Gui::IsItemActive())
				Gui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
		}
	}

	void ChartTimeline::StepGridBarDivision(const std::vector<i32>& divisions, i32 step, b8 increase)
	{
		if (!IsValidGridBarDivision(step))
			return;

		// Custom presets can be empty, unsorted, or contain unrepresentable divisions.
		i32 next = 0, last = 0;
		for (i32 division : divisions)
		{
			if (!IsValidGridBarDivision(division))
				continue;
			last = Max(last, division);
			if (increase ? (division > CurrentGridBarDivision && (next == 0 || division < next))
			             : (division < CurrentGridBarDivision && division > next))
				next = division;
		}

		// Beyond the preset list, anchor the shortcut increments to the last valid entry.
		if (increase && CurrentGridBarDivision >= last)
			next = last + ((CurrentGridBarDivision - last) / step + 1) * step;
		else if (!increase && CurrentGridBarDivision > last)
			next = Max(1, last + (CurrentGridBarDivision - last - 1) / step * step);

		if (IsValidGridBarDivision(next))
			CurrentGridBarDivision = next;
	}

	void ChartTimeline::UpdateInputAtStartOfFrame(ChartContext& context, b8 hasGamePreviewFocus)
	{
		const b8 hasTimelineOrGamePreviewFocus = HasKeyboardFocus() || hasGamePreviewFocus;

		MousePosLastFrame = MousePosThisFrame;
		MousePosThisFrame = Gui::GetMousePos();

		// NOTE: Mouse scroll / zoom
		if (!ApproxmiatelySame(Gui::GetIO().MouseWheel, 0.0f))
		{
			vec2 scrollStep = vec2(Gui::GetIO().KeyShift ? *Settings.General.TimelineScrollDistancePerMouseWheelTickFast : *Settings.General.TimelineScrollDistancePerMouseWheelTick);
			scrollStep.y *= 0.75f;
			if (*Settings.General.TimelineScrollInvertMouseWheel)
				scrollStep.x *= -1.0f;

			if (Regions.Sidebar.IsHovered || Regions.ContentScrollbarY.IsHovered)
			{
				if (!Gui::GetIO().KeyAlt) {
					Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
					Camera.PositionTarget.y -= (Gui::GetIO().MouseWheel * scrollStep.y);
				}
			}
			else if (Regions.ContentHeader.IsHovered || Regions.Content.IsHovered || Regions.ContentScrollbarX.IsHovered)
			{
				if (Gui::GetIO().KeyAlt)
				{
					Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
					const f32 zoomFactorX = *Settings.General.TimelineZoomFactorPerMouseWheelTick;
					const f32 newZoomX = (Gui::GetIO().MouseWheel > 0.0f) ? (Camera.ZoomTarget.x * zoomFactorX) : (Camera.ZoomTarget.x / zoomFactorX);
					Camera.SetZoomTargetAroundLocalPivot(vec2(newZoomX, Camera.ZoomTarget.y), ScreenToLocalSpace(Gui::GetMousePos()));
				}
				else
				{
					if (Gui::GetIO().KeyCtrl) {
						Gui::SetKeyOwner(ImGuiKey_ModCtrl, Gui::GetItemID());
						Camera.PositionTarget.y -= (Gui::GetIO().MouseWheel * scrollStep.y);
					}
					else {
						Camera.PositionTarget.x += (Gui::GetIO().MouseWheel * scrollStep.x);
					}
				}
			}
		}

		// NOTE: Mouse wheel grab scroll
		{
			if (Regions.Content.IsHovered && Gui::IsMouseClicked(ImGuiMouseButton_Middle))
				IsCameraMouseGrabActive = true;
			else if (IsCameraMouseGrabActive && !Gui::IsMouseDown(ImGuiMouseButton_Middle))
				IsCameraMouseGrabActive = false;

			if (IsCameraMouseGrabActive)
			{
				Gui::SetActiveID(Gui::GetID(&IsCameraMouseGrabActive), Gui::GetCurrentWindow());
				Gui::SetMouseCursor(ImGuiMouseCursor_Hand);

				// BUG: Kinda freaks out when mouse grabbing and smooth zooming at the same time
				Camera.PositionTarget = Camera.PositionCurrentScrollBar = Camera.PositionCurrent += (MousePosLastFrame - MousePosThisFrame);
				Camera.ZoomTarget.x = Camera.ZoomCurrent.x;
			}
		}

		// NOTE: Auto playback scroll (needs to be updated before the toggle playback input check is run for better result (?))
		{
			if (context.GetIsPlayback() && Audio::Engine.GetIsStreamOpenRunning())
			{
				const Time cursorTime = context.GetCursorTime();
				f32 cursorPos = Camera.TimeToLocalSpaceX(cursorTime);
				if (context.GetPlaybackSpeed() < 0)
					cursorPos = Regions.Content.GetWidth() - cursorPos;
				if (IsTimelineCursorVisibleOnScreen(Camera, Regions, cursorTime) && cursorPos >= Regions.Content.GetWidth() * TimelineAutoScrollLockContentWidthFactor)
				{
					const Time elapsedCursorTime = Time::FromSec(Gui::DeltaTime()) * context.GetPlaybackSpeed();
					const f32 cameraScrollIncrement = Camera.TimeToWorldSpaceX(elapsedCursorTime) * Camera.ZoomCurrent.x;
					Camera.PositionCurrentScrollBar.x = Camera.PositionCurrent.x += cameraScrollIncrement;
					Camera.PositionTarget.x += cameraScrollIncrement;
				}
			}
		}

		// NOTE: Cursor controls
		{
			// NOTE: Selected items mouse drag
			{
				ChartCourse& selectedCourse = *context.ChartSelectedCourse;

				size_t selectedItemCount = 0; b8 allSelectedItemsAreNotes = true; b8 atLeastOneSelectedItemIsTempoChange = false;
				ForEachSelectedChartItem(selectedCourse, [&](const ForEachChartItemData& it)
				{
					selectedItemCount++;
					allSelectedItemsAreNotes &= IsNotesList(it.List);
					atLeastOneSelectedItemIsTempoChange |= (it.List == GenericList::TempoChanges);
				});

				if (SelectedItemDrag.ActiveTarget != EDragTarget::None && !Gui::IsMouseDown(ImGuiMouseButton_Left))
					SelectedItemDrag = {};

				SelectedItemDrag.HoverTarget = EDragTarget::None;
				SelectedItemDrag.MouseBeatLastFrame = SelectedItemDrag.MouseBeatThisFrame;
				SelectedItemDrag.MouseBeatThisFrame = FloorBeatToCurrentGrid(context.TimeToBeat(Camera.LocalSpaceXToTime(ScreenToLocalSpace(MousePosThisFrame).x)));

				if (selectedItemCount > 0 && Regions.Content.IsHovered && SelectedItemDrag.ActiveTarget == EDragTarget::None)
				{
					const f32 mouseY = ScreenToLocalSpace(MousePosThisFrame).y;
					ForEachTimelineItemRow(*this, context.ChartSelectedBranch, [&](const ForEachRowData& rowIt, GenericList list)
					{
						if (list == GenericList::Count || !rowIt.IsVisible() || mouseY < rowIt.ClipTop || mouseY >= rowIt.ClipBottom)
							return;

						const b8 isNotesRow = IsNotesList(list);

						const Rect screenRowRect = Rect(LocalToScreenSpace(vec2(0.0f, rowIt.LocalY)), LocalToScreenSpace(vec2(Regions.Content.GetWidth(), rowIt.LocalY + rowIt.LocalHeight)));
						const vec2 screenRectCenter = screenRowRect.GetCenter();

						for (size_t i = 0; i < GetGenericListCount(selectedCourse, list); i++)
						{
							if (isNotesRow && !IsNoteOnRow(context, rowIt.RowType, NoteRoute(list), GetBeat(selectedCourse, list, i))) continue;
							b8 isSelected {};
							if (TryGet<GenericMember::B8_IsSelected>(selectedCourse, list, i, isSelected) && isSelected)
							{
								Beat beatStart {}, beatDuration {};
								f32 timeDuration {};
								const b8 hasBeatStart = TryGet<GenericMember::Beat_Start>(selectedCourse, list, i, beatStart);
								const b8 hasBeatDuration = TryGet<GenericMember::Beat_Duration>(selectedCourse, list, i, beatDuration);
								const b8 hasTimeDuration = TryGet<GenericMember::F32_JPOSScrollDuration>(selectedCourse, list, i, timeDuration);

								const vec2 center = vec2(LocalToScreenSpace(vec2(Camera.TimeToLocalSpaceX(context.BeatToTime(beatStart)), 0.0f)).x, screenRectCenter.y);
								vec2 centerTail = center;

								f32 hitboxSize = TimelineSelectedNoteHitBoxSizeSmall;
								if (isNotesRow) {
									NoteType noteType = GetOrEmpty<GenericMember::NoteType_V>(selectedCourse, list, i);
									hitboxSize = (IsBigNote(noteType) ? TimelineSelectedNoteHitBoxSizeBig : TimelineSelectedNoteHitBoxSizeSmall);
								}

								Rect screenHitbox = Rect::FromCenterSize(center, vec2(GuiScale(hitboxSize)));
								Rect screenHitboxTail = Rect::FromTLSize(vec2{ FLT_MAX, FLT_MAX }, vec2{ 0, 0 }); // no hitbox
								if (hasBeatDuration && (!isNotesRow || beatDuration > Beat::Zero())) {
									// TODO: Proper hitboxses (at least for gogo range and lyrics?)
									centerTail = vec2(LocalToScreenSpace(vec2(Camera.TimeToLocalSpaceX(context.BeatToTime(beatStart + beatDuration)), 0.0f)).x, screenRectCenter.y);
									screenHitboxTail = Rect::FromCenterSize(centerTail, vec2(GuiScale(hitboxSize)));
								}
								else if (hasTimeDuration) {
									centerTail = vec2(LocalToScreenSpace(vec2(Camera.TimeToLocalSpaceX(context.BeatToTime(beatStart) + Time::FromSec(timeDuration)), 0.0f)).x, screenRectCenter.y);
									screenHitboxTail = Rect::FromCenterSize(centerTail, vec2(GuiScale(hitboxSize)));
								}
								if (screenHitbox.Overlaps(screenHitboxTail)) {
									auto [screenHitboxLeft, screenHitboxRight] = (screenHitbox.GetCenter().x <= screenHitboxTail.GetCenter().x) ?
										std::tie(screenHitbox, screenHitboxTail)
										: std::tie(screenHitboxTail, screenHitbox);
									screenHitboxLeft.BR.x = screenHitboxRight.TL.x = (screenHitboxLeft.BR.x + screenHitboxRight.TL.x) / 2;
								}

								for (const auto& [hitbox, target] : {
									std::make_tuple(screenHitbox, EDragTarget::Body),
									std::make_tuple(screenHitboxTail, EDragTarget::Tail),
									}) {
									if (hitbox.Contains(MousePosThisFrame))
									{
										SelectedItemDrag.HoverTarget = target;
										if (Gui::IsMouseClicked(ImGuiMouseButton_Left))
										{
											SelectedItemDrag.ActiveTarget = target;
											SelectedItemDrag.BeatOnMouseDown = SelectedItemDrag.MouseBeatThisFrame;
											SelectedItemDrag.BeatDistanceMovedSoFar = Beat::Zero();
											context.Undo.DisallowMergeForLastCommand();
										}
										break;
									}
								}
							}
						}
					});
				}

				if (SelectedItemDrag.ActiveTarget != EDragTarget::None || SelectedItemDrag.HoverTarget != EDragTarget::None)
					Gui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

				if (SelectedItemDrag.ActiveTarget != EDragTarget::None)
				{
					// TODO: Maybe should set active ID here too... thought that then conflicts with WindowIsHovered and other actions
					// Gui::SetActiveID(Gui::GetID(&SelectedItemDrag), Gui::GetCurrentWindow());
					SelectedItemDrag.BeatDistanceMovedSoFar += (SelectedItemDrag.MouseBeatThisFrame - SelectedItemDrag.MouseBeatLastFrame);
					context.Undo.ResetMergeTimeThresholdStopwatch();
				}

				if (SelectedItemDrag.ActiveTarget != EDragTarget::None)
				{
					auto itemSelected = [&](GenericList list, size_t i) constexpr { return GetOrEmpty<GenericMember::B8_IsSelected>(selectedCourse, list, i); };
					auto itemStart = [&](GenericList list, size_t i) constexpr { return GetBeat(selectedCourse, list, i); };
					auto itemDuration = [&](GenericList list, size_t i) constexpr { return GetOrEmpty<GenericMember::Beat_Duration>(selectedCourse, list, i); };
					auto itemHasDuration = [&](GenericList list, size_t i) constexpr { Beat v = {}; return TryGet<GenericMember::Beat_Duration>(selectedCourse, list, i, v); };
					auto itemCanEditDuration = [&](GenericList list, size_t i) constexpr { return IsNotesList(list) ? itemDuration(list, i) > Beat::Zero() : itemHasDuration(list, i); };
					auto itemTimeDuration = [&](GenericList list, size_t i) constexpr -> std::tuple<bool, Time> { f32 out {}; return { TryGet<GenericMember::F32_JPOSScrollDuration>(selectedCourse, list, i, out), Time::FromSec(out) }; };
					auto checkCanSelectedItemsBeDragged = [&](GenericList list, Beat beatIncrement, b8 tailOnly) -> b8
					{
						const i32 listCount = static_cast<i32>(GetGenericListCount(selectedCourse, list));
						if (listCount <= 0)
							return true;

						// BUG: It's possible to move two non-empty lyric changes on top of each other, which isn't a critical bug (as it's still handled correctly) 
						//		but definitely annoying and a bit confusing
						// => ensure last head < next head (existing last head == next head is kept)
						// TODO: Rework LyricChange to be Beat+Duration based to avoid the problem all together and also simplify the rest of the code
						if (IsNotesList(list))
						{
							const auto route = NoteRoute(list);
							for (i32 i = 0; i < listCount; ++i)
							{
								if (!itemSelected(list, i)) continue;
								const Beat start = itemStart(list, i);
								if (!selectedCourse.CanPlaceNote(route, tailOnly ? start : start + beatIncrement, start + itemDuration(list, i) + beatIncrement))
									return false;
							}
						}
						const b8 requireStartAfterLastEnd = ListIsStartAfterLastEndRequired(list);
						auto IsOverlapLess = GetCheckNoOverlappingBeat(requireStartAfterLastEnd, true);

						if (beatIncrement > Beat::Zero())
						{
							for (i32 thisIndex = 0; thisIndex < listCount; thisIndex++)
							{
								const i32 nextIndex = thisIndex + 1;
								const b8 hasNext = (nextIndex < listCount);
								if (itemSelected(list, thisIndex) && hasNext
									&& (tailOnly ? itemCanEditDuration(list, thisIndex) : !itemSelected(list, nextIndex))
									)
								{
									const Beat thisStart = itemStart(list, thisIndex);
									const Beat thisEnd = thisStart + itemDuration(list, thisIndex);
									const Beat nextStart = itemStart(list, nextIndex);
									const Beat nextEnd = nextStart + itemDuration(list, nextIndex);
									if (!IsOverlapLess((tailOnly ? thisStart : thisStart + beatIncrement), thisEnd + beatIncrement, nextStart, nextEnd))
										return false;
								}
							}
						}
						else if (tailOnly)
						{
							for (i32 thisIndex = 0; thisIndex < listCount; thisIndex++)
							{
								if (!itemSelected(list, thisIndex))
									continue;
								if (itemCanEditDuration(list, thisIndex)) {
									Beat duration = itemDuration(list, thisIndex) + beatIncrement;
									if (IsNotesList(list) ? duration <= Beat::Zero() : duration < Beat::Zero())
										return false;
								}
								else if (auto [hasTimeDuration, timeDuration] = itemTimeDuration(list, thisIndex); hasTimeDuration) {
									const Time startTime = context.BeatToTime(itemStart(list, thisIndex));
									const Time endTime = startTime + timeDuration;
									const Beat endBeatTrunc = context.TimeToBeat(endTime, true);
									const Beat beatDurationTrunc = endBeatTrunc - itemStart(list, thisIndex);
									if (beatDurationTrunc + beatIncrement < Beat::Zero()) {
										return false;
									}
								}
							}
						}
						else
						{
							for (i32 thisIndex = (listCount - 1); thisIndex >= 0; thisIndex--)
							{
								const i32 prevIndex = thisIndex - 1;
								const b8 hasPrev = (prevIndex >= 0);
								if (itemSelected(list, thisIndex))
								{
									const Beat thisStart = itemStart(list, thisIndex);
									if (thisStart + beatIncrement < Beat::Zero())
										return false;

									if (hasPrev && !itemSelected(list, prevIndex))
									{
										const Beat prevStart = itemStart(list, prevIndex);
										const Beat prevEnd = prevStart + itemDuration(list, prevIndex);
										const Beat thisEnd = thisStart + itemDuration(list, thisIndex);
										if (!IsOverlapLess(prevStart, prevEnd, thisStart + beatIncrement, thisEnd + beatIncrement))
											return false;
									}
								}
							}
						}
						return true;
					};

					const Beat cursorBeat = context.GetCursorBeat();
					const Beat dragBeatIncrement = FloorBeatToCurrentGrid(SelectedItemDrag.BeatDistanceMovedSoFar);

					// BUG: Doesn't account for smooth scroll delay and playback auto scrolling
					const b8 wasMouseMovedOrScrolled = (!ApproxmiatelySame(Gui::GetIO().MouseDelta.x, 0.0f) || !ApproxmiatelySame(Gui::GetIO().MouseWheel, 0.0f));

					if (dragBeatIncrement != Beat::Zero() && wasMouseMovedOrScrolled)
					{
						const b8 isTail = (SelectedItemDrag.ActiveTarget == EDragTarget::Tail);
						b8 allItemsCanBeMoved = true;
						for (GenericList list = {}; list < GenericList::Count; IncrementEnum(list))
							allItemsCanBeMoved &= checkCanSelectedItemsBeDragged(list, dragBeatIncrement, isTail);

						if (allItemsCanBeMoved)
						{
							SelectedItemDrag.BeatDistanceMovedSoFar -= dragBeatIncrement;

							auto& notes = selectedCourse.GetNotes(context.ChartSelectedBranch);
							if (allSelectedItemsAreNotes && selectedCourse.Branches.empty())
							{
								std::vector<Commands::ChangeMultipleNoteBeats::Data> noteBeatsToChange;
								noteBeatsToChange.reserve(selectedItemCount);
								for (const Note& note : notes)
									if (note.IsSelected && !(isTail && note.BeatDuration <= Beat::Zero())) {
										auto& data = noteBeatsToChange.emplace_back();
										data.Index = ArrayItToIndex(&note, &notes[0]);
										data.NewValue = ((isTail ? note.BeatDuration : note.BeatTime) + dragBeatIncrement);
									}
								if (isTail)
									context.Undo.Execute<Commands::ChangeMultipleNoteBeatDurations_AdjustRollNoteDurations>(&selectedCourse, &notes, std::move(noteBeatsToChange));
								else
									context.Undo.Execute<Commands::ChangeMultipleNoteBeats_MoveNotes>(&selectedCourse, &notes, std::move(noteBeatsToChange));
							}
							else
							{
								std::vector<Commands::ChangeMultipleGenericProperties::Data> itemsToChange;
								itemsToChange.reserve(selectedItemCount);

								ForEachSelectedChartItem(selectedCourse, [&](const ForEachChartItemData& it)
								{
									auto& data = itemsToChange.emplace_back();
									data.Index = it.Index;
									data.List = it.List;
									if (!isTail) {
										data.Member = GenericMember::Beat_Start;
										data.NewValue.Beat = GetBeat(it, selectedCourse) + dragBeatIncrement;
									}
									else if (Beat beatDuration;
										TryGet<GenericMember::Beat_Duration>(it, selectedCourse, beatDuration)
										&& (!IsNotesList(it.List) || beatDuration > Beat::Zero())
										) {
										data.Member = GenericMember::Beat_Duration;
										data.NewValue.Beat = beatDuration + dragBeatIncrement;
									}
									else if (auto [hasTimeDuration, timeDuration] = GetTimeDuration(it, selectedCourse); hasTimeDuration) {
										data.Member = GenericMember::F32_JPOSScrollDuration;
										const Beat startBeat = GetBeat(it, selectedCourse);
										const Time startTime = context.BeatToTime(GetBeat(it, selectedCourse));
										const Time endTime = startTime + timeDuration;
										const Beat endBeatTrunc = context.TimeToBeat(endTime, true);
										const Time residualTime = endTime - context.BeatToTime(endBeatTrunc);
										data.NewValue.F32 = (context.BeatToTime(endBeatTrunc + dragBeatIncrement) + residualTime - startTime).Seconds;
									}
									else {
										itemsToChange.pop_back(); // no changes
									}
								});

								if (isTail)
									context.Undo.Execute<Commands::ChangeMultipleGenericProperties_AdjustItemDurations>(&selectedCourse, std::move(itemsToChange));
								else
									context.Undo.Execute<Commands::ChangeMultipleGenericProperties_MoveItems>(&selectedCourse, std::move(itemsToChange));
							}

							for (const Note& note : notes)
								if (note.IsSelected) { if (note.BeatTime == cursorBeat) PlayNoteSoundAndHitAnimationsAtBeat(context, note.BeatTime); }

							// NOTE: Set again to account for a changes in cursor time
							if (atLeastOneSelectedItemIsTempoChange)
								context.SetCursorBeat(cursorBeat);
						}
					}
				}
			}

			if (Regions.Content.IsHovered && SelectedItemDrag.HoverTarget == EDragTarget::None && Gui::IsMouseClicked(ImGuiMouseButton_Left))
			{
				const Time oldCursorTime = context.GetCursorTime();
				const f32 oldCursorLocalSpaceX = Camera.TimeToLocalSpaceX(oldCursorTime);

				const Time timeAtMouseX = Camera.LocalSpaceXToTime(ScreenToLocalSpace(MousePosThisFrame).x);
				const Beat newCursorBeat = FloorBeatToCurrentGrid(context.TimeToBeat(timeAtMouseX));

				const float mouseY = ScreenToLocalSpace(MousePosThisFrame).y;
				ForEachTimelineRow(*this, context.ChartSelectedBranch, [&](const ForEachRowData& row)
				{
					if (!row.IsVisible() || mouseY < Max(row.LocalY, row.ClipTop) || mouseY >= Min(row.LocalY + row.LocalHeight, row.ClipBottom)) return;
					if (row.RowType == TimelineRowType::BranchCommands || row.RowType == TimelineRowType::BranchAreas)
					{
						auto& course = *context.ChartSelectedCourse;
						const bool points = row.RowType == TimelineRowType::BranchCommands;
						const Beat at = context.TimeToBeat(timeAtMouseX);
						auto hit = [&](const BranchRange& area) { return points ? area.Start == area.End && area.Start == newCursorBeat : area.Contains(at); };
						context.BranchMessage.clear();
						if (points && std::none_of(course.Branches.begin(), course.Branches.end(), hit))
						{
							context.OpenBranchEvents();
							return;
						}
						const auto action = GetBoxSelectionAction(Gui::GetIO());
						if (action == BoxSelectionAction::Clear)
							ForEachSelectedChartItem(course, [&](const auto& item) { SetIsSelected(false, item, course); });
						for (auto& area : course.Branches)
							area.IsSelected = ApplySelection(action, area.IsSelected, hit(area));
						context.FocusBranchInspector = course.HasSelectedBranches();
					}
					else if (const auto type = TimelineRowToBranchType(row.RowType); type < BranchType::Count)
						context.SetSelectedChart(context.ChartSelectedCourse, type);
				});
				context.SetCursorBeat(newCursorBeat);
				PlayNoteSoundAndHitAnimationsAtBeat(context, newCursorBeat);

				if (context.GetIsPlayback())
				{
					const Time newCursorTime = context.BeatToTime(newCursorBeat);
					const f32 localCursorX = Camera.TimeToLocalSpaceX(newCursorTime);
					const f32 localAutoScrollLockX = Round(Regions.Content.GetWidth() * TimelineAutoScrollLockContentWidthFactor);

					// BUG: *Sometimes* ugly ~1px jutter/lag when jumping forward..? (?)
					// printf("localCursorX: %f\n\n", localCursorX);
					// printf("localAutoScrollLockX: %f\n", localAutoScrollLockX);

					// TODO: Should this be a condition too..?
					// const b8 clickedForward = (newCursorTime >= oldCursorTime);

					const f32 distanceFromAutoScrollPositionX = (localCursorX - localAutoScrollLockX);
					if (/*clickedForward &&*/ distanceFromAutoScrollPositionX > 0.0f)
						Camera.PositionTarget.x += distanceFromAutoScrollPositionX;
				}
			}

			// NOTE: Header bar cursor scrubbing
			{
				if (Regions.ContentHeader.IsHovered && SelectedItemDrag.HoverTarget == EDragTarget::None && Gui::IsMouseClicked(ImGuiMouseButton_Left))
					IsCursorMouseScrubActive = true;

				if (!Gui::IsMouseDown(ImGuiMouseButton_Left) || !Gui::IsMousePosValid())
					IsCursorMouseScrubActive = false;

				if (IsCursorMouseScrubActive)
				{
					const f32 mouseLocalSpaceX = ScreenToLocalSpace(MousePosThisFrame).x;
					const Time mouseCursorTime = Camera.LocalSpaceXToTime(mouseLocalSpaceX);
					const Beat oldCursorBeat = context.GetCursorBeat();
					const Beat newCursorBeat = context.TimeToBeat(mouseCursorTime);

					const f32 threshold = ClampBot(GuiScale(*Settings.General.TimelineScrubAutoScrollPixelThreshold), 1.0f);
					const f32 speedMin = *Settings.General.TimelineScrubAutoScrollSpeedMin, speedMax = *Settings.General.TimelineScrubAutoScrollSpeedMax;

					const f32 modifier = Gui::GetIO().KeyAlt ? 0.25f : Gui::GetIO().KeyShift ? 2.0f : 1.0f;
					Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
					Gui::SetKeyOwner(ImGuiKey_ModShift, Gui::GetItemID());
					if (const f32 left = threshold; mouseLocalSpaceX < left)
					{
						const f32 scrollIncrementThisFrame = ConvertRange(threshold, 0.0f, speedMin, speedMax, mouseLocalSpaceX) * modifier * Gui::DeltaTime();
						if (*Settings.General.TimelineScrubAutoScrollEnableClamp)
						{
							const f32 minScrollX = TimelineCameraBaseScrollX;
							Camera.PositionCurrentScrollBar.x = Camera.PositionCurrent.x = ClampBot(Camera.PositionCurrent.x - scrollIncrementThisFrame, ClampTop(Camera.PositionCurrent.x, minScrollX));
							Camera.PositionTarget.x = ClampBot(Camera.PositionTarget.x - scrollIncrementThisFrame, ClampTop(Camera.PositionTarget.x, minScrollX));
						}
						else
						{
							Camera.PositionCurrentScrollBar.x = Camera.PositionCurrent.x -= scrollIncrementThisFrame;
							Camera.PositionTarget.x -= scrollIncrementThisFrame;
						}
					}
					if (const f32 right = (Regions.ContentHeader.GetWidth() - threshold); mouseLocalSpaceX >= right)
					{
						const f32 scrollIncrementThisFrame = ConvertRange(0.0f, threshold, speedMin, speedMax, mouseLocalSpaceX - right) * modifier * Gui::DeltaTime();
						if (*Settings.General.TimelineScrubAutoScrollEnableClamp)
						{
							const f32 maxScrollX = Camera.WorldToLocalSpaceScale(vec2(Camera.TimeToWorldSpaceX(GetDisplayedTimelineDuration(Camera, Regions, context)), 0.0f)).x - Regions.ContentHeader.GetWidth() + 1.0f;
							Camera.PositionCurrentScrollBar.x = Camera.PositionCurrent.x = ClampTop(Camera.PositionCurrent.x + scrollIncrementThisFrame, ClampBot(Camera.PositionCurrent.x, maxScrollX));
							Camera.PositionTarget.x = ClampTop(Camera.PositionTarget.x + scrollIncrementThisFrame, ClampBot(Camera.PositionTarget.x, maxScrollX));
						}
						else
						{
							Camera.PositionCurrentScrollBar.x = Camera.PositionCurrent.x += scrollIncrementThisFrame;
							Camera.PositionTarget.x += scrollIncrementThisFrame;
						}
					}

					if (newCursorBeat != oldCursorBeat)
					{
						context.SetCursorBeat(newCursorBeat);
						WorldSpaceCursorXAnimationCurrent = Camera.LocalToWorldSpace(vec2(mouseLocalSpaceX, 0.0f)).x;
						if (MousePosThisFrame.x != MousePosLastFrame.x) PlayNoteSoundAndHitAnimationsAtBeat(context, newCursorBeat);
					}
				}
			}

			if (hasTimelineOrGamePreviewFocus)
			{
				if (Gui::GetActiveID() == 0)
				{
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_Cut, false)) ExecuteClipboardAction(context, ClipboardAction::Cut);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_Copy, false)) ExecuteClipboardAction(context, ClipboardAction::Copy);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_Paste, false)) ExecuteClipboardAction(context, ClipboardAction::Paste);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_DeleteSelection, false)) ExecuteClipboardAction(context, ClipboardAction::Delete);

					SelectionActionParam param {};
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectAll, false)) ExecuteSelectionAction(context, SelectionAction::SelectAll, param);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_ClearSelection, false)) ExecuteSelectionAction(context, SelectionAction::UnselectAll, param);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_InvertSelection, false)) ExecuteSelectionAction(context, SelectionAction::InvertAll, param);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectToChartEnd, false)) ExecuteSelectionAction(context, SelectionAction::SelectToEnd, param);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectAllWithinRangeSelection, false)) ExecuteSelectionAction(context, SelectionAction::SelectAllWithinRangeSelection, param);
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_ShiftSelectionLeft, true)) ExecuteSelectionAction(context, SelectionAction::PerRowShiftSelected, param.SetShiftDelta(-1));
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_ShiftSelectionRight, true)) ExecuteSelectionAction(context, SelectionAction::PerRowShiftSelected, param.SetShiftDelta(+1));
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectItemPattern_xo, false)) ExecuteSelectionAction(context, SelectionAction::PerRowSelectPattern, param.SetPattern("xo"));
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectItemPattern_xoo, false)) ExecuteSelectionAction(context, SelectionAction::PerRowSelectPattern, param.SetPattern("xoo"));
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectItemPattern_xooo, false)) ExecuteSelectionAction(context, SelectionAction::PerRowSelectPattern, param.SetPattern("xooo"));
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_SelectItemPattern_xxoo, false)) ExecuteSelectionAction(context, SelectionAction::PerRowSelectPattern, param.SetPattern("xxoo"));

					const MultiInputBinding* customBindings[] =
					{
						&*Settings.Input.Timeline_SelectItemPattern_CustomA, &*Settings.Input.Timeline_SelectItemPattern_CustomB, &*Settings.Input.Timeline_SelectItemPattern_CustomC,
						&*Settings.Input.Timeline_SelectItemPattern_CustomD, &*Settings.Input.Timeline_SelectItemPattern_CustomE, &*Settings.Input.Timeline_SelectItemPattern_CustomF,
					};

					for (size_t i = 0; i < ArrayCount(customBindings); i++)
					{
						if (i < Settings.General.CustomSelectionPatterns->V.size() && Gui::IsAnyPressed(*customBindings[i], false))
							ExecuteSelectionAction(context, SelectionAction::PerRowSelectPattern, param.SetPattern(Settings.General.CustomSelectionPatterns->V[i].Data));
					}

					if (Gui::IsAnyPressed(*Settings.Input.Timeline_ConvertSelectionToScrollChanges, false)) ExecuteConvertSelectionToEvents<GenericList::ScrollChanges>(context);
				}

				if (const auto& io = Gui::GetIO(); !io.KeyCtrl)
				{
					auto stepCursorByBeat = [&](Beat beatIncrement)
					{
						const auto oldCursorBeatAndTime = context.GetCursorBeatAndTime();
						const Beat oldCursorBeat = RoundBeatToCurrentGrid(oldCursorBeatAndTime.Beat);
						const Beat newCursorBeat = oldCursorBeat + beatIncrement;

						context.SetCursorBeat(newCursorBeat);
						PlayNoteSoundAndHitAnimationsAtBeat(context, newCursorBeat);

						// BUG: It's still possible to move the cursor off screen without it auto-scrolling if the cursor is on the far right edge of the screen
						const f32 cursorLocalSpaceXOld = Camera.TimeToLocalSpaceX_AtTarget(oldCursorBeatAndTime.Time);
						if (cursorLocalSpaceXOld >= 0.0f && cursorLocalSpaceXOld <= Regions.Content.GetWidth())
						{
							const f32 cursorLocalSpaceX = Camera.TimeToLocalSpaceX(context.BeatToTime(newCursorBeat));
							Camera.PositionTarget.x += (cursorLocalSpaceX - Camera.TimeToLocalSpaceX(oldCursorBeatAndTime.Time));
							WorldSpaceCursorXAnimationCurrent = Camera.LocalToWorldSpace(vec2(cursorLocalSpaceX, 0.0f)).x;
						}

						Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
						Gui::SetKeyOwner(ImGuiKey_ModShift, Gui::GetItemID());
					};

					// TODO: Maybe refine further...
					const Beat cursorStepKeyDistance = context.GetIsPlayback() ?
						(io.KeyAlt ? GetGridBeatSnap(CurrentGridBarDivision) : io.KeyShift ? Beat::FromBeats(2) : Beat::FromBeats(1)) :
						(io.KeyShift ? Beat::FromBeats(1) : GetGridBeatSnap(CurrentGridBarDivision));

					// NOTE: Separate down checks for right priority, although ideally the *last held* binding should probably be prioritized instead (which would be a bit tricky)
					if (Gui::IsAnyDown(*Settings.Input.Timeline_StepCursorRight, InputModifierBehavior::Relaxed))
					{
						if (Gui::IsAnyPressed(*Settings.Input.Timeline_StepCursorRight, true, InputModifierBehavior::Relaxed)) { stepCursorByBeat(cursorStepKeyDistance * +1); }
					}
					else if (Gui::IsAnyDown(*Settings.Input.Timeline_StepCursorLeft, InputModifierBehavior::Relaxed))
					{
						if (Gui::IsAnyPressed(*Settings.Input.Timeline_StepCursorLeft, true, InputModifierBehavior::Relaxed)) { stepCursorByBeat(cursorStepKeyDistance * -1); }
					}
				}

				if (Gui::IsAnyPressed(*Settings.Input.Timeline_JumpToTimelineStart, false)) ScrollToTimelinePositionNormalized(Camera, Regions, context, 0.0f);
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_JumpToTimelineEnd, false)) ScrollToTimelinePositionNormalized(Camera, Regions, context, 1.0f);
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_StartEndRangeSelection, false)) StartEndRangeSelectionAtCursor(context);
			}

			// NOTE: Grid snap controls
			if (Regions.Content.IsHovered || hasTimelineOrGamePreviewFocus)
			{
				const b8 keyboardFocus = hasTimelineOrGamePreviewFocus && !Gui::GetIO().KeyCtrl;
				const b8 increaseGrid = (Regions.Content.IsHovered && Gui::IsMouseClicked(ImGuiMouseButton_X2, true)) || (keyboardFocus && Gui::IsAnyPressed(*Settings.Input.Timeline_IncreaseGridDivision, true, InputModifierBehavior::Relaxed));
				const b8 decreaseGrid = (Regions.Content.IsHovered && Gui::IsMouseClicked(ImGuiMouseButton_X1, true)) || (keyboardFocus && Gui::IsAnyPressed(*Settings.Input.Timeline_DecreaseGridDivision, true, InputModifierBehavior::Relaxed));

				const auto& io = Gui::GetIO();
				const auto& divisions = io.KeyAlt ? Settings.General.GridBarDivisionsPrecise.Value
					: io.KeyShift ? Settings.General.GridBarDivisionsRough.Value
					: *Settings.General.TimelineSkipOddGridDivisions ? Settings.General.GridBarDivisions.Value
					: Settings.General.GridBarDivisionsPrecise.Value;
				const i32 step = io.KeyAlt ? 1 : io.KeyShift ? 12 : 4;
				if (increaseGrid || decreaseGrid)
				{
					StepGridBarDivision(divisions, step, increaseGrid);
					Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
					Gui::SetKeyOwner(ImGuiKey_ModShift, Gui::GetItemID());
				}
			}
			if (hasTimelineOrGamePreviewFocus)
			{
				const struct { const WithDefault<MultiInputBinding>& V; i32 BarDivision; } allBindings[] =
				{
					{ Settings.Input.Timeline_SetGridDivision_1_4, 4 },
					{ Settings.Input.Timeline_SetGridDivision_1_5, 5 },
					{ Settings.Input.Timeline_SetGridDivision_1_6, 6 },
					{ Settings.Input.Timeline_SetGridDivision_1_7, 7 },
					{ Settings.Input.Timeline_SetGridDivision_1_8, 8 },
					{ Settings.Input.Timeline_SetGridDivision_1_9, 9 },
					{ Settings.Input.Timeline_SetGridDivision_1_10, 10 },
					{ Settings.Input.Timeline_SetGridDivision_1_12, 12 },
					{ Settings.Input.Timeline_SetGridDivision_1_14, 14 },
					{ Settings.Input.Timeline_SetGridDivision_1_16, 16 },
					{ Settings.Input.Timeline_SetGridDivision_1_18, 18 },
					{ Settings.Input.Timeline_SetGridDivision_1_20, 20 },
					{ Settings.Input.Timeline_SetGridDivision_1_24, 24 },
					{ Settings.Input.Timeline_SetGridDivision_1_28, 28 },
					{ Settings.Input.Timeline_SetGridDivision_1_32, 32 },
					{ Settings.Input.Timeline_SetGridDivision_1_36, 36 },
					{ Settings.Input.Timeline_SetGridDivision_1_40, 40 },
					{ Settings.Input.Timeline_SetGridDivision_1_48, 48 },
					{ Settings.Input.Timeline_SetGridDivision_1_64, 64 },
					{ Settings.Input.Timeline_SetGridDivision_1_96, 96 },
					{ Settings.Input.Timeline_SetGridDivision_1_192, 192 },
				};

				for (const auto& binding : allBindings)
				{
					if (Gui::IsAnyPressed(*binding.V, false))
						CurrentGridBarDivision = binding.BarDivision;
				}
			}

			// NOTE: Playback speed controls
			if (hasTimelineOrGamePreviewFocus)
			{
				if (const auto& io = Gui::GetIO(); !io.KeyCtrl)
				{
					const auto& step = io.KeyAlt ? Settings.General.PlaybackSpeedStepPrecisePercent
						: io.KeyShift ? Settings.General.PlaybackSpeedStepRoughPercent
						: Settings.General.PlaybackSpeedStepPercent;
					const f32 stepPercent = (std::isfinite(step.Value) && step.Value > 0) ? step.Value : step.Default;

					const f32 currentPlaybackSpeed = context.GetPlaybackSpeed();
					f32 closetPlaybackSpeedIndex = std::round(ToPercent(currentPlaybackSpeed)) / stepPercent;

					if (Gui::IsAnyPressed(*Settings.Input.Timeline_IncreasePlaybackSpeed, true, InputModifierBehavior::Relaxed)) {
						Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
						Gui::SetKeyOwner(ImGuiKey_ModShift, Gui::GetItemID());
						context.SetPlaybackSpeed(FromPercent(stepPercent * (std::floor(closetPlaybackSpeedIndex) + 1)));
					}
					if (Gui::IsAnyPressed(*Settings.Input.Timeline_DecreasePlaybackSpeed, true, InputModifierBehavior::Relaxed)) {
						Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
						Gui::SetKeyOwner(ImGuiKey_ModShift, Gui::GetItemID());
						context.SetPlaybackSpeed(FromPercent(stepPercent * (std::ceil(closetPlaybackSpeedIndex) - 1)));
					}
				}

				if (Gui::IsAnyPressed(*Settings.Input.Timeline_SetPlaybackSpeed_100, false)) context.SetPlaybackSpeed(FromPercent(100.0f));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_SetPlaybackSpeed_75, false)) context.SetPlaybackSpeed(FromPercent(75.0f));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_SetPlaybackSpeed_50, false)) context.SetPlaybackSpeed(FromPercent(50.0f));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_SetPlaybackSpeed_25, false)) context.SetPlaybackSpeed(FromPercent(25.0f));
			}

			if (hasTimelineOrGamePreviewFocus && Gui::IsAnyPressed(*Settings.Input.Timeline_TogglePlayback, false, InputModifierBehavior::Relaxed))
			{
				if (context.GetIsPlayback())
				{
					context.SetIsPlayback(false);
					WorldSpaceCursorXAnimationCurrent = Camera.TimeToWorldSpaceX(context.GetCursorTime());
				}
				else
				{
					Audio::Engine.EnsureStreamRunning();
					const Beat cursorBeat = context.GetCursorBeat();
					PlayNoteSoundAndHitAnimationsAtBeat(context, cursorBeat);

					context.SetIsPlayback(true);
				}
			}

			auto updateNotePlacementBinding = [this, &context](const MultiInputBinding& inputBinding, NoteType noteTypeToInsert)
			{
				if (Gui::IsAnyPressed(inputBinding, false, InputModifierBehavior::Relaxed))
				{
					ChartCourse& course = *context.ChartSelectedCourse;
					if (Gui::GetIO().KeyShift && context.RangeSelection.IsActiveAndHasEnd())
					{
						const Beat first = RoundBeatToCurrentGrid(context.RangeSelection.GetMin());
						const Beat last = RoundBeatToCurrentGrid(context.RangeSelection.GetMax());
						const Beat beatPerNote = GetGridBeatSnap(CurrentGridBarDivision);
						std::vector<GenericListStructWithType> newNotesToAdd;
						for (Beat beat = first; beat <= last; beat += beatPerNote)
						{
							const auto route = context.EditableBranch(beat);
							if (!course.CanPlaceNote(route, beat, beat) || course.GetNotes(route).TryFindOverlappingBeat(beat, beat)) continue;
							auto& item = newNotesToAdd.emplace_back();
							item.List = NoteListForRoute(route);
							item.Value.POD.Note = {};
							item.Value.POD.Note.BeatTime = beat;
							item.Value.POD.Note.Type = noteTypeToInsert;
						}

						if (!newNotesToAdd.empty())
						{
							SetNotesWaveAnimationTimes(newNotesToAdd, (context.RangeSelection.Start < context.RangeSelection.End) ? +1 : -1);
							PlaySoundEffectTypeForNoteType(context, noteTypeToInsert, context.ActiveLane().GameTypeAt(GetBeat(newNotesToAdd.front())));
							context.Undo.Execute<Commands::AddMultipleGenericItems>(&course, std::move(newNotesToAdd));
						}
					}
					else
					{
						const b8 isPlayback = context.GetIsPlayback();
						const Beat cursorBeat = isPlayback ? RoundBeatToCurrentGrid(context.GetCursorBeat()) : FloorBeatToCurrentGrid(context.GetCursorBeat());

						const auto route = context.EditableBranch(cursorBeat);
						if (!course.CanPlaceNote(route, cursorBeat, cursorBeat)) return false;
						auto& notes = course.GetNotes(route);
						Note* existingNoteAtCursor = notes.TryFindOverlappingBeat(cursorBeat, cursorBeat);
						if (existingNoteAtCursor != nullptr)
						{
							const auto existingType = existingNoteAtCursor->Type;
							const auto game = context.ActiveLane().GameTypeAt(existingNoteAtCursor->BeatTime);
							if (existingNoteAtCursor->BeatTime == cursorBeat)
							{
								existingNoteAtCursor->ClickAnimationTimeRemaining = existingNoteAtCursor->ClickAnimationTimeDuration = NoteHitAnimationDuration;
								if (!isPlayback)
								{
									const bool sameHit = game == TJA::GameType::Konga
										? existingNoteAtCursor->Type == noteTypeToInsert
										: ToSmallNote(existingNoteAtCursor->Type) == ToSmallNote(noteTypeToInsert);
									if (sameHit || existingNoteAtCursor->BeatDuration > Beat::Zero())
									{
										TempDeletedNoteAnimationsBuffer.push_back(DeletedNoteAnimation { *existingNoteAtCursor, route, 0.0f });
										context.Undo.Execute<Commands::RemoveSingleNote>(&course, &notes, *existingNoteAtCursor);
									}
									else
									{
										context.Undo.Execute<Commands::ChangeSingleNoteType>(&course, &notes, Commands::ChangeSingleNoteType::Data { ArrayItToIndex(existingNoteAtCursor, &notes[0]), noteTypeToInsert });
										context.Undo.DisallowMergeForLastCommand();
									}
								}
							}
							PlaySoundEffectTypeForNoteType(context, isPlayback ? existingType : noteTypeToInsert, game);
						}
						else if (cursorBeat >= Beat::Zero())
						{
							Note newNote {};
							newNote.BeatTime = cursorBeat;
							newNote.Type = noteTypeToInsert;
							newNote.ClickAnimationTimeRemaining = newNote.ClickAnimationTimeDuration = NoteHitAnimationDuration;
							context.Undo.Execute<Commands::AddSingleNote>(&course, &notes, newNote);
							PlaySoundEffectTypeForNoteType(context, noteTypeToInsert, context.ActiveLane().GameTypeAt(cursorBeat));
						}
					}
					return true;
				}
				return false;
			};

			PlaceBalloonBindingDownLastFrame = PlaceBalloonBindingDownThisFrame;
			PlaceBalloonBindingDownThisFrame = hasTimelineOrGamePreviewFocus && Gui::IsAnyDown(*Settings.Input.Timeline_PlaceNoteBalloon, InputModifierBehavior::Relaxed);
			PlaceDrumrollBindingDownLastFrame = PlaceDrumrollBindingDownThisFrame;
			const bool rollPa = Gui::IsAnyDown(*Settings.Input.Timeline_PlaceNoteRollPa);
			const bool rollClap = Gui::IsAnyDown(*Settings.Input.Timeline_PlaceNoteRollClap);
			PlaceDrumrollBindingDownThisFrame = hasTimelineOrGamePreviewFocus && (rollPa || rollClap || Gui::IsAnyDown(*Settings.Input.Timeline_PlaceNoteDrumroll, InputModifierBehavior::Relaxed));
			if (hasTimelineOrGamePreviewFocus)
			{
				if (updateNotePlacementBinding(*Settings.Input.Timeline_PlaceNoteDon, ToBigNoteIf(NoteType::Don, Gui::GetIO().KeyAlt)))
					Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());
				if (updateNotePlacementBinding(*Settings.Input.Timeline_PlaceNoteKa, ToBigNoteIf(NoteType::Ka, Gui::GetIO().KeyAlt)))
					Gui::SetKeyOwner(ImGuiKey_ModAlt, Gui::GetItemID());

				if (PlaceBalloonBindingDownThisFrame || PlaceDrumrollBindingDownThisFrame)
				{
					const Beat cursorBeat = context.GetIsPlayback() ? RoundBeatToCurrentGrid(context.GetCursorBeat()) : FloorBeatToCurrentGrid(context.GetCursorBeat());
					LongNotePlacement.NoteType = rollPa ? NoteType::RollPa : rollClap ? NoteType::RollClap
						: ToBigNoteIf(PlaceBalloonBindingDownThisFrame ? NoteType::Balloon : NoteType::Drumroll, Gui::GetIO().KeyAlt);
					if (!LongNotePlacement.IsActive)
					{
						LongNotePlacement.IsActive = true;
						LongNotePlacement.CursorBeatHead = cursorBeat;
						PlaySoundEffectTypeForNoteType(context, LongNotePlacement.NoteType, context.ActiveLane().GameTypeAt(cursorBeat));
					}
					LongNotePlacement.CursorBeatTail = cursorBeat;
				}
			}
			else
			{
				LongNotePlacement = {};
			}

			auto placeLongNoteOnBindingRelease = [this, &context](NoteType longNoteType)
			{
				ChartCourse& course = *context.ChartSelectedCourse;
				const Beat minBeatAfter = LongNotePlacement.GetMin();
				const Beat maxBeat = LongNotePlacement.GetMax();
				const auto route = context.EditableBranch(minBeatAfter);
				if (!course.CanPlaceNote(route, minBeatAfter, maxBeat)) return;
				auto& notes = course.GetNotes(route);

				std::vector<Note> notesToRemove;
				for (const Note& existingNote : notes)
				{
					if (existingNote.GetStart() <= maxBeat && minBeatAfter <= existingNote.GetEnd() &&
						course.BranchAt(existingNote.GetStart()) == course.BranchAt(minBeatAfter))
						notesToRemove.push_back(existingNote);
				}

				Note newLongNote {};
				newLongNote.BeatTime = minBeatAfter;
				newLongNote.BeatDuration = (maxBeat - minBeatAfter);
				newLongNote.BalloonPopCount = IsBalloonNote(longNoteType) ? DefaultBalloonPopCount(newLongNote.BeatDuration, CurrentGridBarDivision) : 0;
				newLongNote.Type = longNoteType;
				newLongNote.ClickAnimationTimeRemaining = newLongNote.ClickAnimationTimeDuration = NoteHitAnimationDuration;
				context.Undo.Execute<Commands::AddSingleLongNote>(&course, &notes, newLongNote, std::move(notesToRemove));

				PlaySoundEffectTypeForNoteType(context, longNoteType, context.ActiveLane().GameTypeAt(minBeatAfter));
			};

			const b8 activeFocusedAndHasLength = hasTimelineOrGamePreviewFocus && LongNotePlacement.IsActive && (LongNotePlacement.CursorBeatHead != LongNotePlacement.CursorBeatTail);
			if (PlaceBalloonBindingDownLastFrame && !PlaceBalloonBindingDownThisFrame) { if (activeFocusedAndHasLength) placeLongNoteOnBindingRelease(LongNotePlacement.NoteType); LongNotePlacement = {}; }
			if (PlaceDrumrollBindingDownLastFrame && !PlaceDrumrollBindingDownThisFrame) { if (activeFocusedAndHasLength) placeLongNoteOnBindingRelease(LongNotePlacement.NoteType); LongNotePlacement = {}; }

			if (hasTimelineOrGamePreviewFocus)
			{
				TransformActionParam param {};
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_FlipNoteType, false)) ExecuteTransformAction(context, TransformAction::FlipNoteType, param);
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_ToggleNoteSize, false)) ExecuteTransformAction(context, TransformAction::ToggleNoteSize, param);

				// NOTE: tentatively use the same set of keybinds for item and range scale
				TransformAction scaleAction = context.RangeSelection.IsActiveAndHasEnd() ? TransformAction::ScaleRangeTime : TransformAction::ScaleItemTime;;
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_ExpandItemTime_2To1, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(2, 1));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_ExpandItemTime_3To2, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(3, 2));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_ExpandItemTime_4To3, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(4, 3));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_CompressItemTime_1To2, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(1, 2));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_CompressItemTime_2To3, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(2, 3));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_CompressItemTime_3To4, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(3, 4));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_CompressItemTime_0To1, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(0, 1));
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_QuantizeItemTime_1To1, false)) {
					// temporarily force quantizing
					auto wasQuantizing = *Settings.General.TransformScale_QuantizeToGrid;
					*Settings_Mutable.General.TransformScale_QuantizeToGrid = true;
					ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(1, 1));
					*Settings_Mutable.General.TransformScale_QuantizeToGrid = wasQuantizing;
				}
				if (Gui::IsAnyPressed(*Settings.Input.Timeline_ReverseItemTime_N1To1, false)) ExecuteTransformAction(context, scaleAction, param.SetTimeRatio(-1, 1));

				const MultiInputBinding* customBindings[] =
				{
					&*Settings.Input.Timeline_ScaleItemTime_CustomA, &*Settings.Input.Timeline_ScaleItemTime_CustomB, &*Settings.Input.Timeline_ScaleItemTime_CustomC,
					&*Settings.Input.Timeline_ScaleItemTime_CustomD, &*Settings.Input.Timeline_ScaleItemTime_CustomE, &*Settings.Input.Timeline_ScaleItemTime_CustomF,
				};

				for (size_t i = 0; i < ArrayCount(customBindings); i++)
				{
					if (i < Settings.General.CustomScaleRatios->size() && Gui::IsAnyPressed(*customBindings[i], false))
						ExecuteTransformAction(context, scaleAction, param.SetTimeRatio((*Settings.General.CustomScaleRatios)[i].TimeRatio));
				}
			}
		}

		if (hasTimelineOrGamePreviewFocus && Gui::IsAnyPressed(*Settings.Input.Timeline_ToggleMetronome))
		{
			Metronome.IsEnabled ^= true;
			if (!context.GetIsPlayback())
				context.SfxVoicePool.PlaySound(SoundEffectType::MetronomeBeat);
		}

		// NOTE: Playback preview sounds / metronome
		if (context.GetIsPlayback() && (PlaybackSoundsEnabled || Metronome.IsEnabled))
			UpdateTimelinePlaybackAndMetronomneSounds(context, PlaybackSoundsEnabled, Metronome);

		// NOTE: Mouse selection box
		{
			const TimelineRowLayout layout(Camera, ShowBranchRows);
			if (Regions.Content.IsHovered && Gui::IsMouseClicked(ImGuiMouseButton_Right))
			{
				BoxSelection.IsActive = true;
				BoxSelection.Action = GetBoxSelectionAction(Gui::GetIO());
				ItemOwnKeysForBoxSelectionAction(Gui::GetIO());
				BoxSelection.WorldSpaceRect.TL = BoxSelection.WorldSpaceRect.BR = layout.SelectionToWorld(ScreenToLocalSpace(Gui::GetMousePos()));
			}
			else if (BoxSelection.IsActive && Gui::IsMouseDown(ImGuiMouseButton_Right))
			{
				BoxSelection.WorldSpaceRect.BR = layout.SelectionToWorld(ScreenToLocalSpace(Gui::GetMousePos()));
				BoxSelection.Action = GetBoxSelectionAction(Gui::GetIO());
				ItemOwnKeysForBoxSelectionAction(Gui::GetIO());
			}
			else
			{
				if (BoxSelection.IsActive)
					BoxSelection.Action = GetBoxSelectionAction(Gui::GetIO());

				if (BoxSelection.IsActive && Gui::IsMouseReleased(ImGuiMouseButton_Right))
				{
					ItemOwnKeysForBoxSelectionAction(Gui::GetIO());

					static constexpr f32 minBoxSizeThreshold = 4.0f;
					Rect selection(layout.SelectionToLocal(BoxSelection.WorldSpaceRect.GetMin()), layout.SelectionToLocal(BoxSelection.WorldSpaceRect.GetMax()));
					// Keep the original anchor when a drag within the lower rows auto-scrolls past it.
					const b8 scrollingOnly = selection.TL.y >= layout.PinnedHeight;
					if (scrollingOnly)
						selection.TL.y = Camera.WorldToLocalSpace(BoxSelection.WorldSpaceRect.GetMin()).y;
					if (selection.GetWidth() >= minBoxSizeThreshold && selection.GetHeight() >= minBoxSizeThreshold)
					{
						const Time selectionTimeMin = Camera.WorldSpaceXToTime(BoxSelection.WorldSpaceRect.GetMin().x);
						const Time selectionTimeMax = Camera.WorldSpaceXToTime(BoxSelection.WorldSpaceRect.GetMax().x);
						const Beat selectionBeatMin = context.TimeToBeat(selectionTimeMin);
						const Beat selectionBeatMax = context.TimeToBeat(selectionTimeMax);

						ForEachTimelineItemRow(*this, context.ChartSelectedBranch, [&](const ForEachRowData& rowIt, GenericList list)
						{
							const b8 isNotesRow = IsNotesList(list);

							enum class XIntersectionTest : u8 { Tips, Full };
							enum class YIntersectionTest : u8 { Center, FullRow };
							const XIntersectionTest xIntersectionTest = IsNotesList(list) ? XIntersectionTest::Tips : XIntersectionTest::Full;
							const YIntersectionTest yIntersectionTest = (rowIt.RowType == TimelineRowType::BranchAreas || list == GenericList::GoGoRanges || list == GenericList::Lyrics || list == GenericList::JPOSScroll) ?
								YIntersectionTest::FullRow
								: YIntersectionTest::Center;

							const f32 top = scrollingOnly ? selection.TL.y : Max(selection.TL.y, rowIt.ClipTop);
							const f32 bottom = scrollingOnly ? selection.BR.y : Min(selection.BR.y, rowIt.ClipBottom);
							const f32 center = rowIt.LocalY + rowIt.LocalHeight * 0.5f;
							const b8 inSection = !scrollingOnly || rowIt.RowType > TimelineRowLayout::LastPinnedRow;
							const b8 isYInsideSelectionBox = inSection && top < bottom && (yIntersectionTest == YIntersectionTest::Center
								? (top <= center && center <= bottom)
								: (rowIt.LocalY < bottom && rowIt.LocalY + rowIt.LocalHeight > top));

							if (rowIt.RowType == TimelineRowType::BranchAreas)
							{
								for (auto& area : context.ChartSelectedCourse->Branches)
								{
									const bool inside = isYInsideSelectionBox && area.Start < area.End && area.Start < selectionBeatMax && area.End > selectionBeatMin;
									area.IsSelected = ApplySelection(BoxSelection.Action, area.IsSelected, inside);
								}
								if (isYInsideSelectionBox && context.ChartSelectedCourse->HasSelectedBranches()) context.FocusBranchInspector = true;
								return;
							}
							for (size_t i = 0; i < GetGenericListCount(*context.ChartSelectedCourse, list); i++)
							{
								Beat beatStart {}, beatDuration {};
								f32 timeDuration {};
								bool isSelected {};
								const b8 hasBeatStart = TryGet<GenericMember::Beat_Start>(*context.ChartSelectedCourse, list, i, beatStart);
								const b8 hasBeatDuration = TryGet<GenericMember::Beat_Duration>(*context.ChartSelectedCourse, list, i, beatDuration);
								const b8 hasTimeDuration = TryGet<GenericMember::F32_JPOSScrollDuration>(*context.ChartSelectedCourse, list, i, timeDuration);
								const b8 hasIsSelected = TryGet<GenericMember::B8_IsSelected>(*context.ChartSelectedCourse, list, i, isSelected);
								assert(hasBeatStart && hasIsSelected);
								if (isNotesRow && !IsNoteOnRow(context, rowIt.RowType, NoteRoute(list), beatStart)) continue;

								// Note: Ignore negative-length body
								const Beat beatMin = beatStart;
								const Beat beatMax = hasBeatDuration ? (beatStart + ClampBot(beatDuration, Beat::Zero())) : beatStart;
								b8 isXInsideSelectionBox;
								if (hasTimeDuration && timeDuration > 0) {
									const Time timeMax = context.BeatToTime(beatMin) + Time::FromSec(timeDuration);
									isXInsideSelectionBox = (((beatMin <= selectionBeatMax) && (timeMax >= selectionTimeMin))
										&& (!(xIntersectionTest == XIntersectionTest::Tips) || (beatMin >= selectionBeatMin) || (timeMax <= selectionTimeMax)));
								}
								else {
									isXInsideSelectionBox = (((beatMin <= selectionBeatMax) && (beatMax >= selectionBeatMin))
										&& (!(xIntersectionTest == XIntersectionTest::Tips) || (beatMin >= selectionBeatMin) || (beatMax <= selectionBeatMax)));
								}
								const b8 isInsideSelectionBox = isXInsideSelectionBox && isYInsideSelectionBox;

								isSelected = ApplySelection(BoxSelection.Action, isSelected, isInsideSelectionBox);
								TrySet<GenericMember::B8_IsSelected>(*context.ChartSelectedCourse, list, i, isSelected);
							}
						});
					}
				}

				BoxSelection.IsActive = false;
				BoxSelection.WorldSpaceRect.TL = BoxSelection.WorldSpaceRect.BR = vec2(0.0f);
			}

			// TODO: Animate notes when including them in selection box (?)
			if (BoxSelection.IsActive)
			{
				// BUG: Doesn't work perfectly (mostly with the scrollbar) but need to prevent other window widgets from being interactable
				Gui::SetActiveID(Gui::GetID(&BoxSelection), Gui::GetCurrentWindow());

				// NOTE: Auto scroll timeline if selection offscreen and mouse moved (similar to how it works in reaper)
				if (!Regions.Content.Contains(MousePosThisFrame))
				{
					const vec2 mouseDelta = (MousePosLastFrame - MousePosThisFrame);
					if (!ApproxmiatelySame(mouseDelta.x, 0.0f) || !ApproxmiatelySame(mouseDelta.y, 0.0f))
					{
						// TODO: Make global setting and adjust default value
						static constexpr f32 scrollSpeed = 3.0f; // 4.0f;

						// NOTE: Using the max axis feels more natural than the vector length
						const f32 mouseDistanceMoved = Max(Absolute(mouseDelta.x), Absolute(mouseDelta.y));
						const f32 scrollDirectionX = { (MousePosThisFrame.x < Regions.Content.TL.x) ? -1.0f : (MousePosThisFrame.x >= Regions.Content.BR.x) ? +1.0f : 0.0f };
						const f32 scrollDirectionY = { (MousePosThisFrame.y < Regions.Content.TL.y) ? -1.0f : (MousePosThisFrame.y >= Regions.Content.BR.y) ? +1.0f : 0.0f };
						Camera.PositionTarget.x = ClampBot(Min(TimelineCameraBaseScrollX, Camera.PositionTarget.x), Camera.PositionTarget.x + (scrollDirectionX * mouseDistanceMoved * scrollSpeed));
						Camera.PositionTarget.y += scrollDirectionY * mouseDistanceMoved * scrollSpeed;
					}
				}
			}
		}

		// restrict vertical scroll range
		Camera.PositionTarget.y = Clamp(Camera.PositionTarget.y, 0.0f, TimelineRowLayout(Camera, ShowBranchRows).MaxScroll(Regions.Content.GetHeight()));
	}

	void ChartTimeline::UpdateAllAnimationsAfterUserInput(ChartContext& context)
	{
		// BUG: Freaks out when zoomed in too far / the timeline is too long (16min song for example) float precision issue (?)
		Camera.UpdateAnimations();
		Gui::AnimateExponential(&context.SongWaveformFadeAnimationCurrent, context.SongWaveformFadeAnimationTarget, *Settings.Animation.TimelineWaveformFadeSpeed);
		Gui::AnimateExponential(&RangeSelectionExpansionAnimationCurrent, RangeSelectionExpansionAnimationTarget, *Settings.Animation.TimelineRangeSelectionExpansionSpeed);

		const f32 worldSpaceCursorXAnimationTarget = Camera.TimeToWorldSpaceX(context.GetCursorTime());
		Gui::AnimateExponential(&WorldSpaceCursorXAnimationCurrent, worldSpaceCursorXAnimationTarget, *Settings.Animation.TimelineWorldSpaceCursorXSpeed);

		for (auto& course : context.Chart.Courses)
		{
			const f32 elapsedAnimationTimeSec = Gui::DeltaTime();
			for (BranchType branch = {}; branch < BranchType::Count; IncrementEnum(branch))
			{
				for (Note& note : course->GetNotes(branch))
					note.ClickAnimationTimeRemaining = ClampBot(note.ClickAnimationTimeRemaining - elapsedAnimationTimeSec, 0.0f);
			}

			for (auto& area : course->Branches)
				Gui::AnimateExponential(&area.ExpansionAnimationCurrent, 1.0f, *Settings.Animation.TimelineGoGoRangeExpansionSpeed);
			for (auto& gogo : course->GoGoRanges)
				Gui::AnimateExponential(&gogo.ExpansionAnimationCurrent, gogo.ExpansionAnimationTarget, *Settings.Animation.TimelineGoGoRangeExpansionSpeed);
		}

		if (!TempDeletedNoteAnimationsBuffer.empty())
		{
			for (auto& data : TempDeletedNoteAnimationsBuffer)
				data.ElapsedTimeSec += Gui::DeltaTime();
			erase_remove_if(TempDeletedNoteAnimationsBuffer, [](auto& v) { return (v.ElapsedTimeSec >= NoteDeleteAnimationDuration); });
		}

		static constexpr f32 maxZoomLevelAtWhichToFadeOutGridBeatSnapLines = 0.5f;
		const f32 gridBeatSnapLineAnimationTarget = (Camera.ZoomCurrent.x <= maxZoomLevelAtWhichToFadeOutGridBeatSnapLines) ? 0.0f : 1.0f;
		Gui::AnimateExponential(&GridSnapLineAnimationCurrent, gridBeatSnapLineAnimationTarget, *Settings.Animation.TimelineGridSnapLineSpeed);
		GridSnapLineAnimationCurrent = Clamp(GridSnapLineAnimationCurrent, 0.0f, 1.0f);
	}

	void ChartTimeline::DrawAllAtEndOfFrame(ChartContext& context, const TimelineRegionDrawers& drawers)
	{
		if (!context.Gfx.IsAsyncLoading())
			context.Gfx.Rasterize(SprGroup::Timeline, GuiScaleFactorTarget);

		// HACK: Drawing outside the BeginChild() / EndChild() means the clipping rect has already been popped...
		// call PushClipRect() after calling the drawers function

		// Layer order from bottom to top:
		// [SideBarHeader (interactable)] -> [ScrollbarX (interactable)]
		// -> [Content.0] Base background and branch colors -> [ContentHeader.0] Demo start time marker
		// -> [ContentHeader.1 (interactable) + Content.0] Tempo map bar/beat lines and bar-index/time text
		// -> [Content.0] Grid snap beat lines -> [Content.0] Out of bounds darkening -> [ContentHeader.1 + Content.0] RangeSelect -> [Content.0] Background waveform
		// -> [SideBar (interactable) + Content.1 (interactable)] Row labels, lines and items
		// -> [Content.1] Background waveform overlay -> [ContentHeader.1 + Content.1] Cursor foreground -> [Content.1] Mouse selection box

		// To make interactable layers drawn within BeginChild() / EndChild():
		// Basically draw layers in order, but if a non-interactable layer requires the drawlist of a non-drawn region,
		// draw the interactable layer of the region right before it,
		// and assign channel 0 to all layers requiring this region but layered below the interactable layer of this region, or channel 1 otherwise

		// draw first to update status
		ImDrawList* DrawListSidebarHeader = nullptr;
		drawers.DrawTimelineSideBarHeader([&](ImDrawList* drawList)
		{
			DrawListSidebarHeader = drawList;

			// TODO: ...
			static constexpr f32 textAlpha = 0.5f;
			static constexpr f32 buttonAlpha = 0.35f;
			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
			Gui::PushStyleColor(ImGuiCol_Button, Gui::GetColorU32(ImGuiCol_Button, buttonAlpha));
			Gui::PushStyleColor(ImGuiCol_ButtonHovered, Gui::GetColorU32(ImGuiCol_ButtonHovered, buttonAlpha));
			Gui::PushStyleColor(ImGuiCol_ButtonActive, Gui::GetColorU32(ImGuiCol_ButtonActive, buttonAlpha));
			{
				const auto& style = Gui::GetStyle();

				ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, Gui::GetFrameHeight() - Gui::GetFontSize()));
				const vec2 perButtonSize = vec2(Gui::GetContentRegionAvail()) * vec2(1.0f / 3.0f, 1.0f);
				{
					Gui::SetNextItemWidth(perButtonSize.x);

					const Time cursorTimeOffset = (*Settings.General.DisplayTimeInSongSpace) ? -context.Chart.SongOffset : Time::Zero();
					Time displayTime = context.GetCursorTime() + cursorTimeOffset;
					const Time displayTimeMin = Min(cursorTimeOffset, Time::Zero());
					const Time displayTimeMax = context.GetUsedDurationFast() + cursorTimeOffset;

					b8 isOutOfRange = !((displayTime >= displayTimeMin) && (displayTime <= displayTimeMax));
					if (isOutOfRange)
						Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_TextDisabled));

					if (DragTimestamp("##DisplayTime", &displayTime, Time::FromSec(1), Time::Zero(), Time::Zero(), context.GetIsPlayback(), [&] { Regions.Window.IsFocused = false; })) {
						if (*Settings.General.DisplayTimeInSongSpace)
							context.SetCursorTime(displayTime + context.Chart.SongOffset);
						else
							context.SetCursorTime(displayTime);
						ScrollToTimelinePosition(Camera, Regions, context, context.GetCursorTime());
					}

					Gui::PopStyleColor(isOutOfRange);
				}
				Gui::SameLine(0.0f, 0.0f);
				{
					Gui::SetNextItemWidth(perButtonSize.x);
					b8 isStop = (context.GetPlaybackSpeed() == 0);
					if (isStop)
						Gui::PushStyleColor(ImGuiCol_Text, TimelineItemTextColorWarning);
					if (f32 percent = ToPercent(context.GetPlaybackSpeed()); Gui::DragFloat("##PlaybackSpeed", &percent, 1.0f, 0.0f, 0.0f, "%g%%"))
						context.SetPlaybackSpeed(FromPercent(percent));
					if (Gui::IsItemActiveAsInputText())
						Regions.Window.IsFocused = false; // prevent triggering hotkeys
					else if (Gui::IsItemHovered() || Gui::IsItemActive())
						Gui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
					Gui::PopStyleColor(isStop);
				}
				Gui::SameLine(0.0f, 0.0f);
				DrawGridBarDivision(perButtonSize.x);
				Gui::PopStyleVar();
			}
			Gui::PopStyleColor(3);
			Gui::PopFont();
		});
		DrawListSidebarHeader->PushClipRect(Regions.SidebarHeader.TL, Regions.SidebarHeader.BR);

		// draw first to update scroll position
		if (drawers.DrawTimelineContentScrollbarY)
		{
			drawers.DrawTimelineContentScrollbarY([&](ImDrawList* drawList)
			{
				ImS64 inOutScrollValue = static_cast<ImS64>(Camera.PositionCurrentScrollBar.y);
				const ImS64 inSizeAvail = static_cast<ImS64>(Regions.ContentScrollbarY.GetHeight());
				const ImS64 inContentSize = static_cast<ImS64>(TimelineRowLayout(Camera, ShowBranchRows).ScrollingHeight);
				if (Gui::ScrollbarEx(ImRect(Regions.ContentScrollbarY.TL, Regions.ContentScrollbarY.BR), Gui::GetID("ContentScrollbarY"), ImGuiAxis_Y,
					&inOutScrollValue, inSizeAvail, inContentSize, ImDrawFlags_RoundCornersNone))
				{
					Camera.PositionCurrentScrollBar.y = Camera.PositionTarget.y = static_cast<f32>(inOutScrollValue);
				}
			});
		}

		drawers.DrawTimelineContentScrollbarX([&](ImDrawList* drawList)
		{
			Gui::PushStyleColor(ImGuiCol_ScrollbarGrab, Gui::GetColorU32(ImGuiCol_ScrollbarGrab, 0.2f));
			Gui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, Gui::GetColorU32(ImGuiCol_ScrollbarGrabHovered, 0.2f));
			Gui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, Gui::GetColorU32(ImGuiCol_ScrollbarGrabActive, 0.2f));

			// NOTE: Waveform and cursor on top of scrollbar!
			{
				const Time cursorTime = context.GetCursorTime();
				const Time chartDuration = GetDisplayedTimelineDuration(Camera, Regions, context);
				const b8 isPlayback = context.GetIsPlayback();

				if (!context.SongWaveformL.IsEmpty())
					DrawTimelineScrollbarXWaveform(*this, Gui::GetWindowDrawList(), context.Chart.SongOffset, chartDuration, context.SongWaveformL, context.SongWaveformR, context.SongWaveformFadeAnimationCurrent);

				DrawTimelineScrollbarXMinimap(*this, Gui::GetWindowDrawList(), context.Preview(*context.ChartSelectedCourse, context.ChartSelectedBranch), BranchType::Normal, chartDuration);

				const f32 animatedCursorLocalSpaceX = TimeToScrollbarLocalSpaceXClamped(Camera.WorldSpaceXToTime(WorldSpaceCursorXAnimationCurrent), Regions, chartDuration);
				const f32 currentCursorLocalSpaceX = TimeToScrollbarLocalSpaceXClamped(cursorTime, Regions, chartDuration);
				const f32 cursorLocalSpaceX = isPlayback ? currentCursorLocalSpaceX : animatedCursorLocalSpaceX;

				// BUG: Drawn cursor doesn't perfectly line up on the left side with the scroll grab hand (?)
				Gui::GetWindowDrawList()->AddLine(
					LocalToScreenSpace_ScrollbarX(vec2(cursorLocalSpaceX, 2.0f)),
					LocalToScreenSpace_ScrollbarX(vec2(cursorLocalSpaceX, Regions.ContentScrollbarX.GetHeight() - 2.0f)),
					TimelineCursorColor);
			}

			// NOTE: Nice extra bit of user feedback
			if (IsCameraMouseGrabActive) Gui::PushStyleColor(ImGuiCol_ScrollbarGrab, Gui::GetStyleColorVec4(ImGuiCol_ScrollbarGrabHovered));

			const f32 localSpaceVisibleWidth = Regions.Content.GetWidth();
			const f32 localSpaceTimelineWidth = Camera.WorldToLocalSpaceScale(vec2(Camera.TimeToWorldSpaceX(GetDisplayedTimelineDuration(Camera, Regions, context)), 0.0f)).x + 2.0f;

			// BUG: Scrollbar should still be interactable while box selecting
			static constexpr ImS64 padding = 1;
			ImS64 inOutScrollValue = static_cast<ImS64>(Camera.PositionCurrentScrollBar.x - TimelineCameraBaseScrollX);
			const ImS64 scrollValueEnd = inOutScrollValue + localSpaceVisibleWidth;
			const ImS64 inContentSize = static_cast<ImS64>(localSpaceTimelineWidth);
			const ImS64 inSizeAvail = Clamp(scrollValueEnd, 0LL, inContentSize) - Clamp(inOutScrollValue, 0LL, inContentSize);
			if (Gui::ScrollbarEx(ImRect(Regions.ContentScrollbarX.TL, Regions.ContentScrollbarX.BR), Gui::GetID("ContentScrollbarX"), ImGuiAxis_X,
				&inOutScrollValue, inSizeAvail, inContentSize, ImDrawFlags_RoundCornersNone))
			{
				Camera.PositionCurrentScrollBar.x = Camera.PositionTarget.x = static_cast<f32>(inOutScrollValue) + TimelineCameraBaseScrollX;
			}

			if (IsCameraMouseGrabActive) Gui::PopStyleColor();
			Gui::PopStyleColor(3);
		});

		const b8 isPlayback = context.GetIsPlayback();
		const BeatAndTime cursorBeatAndTime = context.GetCursorBeatAndTime();
		const Time cursorTime = cursorBeatAndTime.Time;
		const Beat cursorBeat = cursorBeatAndTime.Beat;
		const Beat cursorBeatOnPlaybackStart = context.TimeToBeat(context.CursorTimeOnPlaybackStart);

		context.ElapsedProgramTimeSincePlaybackStarted = isPlayback ? context.ElapsedProgramTimeSincePlaybackStarted + Time::FromSec(Gui::DeltaTime()) : Time::Zero();
		context.ElapsedProgramTimeSincePlaybackStopped = !isPlayback ? context.ElapsedProgramTimeSincePlaybackStopped + Time::FromSec(Gui::DeltaTime()) : Time::Zero();
		const f32 animatedCursorLocalSpaceX = Camera.WorldToLocalSpace(vec2(WorldSpaceCursorXAnimationCurrent, 0.0f)).x;
		const f32 currentCursorLocalSpaceX = Camera.TimeToLocalSpaceX(cursorTime);

		const f32 cursorLocalSpaceX = isPlayback ? currentCursorLocalSpaceX : animatedCursorLocalSpaceX;
		const f32 cursorHeaderTriangleLocalSpaceX = cursorLocalSpaceX + 0.5f;

		// NOTE: Row labels, lines and items
		ImDrawList* DrawListSidebar = nullptr;
		ImDrawList* DrawListContent = nullptr;
		{
			const Time visibleTimeOverdraw = Camera.TimePerScreenPixel() * (Gui::GetFrameHeight() * 4.0f);
			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
			drawers.DrawTimelineSideBar([&](ImDrawList* drawList)
			{
				DrawListSidebar = drawList;
				DrawListSidebar->ChannelsSplit(2); // 0: background, 1: interactable objects and forground
				DrawListSidebar->ChannelsSetCurrent(1);
				// NOTE: Row label text
				DrawVisibleTimelineRows(*this, context.ChartSelectedBranch, Regions.Sidebar, Gui::GetColorU32(ImGuiCol_Separator, 0.35f), [&](const ForEachRowData& rowIt)
				{
					const vec2 rowTopLeft = LocalToScreenSpace_Sidebar(vec2(0.0f, rowIt.LocalY));
					const f32 textHeight = Gui::GetFontSize();
					const vec2 screenSpaceTextPosition = rowTopLeft + vec2((Gui::GetStyle().FramePadding.x * 2.0f), Floor((rowIt.LocalHeight * 0.5f) - (textHeight * 0.5f)));

					Gui::DisableFontPixelSnap(true);


					Gui::SetCursorScreenPos(screenSpaceTextPosition);

					Gui::TextEx(Gui::StringViewStart(rowIt.Label), Gui::StringViewEnd(rowIt.Label));
					const auto type = TimelineRowToBranchType(rowIt.RowType);
					if (ShowBranchRows && (type != BranchType::Count || rowIt.RowType == TimelineRowType::Notes))
					{
						const bool pinned = rowIt.RowType == TimelineRowType::Notes;
						const auto route = pinned ? context.ChartSelectedBranch : type;
						const u32 tint = BranchLaneTint[EnumToIndex(route)] | IM_COL32_A_MASK;
						const auto end = rowTopLeft + vec2(Regions.Sidebar.GetWidth(), rowIt.LocalHeight);
						DrawListSidebar->AddRectFilled(vec2(end.x - GuiScale(4.0f), rowTopLeft.y), end, tint);
						if (pinned)
						{
							const auto* name = BranchNames[EnumToIndex(route)];
							const float left = end.x - Gui::CalcTextSize(name).x - GuiScale(12.0f);
							if (left > Gui::GetItemRectMax().x + GuiScale(4.0f)) DrawListSidebar->AddText(vec2(left, screenSpaceTextPosition.y), Gui::GetColorU32(ImGuiCol_Text), name);
						}
						else
						{
							Gui::SetCursorScreenPos(rowTopLeft);
							if (Gui::InvisibleButton(rowIt.Label.data(), vec2(Regions.Sidebar.GetWidth(), rowIt.LocalHeight)))
								context.SetSelectedChart(context.ChartSelectedCourse, route);
							if (Gui::IsItemHovered())
							{
								Gui::SetMouseCursor(ImGuiMouseCursor_Hand);
								DrawListSidebar->AddRectFilled(rowTopLeft, end, tint & IM_COL32(255, 255, 255, 42));
								Gui::SetItemTooltip("Edit %s on the pinned Notes row (Ctrl+%d).", BranchNames[EnumToIndex(route)], 1 + static_cast<int>(route));
							}
						}
					}

					switch (rowIt.RowType) {
					default:
						break;
					case TimelineRowType::ScrollSpeed:
						{
							Gui::SameLine();
							vec2 padding = Gui::GetStyle().FramePadding;
							Gui::SetCursorScreenPos(vec2{ Gui::GetCursorScreenPos().x, rowTopLeft.y + padding.y });
							Gui::SetNextItemWidth(Gui::GetContentRegionAvail().x - padding.x);
							Gui::ComboEnum("##ScrollSpeedViewType", &context.Chart.ScrollSpeedViewType, strScrollSpeedViewType);

							Gui::SetItemTooltip(UI_Str("EVENT_SCROLL_SPEED_VIEW_TOOLTIP"));
						}
						break;
					case TimelineRowType::JPOSScroll:
						{
							Gui::SameLine();
							vec2 padding = Gui::GetStyle().FramePadding;
							Gui::SetCursorScreenPos(vec2{ Gui::GetCursorScreenPos().x, rowTopLeft.y + padding.y });
							Gui::SetNextItemWidth(Gui::GetContentRegionAvail().x - padding.x);
							Gui::ComboEnum("##ScrollDistance4BeatsType", &context.Chart.ScrollDistance4BeatsType, strScrollDistanceViewType);

							Gui::SetItemTooltip(UI_Str("EVENT_SCROLL_DISTANCE_4_BEATS_TOOLTIP"));
						}
						break;
					}

					Gui::DisableFontPixelSnap(false);
				});

				// Use the space beside the horizontal scrollbar so the buttons never cover a row.
				if (drawers.DrawTimelineContentScrollbarY)
				{
					const TimelineRowLayout layout(Camera, ShowBranchRows);
					const f32 maxScroll = layout.MaxScroll(Regions.Content.GetHeight());
					const f32 halfHeight = Regions.ContentScrollbarX.GetHeight() * 0.5f;
					const vec2 buttonSize(Regions.Sidebar.GetWidth() - 2.0f, halfHeight - 2.0f);

					Gui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
					for (auto direction : { ImGuiDir_Up, ImGuiDir_Down })
					{
						const bool up = direction == ImGuiDir_Up;
						const f32 target = Clamp(Camera.PositionTarget.y + (up ? -layout.RowHeight : layout.RowHeight), 0.0f, maxScroll);
						Gui::SetCursorScreenPos(vec2(Regions.Sidebar.TL.x + 1.0f, Regions.Content.BR.y + (up ? 0.0f : halfHeight) + 1.0f));
						Gui::BeginDisabled(target == Camera.PositionTarget.y);
						if (Gui::ArrowButtonEx(up ? "##ScrollRowsUp" : "##ScrollRowsDown", direction, buttonSize))
							Camera.PositionTarget.y = target;
						Gui::EndDisabled();
					}
					Gui::PopItemFlag();
				}
			});
			DrawListSidebar->PushClipRect(Regions.Sidebar.TL, Regions.Sidebar.BR);

			drawers.DrawTimelineContent([&](ImDrawList* drawList)
			{
				DrawListContent = drawList;
				const DrawTimelineContentItemRowParam rowParam = { *this, context, DrawListContent, GetMinMaxVisibleTime(visibleTimeOverdraw), isPlayback, cursorTime, cursorBeatOnPlaybackStart };
				// Paint the base and route colors before the grid, selections and waveform.
				DrawListContent->AddRectFilled(Regions.Content.TL + vec2(1.0f), Regions.Content.BR - vec2(1.0f), TimelineBackgroundColor);
				DrawListContent->ChannelsSplit(2); // 0: background, 1: interactable objects and foreground
				DrawListContent->ChannelsSetCurrent(1);
				DrawVisibleTimelineRows(*this, context.ChartSelectedBranch, Regions.Content, TimelineHorizontalRowLineColor, [&](const ForEachRowData& rowIt)
				{
					switch (rowIt.RowType)
					{
					case TimelineRowType::BranchCommands:
					case TimelineRowType::BranchAreas:
						DrawBranchRow(rowParam, rowIt);
						break;
					case TimelineRowType::Notes:
					case TimelineRowType::Notes_Normal:
					case TimelineRowType::Notes_Expert:
					case TimelineRowType::Notes_Master:
						if (ShowBranchRows)
						{
							DrawListContent->ChannelsSetCurrent(0);
							DrawBranchRow(rowParam, rowIt);
							DrawListContent->ChannelsSetCurrent(1);
						}
						ForEachRowList(rowIt.RowType, context.ChartSelectedBranch, [&](GenericList list)
						{
							const auto source = NoteRoute(list);
							DrawTimelineContentItemRowT<Note, TimelineRowType::Notes>(rowParam, rowIt, context.ChartSelectedCourse->GetNotes(source), source);
						});
						break;
					case TimelineRowType::Tempo: DrawTimelineContentItemRowT<TempoChange, TimelineRowType::Tempo>(rowParam, rowIt, context.ActiveLane().TempoMap.Tempo); break;
					case TimelineRowType::TimeSignature: DrawTimelineContentItemRowT<TimeSignatureChange, TimelineRowType::TimeSignature>(rowParam, rowIt, context.ActiveLane().TempoMap.Signature); break;
					case TimelineRowType::ScrollSpeed: DrawTimelineContentItemRowT<ScrollChange, TimelineRowType::ScrollSpeed>(rowParam, rowIt, context.ActiveLane().ScrollChanges); break;
					case TimelineRowType::BarLineVisibility: DrawTimelineContentItemRowT<BarLineChange, TimelineRowType::BarLineVisibility>(rowParam, rowIt, context.ActiveLane().BarLineChanges); break;
					case TimelineRowType::GoGoTime: DrawTimelineContentItemRowT<GoGoRange, TimelineRowType::GoGoTime>(rowParam, rowIt, context.ActiveLane().GoGoRanges); break;
					case TimelineRowType::Lyrics: DrawTimelineContentItemRowT<LyricChange, TimelineRowType::Lyrics>(rowParam, rowIt, context.ActiveLane().Lyrics); break;
					case TimelineRowType::GameType: DrawTimelineContentItemRowT<GameTypeChange, TimelineRowType::GameType>(rowParam, rowIt, context.ActiveLane().GameTypeChanges); break;
					case TimelineRowType::ScrollType: DrawTimelineContentItemRowT<ScrollType, TimelineRowType::ScrollType>(rowParam, rowIt, context.ActiveLane().ScrollTypes); break;
					case TimelineRowType::HiSpeed: DrawTimelineContentItemRowT<HiSpeedChange, TimelineRowType::HiSpeed>(rowParam, rowIt, context.ActiveLane().TempoMap.HiSpeed); break;
					case TimelineRowType::JPOSScroll: DrawTimelineContentItemRowT<JPOSScrollChange, TimelineRowType::JPOSScroll>(rowParam, rowIt, context.ActiveLane().JPOSScrollChanges); break;
					case TimelineRowType::Sudden: DrawTimelineContentItemRowT<SuddenChange, TimelineRowType::Sudden>(rowParam, rowIt, context.ActiveLane().SuddenChanges); break;
					default: { assert(!"Missing TimelineRowType switch case"); } break;
					}
				});
			});
			DrawListContent->PushClipRect(Regions.Content.TL, Regions.Content.BR);
			Gui::PopFont();
		}

		// NOTE: Bar Line Drag Logic
		if (BarLineDrag.IsActive)
		{
			if (!Gui::IsMouseDown(ImGuiMouseButton_Left))
			{
				BarLineDrag.IsActive = false;
			}
			else if (auto* bpmEvent = context.ActiveLane().TempoMap.Tempo.TryFindExactAtBeat(BarLineDrag.TempoEventBeat))
			{
				const Time targetTime = Camera.LocalSpaceXToTime(ScreenToLocalSpace(Gui::GetMousePos()).x);
				const Time bpmStartTime = context.ActiveLane().TempoMap.BeatToTime(bpmEvent->Beat);
				const Time timeDelta = targetTime - bpmStartTime;
				const Beat beatDelta = BarLineDrag.BarBeat - bpmEvent->Beat;

				if (abs(timeDelta.Seconds) >= 0.001 && beatDelta != Beat::Zero())
				{
					const f64 beats = beatDelta.BeatsFraction();
					Tempo newTempo = Tempo(f32(beats * 60.0 / timeDelta.Seconds));
					newTempo.BPM = Clamp(newTempo.BPM, MinBPM, MaxBPM);
					if (context.ChartSelectedCourse->BranchAt(bpmEvent->Beat))
					{
						TJA::ParsedChartCommand cmd { TJA::ParsedChartCommandType::ChangeTempo };
						cmd.Param.ChangeTempo.Value = newTempo;
						context.EditBranchCommand(bpmEvent->Beat, cmd, false);
					}
					else if (context.ChartSelectedCourse->TempoMap.Tempo.TryFindExactAtBeat(bpmEvent->Beat))
						context.Undo.Execute<Commands::UpdateTempoChange>(context.ChartSelectedCourse, &context.ChartSelectedCourse->TempoMap, TempoChange(bpmEvent->Beat, newTempo));
					else
						context.Undo.Execute<Commands::AddTempoChange>(context.ChartSelectedCourse, &context.ChartSelectedCourse->TempoMap, TempoChange(bpmEvent->Beat, newTempo));
				}
			}
		}

		// NOTE: Tempo map bar/beat lines and bar-index/time text
		ImDrawList* DrawListContentHeader = nullptr;
		drawers.DrawTimelineContentHeader([&](ImDrawList* drawList)
		{
			DrawListContentHeader = drawList;
			DrawListContentHeader->ChannelsSplit(2); // 0: background, 1: interactable objects and forground

			DrawListContentHeader->ChannelsSetCurrent(1);
			DrawListContent->ChannelsSetCurrent(0);

			const f32 screenSpaceTimeTextWidth = Gui::CalcTextSize(Time::Zero().ToString()).x;
			vec2 lastDrawnScreenSpaceTextTL = vec2(F32Min);

			const vec2 screenSpaceTextOffsetBarIndex = GuiScale(vec2(4.0f, 1.0f));
			const vec2 screenSpaceTextOffsetBarTime = GuiScale(vec2(4.0f, 13.0f));

			const b8 displayTimeInSongSpace = (*Settings.General.DisplayTimeInSongSpace && Absolute(context.Chart.SongOffset.ToMS()) > 0.5);
			const Time timeLabelDisplayOffset = displayTimeInSongSpace ? -context.Chart.SongOffset : Time::Zero();

			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
			const Time visibleTimeOverdraw = Camera.TimePerScreenPixel() * (Gui::CalcTextSize("00:00.000").x + Gui::GetFrameHeight());
			ForEachTimelineVisibleGridLine(*this, context, visibleTimeOverdraw, [&](const ForEachGridLineData& gridIt)
			{
				const u32 lineColor = (gridIt.IsBar && !gridIt.IsEndOfChart) ? TimelineGridBarLineColor : TimelineGridBeatLineColor;

				const vec2 screenSpaceTL = LocalToScreenSpace(vec2(Camera.TimeToLocalSpaceX(gridIt.Time), 0.0f));
				DrawListContent->AddLine(screenSpaceTL, screenSpaceTL + vec2(0.0f, Regions.Content.GetHeight()), lineColor);

				const vec2 headerScreenSpaceTL = LocalToScreenSpace_ContentHeader(vec2(Camera.TimeToLocalSpaceX(gridIt.Time), 0.0f));
				DrawListContentHeader->AddLine(headerScreenSpaceTL, headerScreenSpaceTL + vec2(0.0f, Regions.ContentHeader.GetHeight()), lineColor);

				// HACK: Try to prevent overlapping text for the very last grid line at least
				//if (!ApproxmiatelySame(gridIt.Time.Seconds, context.GetDurationOrDefault().Seconds) && (lastDrawnScreenSpaceTextTL.x + screenSpaceTimeTextWidth) > headerScreenSpaceTL.x)
				{
					// TODO: Fix overlapping text when zoomed out really far (while still keeping the grid lines)
					if (gridIt.IsBar)
					{
						// Too easy to misdrag; only allow dragging on header
						b8 isHoveredForDrag = false;
						if (!BarLineDrag.IsActive && SelectedItemDrag.ActiveTarget == EDragTarget::None && !IsCameraMouseGrabActive && Regions.ContentHeader.IsHovered)
						{
							if (Gui::GetIO().KeyCtrl)
							{
								const f32 dist = Absolute(Gui::GetMousePos().x - screenSpaceTL.x);
								if (dist < GuiScale(6.0f))
								{
									isHoveredForDrag = true;
									Gui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
									if (Gui::IsMouseClicked(ImGuiMouseButton_Left))
									{
										if (auto* bpmEvent = context.ActiveLane().TempoMap.Tempo.TryFindLastAtBeat<false>(gridIt.Beat))
										{
											BarLineDrag.IsActive = true;
											BarLineDrag.BarBeat = gridIt.Beat;
											BarLineDrag.TempoEventBeat = bpmEvent->Beat;
										}
									}
								}
							}
						}

						if (isHoveredForDrag || (BarLineDrag.IsActive && BarLineDrag.BarBeat == gridIt.Beat))
						{
							static constexpr f32 highlightThickness = 3.0f;
							DrawListContent->AddLine(screenSpaceTL, screenSpaceTL + vec2(0.0f, Regions.Content.GetHeight()), TimelineSelectedItemLineColor, highlightThickness);
							DrawListContentHeader->AddLine(headerScreenSpaceTL, headerScreenSpaceTL + vec2(0.0f, Regions.ContentHeader.GetHeight()), TimelineSelectedItemLineColor, highlightThickness);
						}

						Gui::DisableFontPixelSnap(true);

						char buffer[32];
						auto colorKey = gridIt.IsEndOfChart ? ImGuiCol_TextDisabled : ImGuiCol_Text;
						f32 timeAlphaMul = gridIt.IsEndOfChart ? 0.75f : 0.5f; // prevent too dark if in disable color
						Gui::AddTextWithDropShadow(DrawListContentHeader, headerScreenSpaceTL + screenSpaceTextOffsetBarIndex, Gui::GetColorU32(colorKey),
							std::string_view(buffer, sprintf_s(buffer, "%d", gridIt.BarIndex)));
						Gui::AddTextWithDropShadow(DrawListContentHeader, headerScreenSpaceTL + screenSpaceTextOffsetBarTime, Gui::GetColorU32(colorKey, timeAlphaMul),
							(gridIt.Time + timeLabelDisplayOffset).ToString());

						lastDrawnScreenSpaceTextTL = headerScreenSpaceTL;
						Gui::DisableFontPixelSnap(false);
					}
				}
			});
			Gui::PopFont();
		});
		DrawListContentHeader->PushClipRect(Regions.ContentHeader.TL, Regions.ContentHeader.BR);

		// NOTE: Demo start time marker
		{
			DrawListContentHeader->ChannelsSetCurrent(0);
			if (context.Chart.SongDemoStartTime > Time::Zero())
			{
				const Time songDemoStartTimeChartSpace = context.Chart.SongDemoStartTime + context.Chart.SongOffset;
				const f32 songDemoStartTimeLocalSpaceX = Camera.TimeToLocalSpaceX(songDemoStartTimeChartSpace);

				const vec2 headerScreenSpaceTL = LocalToScreenSpace_ContentHeader(vec2(songDemoStartTimeLocalSpaceX, 0.0f));
				const vec2 triangle[3]
				{
					headerScreenSpaceTL + vec2(0.0f, Regions.ContentHeader.GetHeight() - GuiScale(TimelineSongDemoStartMarkerHeight)),
					headerScreenSpaceTL + vec2(GuiScale(TimelineSongDemoStartMarkerWidth), Regions.ContentHeader.GetHeight()),
					headerScreenSpaceTL + vec2(0.0f, Regions.ContentHeader.GetHeight()),
				};

				DrawListContentHeader->AddTriangleFilled(triangle[0], triangle[1], triangle[2], TimelineSongDemoStartMarkerColorFill);
				DrawListContentHeader->AddTriangle(triangle[0], triangle[1], triangle[2], TimelineSongDemoStartMarkerColorBorder);
			}
		}

		// NOTE: Grid snap beat lines
		{
			if (GridSnapLineAnimationCurrent > 0.0f)
			{
				DrawListContent->ChannelsSetCurrent(0);

				const auto minMaxVisibleTime = GetMinMaxVisibleTime();
				const Beat gridBeatSnap = GetGridBeatSnap(CurrentGridBarDivision);
				const Beat minVisibleBeat = FloorBeatToGrid(context.TimeToBeat(minMaxVisibleTime.Min), gridBeatSnap) - gridBeatSnap;
				const Beat maxVisibleBeat = CeilBeatToGrid(context.TimeToBeat(minMaxVisibleTime.Max), gridBeatSnap) + gridBeatSnap;

				const u32 gridColorHex = IsTupletBarDivision(CurrentGridBarDivision)
					? TimelineGridSnapTupletLineColor
					: IsQuintupletBarDivision(CurrentGridBarDivision)
					? TimelineGridSnapQuintupletLineColor
					: IsSeptupletBarDivision(CurrentGridBarDivision)
					? TimelineGridSnapSeptupletLineColor
					: TimelineGridSnapLineColor
					;


				const u32 gridSnapLineColor = Gui::ColorU32WithAlpha(
					gridColorHex,
					GridSnapLineAnimationCurrent);
				const Beat first = Max(minVisibleBeat, Beat::Zero());
				const CourseBeatRange range = context.GetUsedBeatRangeFast();
				const Beat last = Min(maxVisibleBeat, range.End());
				// Skip subpixel grid lines without changing the snapping step.
				const i32 lineBudget = Max(1, static_cast<i32>(Regions.Content.GetWidth()) * 2);
				const i64 stride = Max<i64>(1, i64((last - first) / gridBeatSnap) / lineBudget + 1);
				for (Beat beatIt = first; beatIt <= last && range.Contains(beatIt); beatIt += gridBeatSnap * stride)
				{
					const vec2 screenSpaceTL = LocalToScreenSpace(vec2(Camera.TimeToLocalSpaceX(context.BeatToTime(beatIt)), 0.0f));
					DrawListContent->AddLine(screenSpaceTL, screenSpaceTL + vec2(0.0f, Regions.Content.GetHeight()), gridSnapLineColor);
				}
			}
		}

		// NOTE: Out of bounds darkening
		{
			DrawListContent->ChannelsSetCurrent(0);

			const Time gridTimeMin = ClampTop(context.Chart.SongOffset, Time::Zero()), gridTimeMax = context.GetUsedDurationFast();
			const f32 localSpaceMinL = Clamp(Camera.WorldToLocalSpace(vec2(Camera.TimeToWorldSpaceX(gridTimeMin), 0.0f)).x, 0.0f, Regions.Content.GetWidth());
			const f32 localSpaceMaxR = Clamp(Camera.WorldToLocalSpace(vec2(Camera.TimeToWorldSpaceX(gridTimeMax), 0.0f)).x, 0.0f, Regions.Content.GetWidth());

			const Rect screenSpaceRectL = Rect(Regions.Content.TL, vec2(LocalToScreenSpace(vec2(localSpaceMinL, 0.0f)).x, Regions.Content.BR.y));
			const Rect screenSpaceRectR = Rect(vec2(LocalToScreenSpace(vec2(localSpaceMaxR, 0.0f)).x, Regions.Content.TL.y), Regions.Content.BR);

			if (screenSpaceRectL.GetWidth() > 0.0f) DrawListContent->AddRectFilled(screenSpaceRectL.TL, screenSpaceRectL.BR, TimelineOutOfBoundsDimColor);
			if (screenSpaceRectR.GetWidth() > 0.0f) DrawListContent->AddRectFilled(screenSpaceRectR.TL, screenSpaceRectR.BR, TimelineOutOfBoundsDimColor);
		}

		// NOTE: Range selection rect
		if (context.RangeSelection.IsActive)
		{
			DrawListContentHeader->ChannelsSetCurrent(1);
			DrawListContent->ChannelsSetCurrent(0);

			vec2 localTL = vec2(Camera.TimeToLocalSpaceX(context.BeatToTime(context.RangeSelection.Start)), 1.0f);
			vec2 localBR = vec2(Camera.TimeToLocalSpaceX(context.BeatToTime(context.RangeSelection.End)), Regions.Content.GetHeight() - 1.0f);
			localBR.x = LerpClamped(localTL.x, localBR.x, RangeSelectionExpansionAnimationCurrent);
			const vec2 screenSpaceTL = LocalToScreenSpace(localTL) + vec2(!context.RangeSelection.HasEnd ? -1.0f : 0.0f, 0.0f);
			const vec2 screenSpaceBR = LocalToScreenSpace(localBR) + vec2(!context.RangeSelection.HasEnd ? +1.0f : 0.0f, 0.0f);

			if ((TimelineRangeSelectionHeaderHighlightColor & IM_COL32_A_MASK) > 0)
			{
				const f32 headerHighlightRectHeight = GuiScale(3.0f);
				const Rect headerHighlightRect = Rect(
					LocalToScreenSpace_ContentHeader(vec2(localTL.x, Regions.ContentHeader.GetHeight() - headerHighlightRectHeight)),
					LocalToScreenSpace_ContentHeader(vec2(localBR.x, Regions.ContentHeader.GetHeight() + 2.0f)));

				DrawListContentHeader->AddRectFilled(headerHighlightRect.TL, headerHighlightRect.BR, TimelineRangeSelectionHeaderHighlightColor);
				DrawListContentHeader->AddRect(headerHighlightRect.TL, headerHighlightRect.BR, TimelineRangeSelectionBorderColor);
			}

			DrawListContent->AddRectFilled(screenSpaceTL, screenSpaceBR, TimelineRangeSelectionBackgroundColor);
			DrawListContent->AddRect(screenSpaceTL, screenSpaceBR, TimelineRangeSelectionBorderColor);
		}

		// NOTE: Background waveform
		if (TimelineWaveformDrawOrder == WaveformDrawOrder::Background && !context.SongWaveformL.IsEmpty()) {
			DrawListContent->ChannelsSetCurrent(0);
			DrawTimelineContentWaveform(*this, DrawListContent, context.Chart.SongOffset, context.SongWaveformL, context.SongWaveformR, context.SongWaveformFadeAnimationCurrent);
		}

		// NOTE: Background waveform overlay
		if (TimelineWaveformDrawOrder == WaveformDrawOrder::Foreground && !context.SongWaveformL.IsEmpty()) {
			DrawListContent->ChannelsSetCurrent(1);
			DrawTimelineContentWaveform(*this, DrawListContent, context.Chart.SongOffset, context.SongWaveformL, context.SongWaveformR, context.SongWaveformFadeAnimationCurrent);
		}

		// NOTE: Cursor foreground
		{
			DrawListContent->ChannelsSetCurrent(1);
			DrawListContentHeader->ChannelsSetCurrent(1);

			const f32 cursorWidth = GuiScale(TimelineCursorHeadWidth);
			const f32 cursorHeight = GuiScale(TimelineCursorHeadHeight);

			// TODO: Maybe animate between triangle and something else depending on isPlayback (?)
			DrawListContentHeader->AddTriangleFilled(
				LocalToScreenSpace_ContentHeader(vec2(cursorHeaderTriangleLocalSpaceX - cursorWidth, 0.0f)),
				LocalToScreenSpace_ContentHeader(vec2(cursorHeaderTriangleLocalSpaceX + cursorWidth, 0.0f)),
				LocalToScreenSpace_ContentHeader(vec2(cursorHeaderTriangleLocalSpaceX, cursorHeight)), TimelineCursorColor);
			DrawListContentHeader->AddLine(
				LocalToScreenSpace_ContentHeader(vec2(cursorLocalSpaceX, cursorHeight)),
				LocalToScreenSpace_ContentHeader(vec2(cursorLocalSpaceX, Regions.ContentHeader.GetHeight())), TimelineCursorColor);

			// TODO: Maybe draw different cursor color or "type" depending on grid snap (?) (see "ArrowVortex/assets/icons snap.png")
			DrawListContent->AddLine(
				LocalToScreenSpace(vec2(cursorLocalSpaceX, 0.0f)),
				LocalToScreenSpace(vec2(cursorLocalSpaceX, Regions.Content.GetHeight())), TimelineCursorColor);

			// NOTE: Immediately draw destination cursor line for better responsiveness
			if (!isPlayback && !ApproxmiatelySame(animatedCursorLocalSpaceX, currentCursorLocalSpaceX, 0.5f))
			{
				DrawListContent->AddLine(
					LocalToScreenSpace(vec2(currentCursorLocalSpaceX, 0.0f)),
					LocalToScreenSpace(vec2(currentCursorLocalSpaceX, Regions.Content.GetHeight())), Gui::ColorU32WithAlpha(TimelineCursorColor, 0.25f));
			}
		}

		// NOTE: Mouse selection box
		if (BoxSelection.IsActive)
		{
			DrawListContent->ChannelsSetCurrent(1);

			const TimelineRowLayout layout(Camera, ShowBranchRows);
			auto selectionPoint = [&](vec2 world)
			{
				vec2 local = layout.SelectionToLocal(world);
				local.y = Clamp(local.y, 1.0f, Max(1.0f, Regions.Content.GetHeight() - 1.0f));
				return LocalToScreenSpace(local);
			};

			const vec2 start = selectionPoint(BoxSelection.WorldSpaceRect.TL);
			const vec2 end = selectionPoint(BoxSelection.WorldSpaceRect.BR);
			DrawListContent->AddRectFilled(Min(start, end), Max(start, end), TimelineBoxSelectionBackgroundColor);
			DrawListContent->AddRect(Min(start, end), Max(start, end), TimelineBoxSelectionBorderColor);

			if (BoxSelection.Action != BoxSelectionAction::Clear)
			{
				const f32 radius = GuiScale(TimelineBoxSelectionRadius);
				const f32 linePadding = GuiScale(TimelineBoxSelectionLinePadding);
				const f32 lineThickness = ClampBot(Round(TimelineBoxSelectionLineThickness * GuiScaleFactorCurrent / 2.0f) * 2.0f, TimelineBoxSelectionLineThickness);

				const vec2 center = start;
				DrawListContent->AddCircleFilled(center, radius, TimelineBoxSelectionFillColor);
				DrawListContent->AddCircle(center, radius, TimelineBoxSelectionBorderColor);
				{
					const Rect horizontal = Rect::FromCenterSize(center, vec2((radius - linePadding) * 2.0f, lineThickness));
					const Rect vertical = Rect::FromCenterSize(center, vec2(lineThickness, (radius - linePadding) * 2.0f));

					if (BoxSelection.Action == BoxSelectionAction::Add)
					{
						DrawListContent->AddRectFilled(horizontal.TL, horizontal.BR, TimelineBoxSelectionInnerColor);
						DrawListContent->AddRectFilled(vertical.TL, vertical.BR, TimelineBoxSelectionInnerColor);
					}
					else if (BoxSelection.Action == BoxSelectionAction::Sub)
					{
						DrawListContent->AddRectFilled(horizontal.TL, horizontal.BR, TimelineBoxSelectionInnerColor);
					}
					else if (BoxSelection.Action == BoxSelectionAction::XOR)
					{
						DrawListContent->AddCircleFilled(center, GuiScale(TimelineBoxSelectionXorDotRadius), TimelineBoxSelectionInnerColor);
					}
				}
			}
		}

		for (auto* ptr : { &DrawListContent, &DrawListContentHeader, &DrawListSidebar, &DrawListSidebarHeader })
			(*ptr)->PopClipRect();
	}
}
