// Included by chart_editor.cpp.
namespace PeepoDrumKit
{
	namespace Commands
	{
		// Swap only the branch data affected by this action. Edits to conditions
		// never snapshot the chart, its audio, tempo cache or other event lanes.
		struct EditBranches : Undo::Command
		{
			ChartCourse* Course;
			std::vector<BranchRange> Areas;
			std::optional<TimedCommands> Shared;
			std::optional<std::map<std::string, std::string>> Metadata;
			std::optional<SortedNotesList> Expert, Master;
			std::unique_ptr<Undo::Command> Other;

			explicit EditBranches(ChartCourse& course) : Course(&course), Areas(course.Branches) {}
			void Swap()
			{
				Areas.swap(Course->Branches);
				if (Shared) Shared->swap(Course->ExtraCommands);
				if (Metadata) Metadata->swap(Course->OtherMetadata);
				if (Expert) Expert->Sorted.swap(Course->Notes_Expert.Sorted);
				if (Master) Master->Sorted.swap(Course->Notes_Master.Sorted);
				Course->RecalculateNoteStates();
			}
			void Redo() override { if (Other) Other->Redo(); Swap(); }
			void Undo() override { if (Other) Other->Undo(); Swap(); }
			Undo::MergeResult TryMerge(Undo::Command&) override { return Undo::MergeResult::Failed; }
			Undo::CommandInfo GetInfo() const override { return { "Edit chart branches" }; }
		};
	}

	static std::pair<Beat, Beat> SelectionBars(const ChartContext& context)
	{
		Beat start = {}, end = {};
		context.ChartSelectedCourse->TempoMap.ForEachBeatBar([&](const SortedTempoMap::ForEachBeatBarData& it)
		{
			if (it.Beat <= context.RangeSelection.GetMin()) start = it.Beat;
			end = it.Beat;
			return it.Beat >= context.RangeSelection.GetMax() ? ControlFlow::Break : ControlFlow::Continue;
		});
		return { start, end };
	}

	// Translate event-lane values for Tab creation, paste and bulk insertion.
	static TJA::ParsedChartCommand BranchEvent(const GenericListStructWithType& item)
	{
		using K = TJA::ParsedChartCommandType;
		const auto& v = item.Value.POD;
		TJA::ParsedChartCommand cmd {};
		switch (item.List)
		{
		case GenericList::TempoChanges: cmd.Type = K::ChangeTempo; cmd.Param.ChangeTempo.Value = v.Tempo.Tempo; break;
		case GenericList::SignatureChanges: cmd.Type = K::ChangeTimeSignature; cmd.Param.ChangeTimeSignature.Value = v.Signature.Signature; break;
		case GenericList::ScrollChanges: cmd.Type = K::ChangeScrollSpeed; cmd.Param.ChangeScrollSpeed.Value = v.Scroll.ScrollSpeed; break;
		case GenericList::HiSpeedChanges: cmd.Type = K::ChangeHiSpeed; cmd.Param.ChangeHiSpeed.Value = v.HiSpeed.HiSpeed; break;
		case GenericList::BarLineChanges: cmd.Type = K::ChangeBarLine; cmd.Param.ChangeBarLine.Visible = v.BarLine.IsVisible; break;
		case GenericList::GameTypeChanges: cmd.Type = K::ChangeGameType; cmd.Param.ChangeGameType.Value = v.GameType.Type; break;
		case GenericList::Sudden:
			cmd.Type = K::SetSudden;
			cmd.Param.SetSudden = { v.Sudden.AppearanceOffset, v.Sudden.MovementOffset, v.Sudden.HideRoll };
			break;
		case GenericList::JPOSScroll:
			cmd.Type = K::SetJPOSScroll;
			cmd.Param.ChangeJPOSScroll = { Time::FromSec(v.JPOSScroll.Duration), v.JPOSScroll.Move };
			break;
		case GenericList::ScrollType:
			cmd.Type = v.ScrollType.Method == ScrollMethod::NMSCROLL ? K::NMScroll :
				v.ScrollType.Method == ScrollMethod::HBSCROLL ? K::HBScroll : K::BMScroll;
			break;
		case GenericList::GoGoRanges: cmd.Type = K::GoGoStart; break;
		case GenericList::Lyrics: cmd.Type = K::SetLyricLine; cmd.Param.SetLyricLine.Value = item.Value.NonTrivial.Lyric.Lyric; break;
		default: cmd.Type = K::Unknown; break;
		}
		return cmd;
	}

	static void SeedBranchEvents(Commands::EditBranches& edit, BranchRange& area)
	{
		using K = TJA::ParsedChartCommandType;
		auto& course = *edit.Course;
		std::vector<GenericListStructWithType> moved;
		std::vector<size_t> indices;
		auto seed = [&](Beat at, const TJA::ParsedChartCommand& cmd)
		{
			for (auto& path : area.Paths)
			{
				if (at >= area.End - path.ShortBy && cmd.Type != K::GoGoEnd) continue;
				path.Commands.emplace_back(at, cmd);
				if (SharedBranchEvent(cmd.Type)) break;
			}
		};
		ForEachChartItem(course, [&](const ForEachChartItemData& it)
		{
			if (IsNotesList(it.List) || it.List == GenericList::SignatureChanges) return;
			const Beat at = GetBeat(it, course);
			if (at <= area.Start || at >= area.End) return;
			GenericListStructWithType item;
			item.List = it.List;
			TryGetGenericStruct(course, it.List, it.Index, item.Value);
			const auto cmd = BranchEvent(item);
			if (cmd.Type == K::Unknown || at + GetBeatDuration(item) > area.End) return;
			seed(at, cmd);
			if (cmd.Type == K::GoGoStart) seed(at + GetBeatDuration(item), { K::GoGoEnd });
			moved.push_back(item);
			indices.push_back(it.Index);
		});
		if (!moved.empty()) edit.Other = std::make_unique<Commands::ClipboardEdit>(&course, ClipboardAction::Delete, std::move(moved), std::move(indices));
		for (const auto& [at, cmd] : course.ExtraCommands)
		{
			if (at <= area.Start || at >= area.End || (cmd.Type != K::ChangeDirection && cmd.Type != K::ResetAccuracyValues && cmd.Type != K::BranchLevelHold)) continue;
			if (!edit.Shared) edit.Shared = course.ExtraCommands;
			seed(at, cmd);
		}
		if (edit.Shared)
			erase_remove_if(*edit.Shared, [&](const auto& e)
			{
				return e.first > area.Start && e.first < area.End && (e.second.Type == K::ChangeDirection || e.second.Type == K::ResetAccuracyValues || e.second.Type == K::BranchLevelHold);
			});
		for (auto& path : area.Paths)
			std::stable_sort(path.Commands.begin(), path.Commands.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	}

	void ChartContext::SetBranchFromSelection(bool resize)
	{
		if (!RangeSelection.IsActiveAndHasEnd() || RangeSelection.GetDuration() <= Beat::Zero()) return;
		OpenBranchEvents();
		auto& course = *ChartSelectedCourse;
		auto [start, end] = SelectionBars(*this);
		BranchMessage.clear();
		for (size_t i = 0; i < course.Branches.size(); ++i)
		{
			const auto& other = course.Branches[i];
			if (resize && i == SelectedArea) continue;
			if ((other.Start < end && other.End > start) || other.Start == start ||
				(other.Open && other.End <= start && (i + 1 == course.Branches.size() || course.Branches[i + 1].Start > start)))
			{
				BranchMessage = "This selection overlaps a branch. Select the existing area to resize it.";
				return;
			}
		}
		Commands::EditBranches edit(course);
		if (resize)
		{
			if (SelectedArea >= edit.Areas.size()) return;
			auto& area = edit.Areas[SelectedArea];
			if ((SelectedArea && edit.Areas[SelectedArea - 1].End > start) ||
				(SelectedArea + 1 < edit.Areas.size() && edit.Areas[SelectedArea + 1].Start < end))
			{
				BranchMessage = "A branch cannot move across another decision.";
				return;
			}
			for (const auto& note : course.Notes_Normal)
				if (area.Contains(note.BeatTime) && (note.BeatTime < start || note.BeatTime >= end))
				{
					BranchMessage = "This would turn a Normal note into a shared note. Move it before resizing.";
					return;
				}
			for (auto& path : area.Paths)
			{
				if (path.ShortBy != Beat::Zero()) { BranchMessage = "This branch has paths of different lengths. Keep its original boundaries."; return; }
				if (start != area.Start || end != area.End) path.Bars.clear();
			}
			if (area.Start != start) area.EntryMeter.reset();
			area.Start = start;
			area.End = end;
			area.Open = false;
			// Validate the proposed boundaries before committing an undo action.
			edit.Areas.swap(course.Branches);
			BranchMessage = course.ValidateBranches();
			edit.Areas.swap(course.Branches);
			if (!BranchMessage.empty()) return;
		}
		else
		{
			BranchRange area { start, end };
			area.Paths = { { BranchType::Normal }, { BranchType::Expert }, { BranchType::Master } };
			auto where = std::lower_bound(edit.Areas.begin(), edit.Areas.end(), start,
				[](const auto& item, Beat b) { return item.Start < b; });
			const size_t index = where - edit.Areas.begin();
			edit.Areas.insert(where, std::move(area));
			// Seed all paths from the music that was already in the selection.
			edit.Expert = course.Notes_Expert;
			edit.Master = course.Notes_Master;
			for (const auto& note : course.Notes_Normal)
			{
				if (note.BeatTime >= end) break;
				if ((note.BeatTime < start && note.GetEnd() >= start) || (note.BeatTime >= start && note.GetEnd() > end))
				{
					BranchMessage = "A roll crosses the selection boundary. Include the complete roll.";
					return;
				}
				if (note.BeatTime < start) continue;
				auto copy = note;
				copy.IsSelected = false;
				edit.Expert->InsertOrUpdate(copy);
				edit.Master->InsertOrUpdate(copy);
			}
			SelectedArea = index;
		}
		SeedBranchEvents(edit, edit.Areas[SelectedArea]);
		for (size_t i = 0; i < edit.Areas.size(); ++i) edit.Areas[i].IsSelected = i == SelectedArea;
		Undo.Execute<Commands::EditBranches>(std::move(edit));
		FocusBranchEvents = false;
		FocusBranchInspector = true;
		RangeSelection = {};
		SetCursorBeat(start);
	}

	namespace
	{
		using Kind = TJA::ParsedChartCommandType;
		using Event = TJA::ParsedChartCommand;

		bool SameBranchControl(Kind a, Kind b)
		{
			auto mode = [](Kind k) { return k == Kind::NMScroll || k == Kind::BMScroll || k == Kind::HBScroll; };
			return a == b || (mode(a) && mode(b));
		}

		// Global effects still have exactly one authored location in the file.
		// Editing one from a different path must update the original command.
		template<typename Area>
		auto CommandPath(Area& area, const ChartCourse& lane, BranchType route, Beat& at, Kind kind)
		{
			auto target = area.Paths.end();
			if (SharedBranchEvent(kind))
			{
				for (const auto& marker : lane.SharedMarkers)
					if (marker.Type == kind && marker.Display == at && area.Contains(marker.Original))
					{
						at = marker.Original;
						return std::find_if(area.Paths.begin(), area.Paths.end(), [&](const auto& p) { return p.Type == marker.Path; });
					}
			}
			for (auto it = area.Paths.begin(); it != area.Paths.end(); ++it)
			{
				if (at >= area.End - it->ShortBy) continue;
				if (it->Type == route || (SharedBranchEvent(kind) && target == area.Paths.end())) target = it;
			}
			return target;
		}

		void SetCommand(TimedCommands& events, Beat at, Event command, bool remove)
		{
			auto after = std::upper_bound(events.begin(), events.end(), at, [](Beat b, const auto& e) { return b < e.first; });
			for (auto it = after; it != events.begin() && std::prev(it)->first == at;)
			{
				--it;
				if (!SameBranchControl(it->second.Type, command.Type)) continue;
				if (remove) events.erase(it);
				else it->second = std::move(command);
				return;
			}
			if (!remove) events.emplace(after, at, std::move(command));
		}

		// Re-divide only this path up to its next explicit meter or the join.
		// Notes and commands retain their exact beats.
		bool SetPathMeter(const ChartCourse& course, BranchRange& area, BranchPath& path, Beat at, TimeSignature meter, bool remove)
		{
			const Beat end = area.End - path.ShortBy;
			if (path.Bars.empty())
			{
				course.TempoMap.ForEachBeatBar([&](const SortedTempoMap::ForEachBeatBarData& bar)
				{
					if (bar.Beat >= end) return ControlFlow::Break;
					if (bar.Beat >= area.Start)
					{
						auto& b = path.Bars.emplace_back();
						b.Meter = bar.Signature;
						b.Layout.Start = bar.Beat;
						b.Layout.Duration = abs(bar.Signature.GetDurationPerBar());
						if (bar.Beat > area.Start && course.TempoMap.Signature.TryFindExactAtBeat(bar.Beat))
							b.Layout.Meters.push_back({ Beat::Zero(), bar.Signature, {} });
					}
					return ControlFlow::Continue;
				});
			}
			auto first = std::find_if(path.Bars.begin(), path.Bars.end(), [&](const auto& b) { return b.Layout.Start == at; });
			if (first == path.Bars.end()) return false;
			if (remove)
			{
				meter = first == path.Bars.begin() ? area.EntryMeter.value_or(TimeSignatureOrDefault(course.TempoMap.Signature.TryFindLastAtBeat(at))) : std::prev(first)->Meter;
				if (first == path.Bars.begin())
					for (const auto& cmd : area.Prefix) if (cmd.Type == Kind::ChangeTimeSignature) meter = cmd.Param.ChangeTimeSignature.Value;
			}
			const Beat duration = abs(meter.GetDurationPerBar());
			auto next = first + 1;
			while (next != path.Bars.end() && next->Layout.Meters.empty()) ++next;
			const Beat until = next == path.Bars.end() ? end : next->Layout.Start;
			if (!IsTimeSignatureSupported(meter) || (until - at).Ratio(duration).Denominator() != 1) return false;
			std::vector<BranchPath::Bar> bars;
			for (Beat b = at; b < until; b += duration)
			{
				auto& bar = bars.emplace_back();
				bar.Meter = meter;
				bar.Layout.Start = b;
				bar.Layout.Duration = duration;
				if (b == at && !remove) bar.Layout.Meters.push_back({ Beat::Zero(), meter, {} });
			}
			auto pos = path.Bars.erase(first, next);
			path.Bars.insert(pos, bars.begin(), bars.end());
			return true;
		}
	}

	void ChartContext::InsertBranchEvents(const std::vector<GenericListStructWithType>& items, std::unique_ptr<Undo::Command> other)
	{
		if (items.empty())
		{
			if (other) Undo.TryMergeOrExecute(std::move(other));
			return;
		}
		auto& course = *ChartSelectedCourse;
		Commands::EditBranches edit(course);
		edit.Other = std::move(other);
		for (const auto& item : items)
		{
			Beat at = GetBeat(item);
			const auto* current = course.BranchAt(at);
			if (!current) continue;
			auto& area = edit.Areas[current - course.Branches.data()];
			auto cmd = BranchEvent(item);
			const auto path = CommandPath(area, ActiveLane(), ChartSelectedBranch, at, cmd.Type);
			if (path == area.Paths.end() || at + GetBeatDuration(item) > area.End - path->ShortBy)
			{
				BranchMessage = "The event does not fit on the selected path.";
				OpenBranchEvents();
				return;
			}
			if (cmd.Type == Kind::ChangeTimeSignature)
			{
				if (!SetPathMeter(course, area, *path, at, cmd.Param.ChangeTimeSignature.Value, false))
				{
					BranchMessage = "The meter must fit complete bars on the selected path.";
					OpenBranchEvents();
					return;
				}
				continue;
			}
			if (cmd.Type == Kind::GoGoStart) SetCommand(path->Commands, at + GetBeatDuration(item), { Kind::GoGoEnd }, false);
			SetCommand(path->Commands, at, std::move(cmd), false);
		}
		Undo.Execute<Commands::EditBranches>(std::move(edit));
		BranchMessage.clear();
	}

	bool ChartContext::HasBranchCommand(Beat beat, Kind kind) const
	{
		const auto* area = ChartSelectedCourse->BranchAt(beat);
		if (!area) return false;
		const auto it = CommandPath(*area, ActiveLane(), ChartSelectedBranch, beat, kind);
		if (it == area->Paths.end()) return false;
		if (kind == Kind::ChangeTimeSignature)
			for (const auto& bar : it->Bars)
				if (bar.Layout.Start == beat && !bar.Layout.Meters.empty()) return true;
		return std::any_of(it->Commands.begin(), it->Commands.end(),
			[&](const auto& e) { return e.first == beat && SameBranchControl(e.second.Type, kind); });
	}

	void ChartContext::EditBranchCommand(Beat beat, Event command, bool remove, bool shared)
	{
		auto& course = *ChartSelectedCourse;
		Commands::EditBranches edit(course);
		if (const auto* current = course.BranchAt(beat); current && !shared)
		{
			auto& area = edit.Areas[current - course.Branches.data()];
			const auto path = CommandPath(area, ActiveLane(), ChartSelectedBranch, beat, command.Type);
			if (path == area.Paths.end()) { BranchMessage = "This path is absent at the cursor."; OpenBranchEvents(); return; }
			if (command.Type == Kind::ChangeTimeSignature)
			{
				if (!SetPathMeter(course, area, *path, beat, command.Param.ChangeTimeSignature.Value, remove))
				{
					BranchMessage = "Choose a bar line and a meter that fills complete bars up to the next meter or join.";
					OpenBranchEvents();
					return;
				}
			}
			else SetCommand(path->Commands, beat, std::move(command), remove);
		}
		else SetCommand(edit.Shared.emplace(course.ExtraCommands), beat, std::move(command), remove);
		Undo.Execute<Commands::EditBranches>(std::move(edit));
		BranchMessage.clear();
	}

	void ChartContext::EditBranchGoGo(Beat start, Beat end, bool remove)
	{
		auto& course = *ChartSelectedCourse;
		const auto* current = course.BranchAt(start);
		if (!current || end <= start) return;
		Commands::EditBranches edit(course);
		auto& area = edit.Areas[current - course.Branches.data()];
		auto path = CommandPath(area, ActiveLane(), ChartSelectedBranch, start, Kind::GoGoStart);
		if (path == area.Paths.end() || end > area.End - path->ShortBy)
		{
			BranchMessage = "Select a Go-Go interval inside one path. Use the branch commands to edit individual boundaries.";
			OpenBranchEvents();
			return;
		}
		auto& events = path->Commands;
		erase_remove_if(events, [&](const auto& e)
		{
			return (e.second.Type == Kind::GoGoStart && start <= e.first && e.first < end) ||
				(e.second.Type == Kind::GoGoEnd && start < e.first && e.first <= end);
		});
		if (!remove)
		{
			SetCommand(events, start, { Kind::GoGoStart }, false);
			SetCommand(events, end, { Kind::GoGoEnd }, false);
		}
		Undo.Execute<Commands::EditBranches>(std::move(edit));
		BranchMessage.clear();
	}

	static void SelectArea(ChartContext& context, ChartTimeline& timeline, size_t index, Beat at)
	{
		timeline.ExecuteSelectionAction(context, SelectionAction::UnselectAll, {});
		context.ChartSelectedCourse->Branches[index].IsSelected = true;
		context.FocusBranchInspector = true;
		context.BranchMessage.clear();
		context.SetCursorBeat(at);
		timeline.Camera.PositionTarget.x = timeline.Camera.TimeToWorldSpaceX(context.BeatToTime(at)) * timeline.Camera.ZoomTarget.x -
			timeline.Regions.Content.GetWidth() * 0.22f;
	}

	namespace
	{
		struct BranchPreset { const char* Name; const char* Expression; bool Fixed = false; };
		constexpr BranchPreset BranchPresets[] = {
			{ "Accuracy", "p,70,90" }, { "Perfect percentage", "pp,70,90" },
			{ "Drumroll hits", "r,10,20" }, { "Balloon hits", "rb,10,20" }, { "Score", "s,50000,100000" },
			{ "Perfect hits", "jp,10,20" }, { "Good hits", "jg,10,20" }, { "Bad hits", "jb,5,2,l" },
			{ "Big notes with Perfect hits", "d,5,10" },
			{ "Keep current route", "" }, { "Always Normal", "p,101,101", true }, { "Always Expert", "p,0,101", true }, { "Always Master", "p,0,0", true },
			{ "Local counter", "lc:key,1,2" }, { "Local triggers", "lt,expert,master" },
		};

		std::string BranchNumber(double value)
		{
			char text[64];
			auto result = std::to_chars(text, text + sizeof(text), value);
			return std::string(text, result.ptr);
		}

		struct BranchRule
		{
			TJA::BranchCondition Value;
			std::string Name = "Custom rule";
			bool Thresholds = false;
			bool Less = false;

			explicit BranchRule(const BranchRange& area)
			{
				if (!TJA::ParseBranchCondition(area.Condition, Value)) return;
				for (const auto& option : BranchPresets)
					if (option.Fixed && area.Condition == option.Expression)
					{
						Name = option.Name;
						return;
					}
				if (ASCII::MatchesInsensitive(Value.Type, "lt")) { Name = "Local triggers"; return; }
				if (Value.Type.size() > 3 && Value.Type[2] == ':') { Name = "Local counter"; return; }
				if (Value.Type.empty()) { Name = "Keep current route"; return; }
				for (const auto& option : BranchPresets)
				{
					const std::string_view expression = option.Expression;
					if (!ASCII::MatchesInsensitive(Value.Type, expression.substr(0, expression.find(',')))) continue;
					Name = option.Name;
					if (std::isupper(static_cast<unsigned char>(Value.Type[0])) && Value.Type != "S" && Value.Type != "D")
						Name += " (big notes)";
					Thresholds = true;
					Less = Value.Comparison == "l";
					break;
				}
			}
		};
	}

	std::string BranchCaption(const BranchRange& area)
	{
		const BranchRule rule(area);
		if (!rule.Thresholds) return rule.Name;
		auto threshold = [&](double value)
		{
			return (rule.Less ? "< " : "") + BranchNumber(value) + (rule.Value.IsPercentage() ? "%" : "") + (rule.Less ? "" : "+");
		};
		return rule.Name + "    Expert " + threshold(rule.Value.Expert) + "    Master " + threshold(rule.Value.Master);
	}

	// A timeline deletion can include multiple areas and ordinary chart items.
	// Keep Normal notes as shared notes unless they were selected for deletion too.
	void ChartContext::RemoveBranches(size_t index, std::unique_ptr<Undo::Command> other)
	{
		auto& course = *ChartSelectedCourse;
		Commands::EditBranches edit(course);
		edit.Other = std::move(other);
		edit.Expert = course.Notes_Expert;
		edit.Master = course.Notes_Master;
		auto removeNote = [&](const Note& note)
		{
			if (index != SIZE_MAX) return course.Branches[index].Contains(note.BeatTime);
			const auto* area = course.BranchAt(note.BeatTime);
			return note.IsSelected || (area && area->IsSelected);
		};
		erase_remove_if(edit.Expert->Sorted, removeNote);
		erase_remove_if(edit.Master->Sorted, removeNote);
		for (size_t i = edit.Areas.size(); i-- > 0;)
		{
			if (index == SIZE_MAX ? !edit.Areas[i].IsSelected : i != index) continue;
			edit.Areas.erase(edit.Areas.begin() + i);
			if (i) edit.Areas[i - 1].Open = false;
		}
		Undo.Execute<Commands::EditBranches>(std::move(edit));
		SelectedArea = SIZE_MAX;
		if (course.Branches.empty()) SetSelectedChart(&course, BranchType::Normal);
		BranchMessage.clear();
	}

	void DrawBranchInspector(ChartContext& context, size_t index)
	{
		auto& course = *context.ChartSelectedCourse;
		const auto* area = &course.Branches[index];
		const vec2 fullWidth(-1.0f, 0.0f);
		Gui::PushID(static_cast<int>(index));
		defer { Gui::PopID(); };
		if (!Gui::Property::BeginTable(ImGuiTableFlags_BordersInner)) return;
		defer { Gui::Property::EndTable(); };
		auto commit = [&](auto change)
		{
			Commands::EditBranches edit(course);
			change(edit.Areas[index]);
			context.Undo.Execute<Commands::EditBranches>(std::move(edit));
			context.BranchMessage.clear();
		};

		// The input buffer is local. Escape must discard its last value on deactivation.
		auto editFinished = [] {
			return Gui::IsItemDeactivatedAfterEdit() && !Gui::IsKeyDown(ImGuiKey_Escape, Gui::GetItemID());
		};
		BranchRule rule(*area);
		Gui::Property::PropertyText("Branch condition");
		Gui::Property::BeginValueColumn();
		Gui::SetNextItemWidth(-1);
		if (Gui::BeginCombo("##Condition", rule.Name.c_str()))
		{
			defer { Gui::EndCombo(); };
			for (const auto& option : BranchPresets)
				if (Gui::Selectable(option.Name, rule.Name == option.Name))
				{
					if (rule.Name != option.Name) commit([&](auto& next) { next.Condition = option.Expression; });
					return;
				}
		}
		if (rule.Thresholds)
		{
			auto& value = rule.Value;
			auto threshold = [&](const char* name, const char* id, double& target)
			{
				Gui::AlignTextToFramePadding();
				Gui::TextUnformatted(name);
				Gui::SameLine();
				Gui::SetNextItemWidth(-1);
				const char* format = value.IsPercentage() ? "%.12g%%" : ASCII::MatchesInsensitive(value.Type, "s") ? "%.12g points" : "%.12g hits";
				return Gui::InputDouble(id, &target, 0, 0, format) && editFinished() && std::isfinite(target);
			};
			Gui::Property::BeginPropertyColumn();
			const bool expertChanged = threshold(rule.Less ? "Expert below" : "Expert from", "##Expert", value.Expert);
			Gui::Property::BeginValueColumn();
			const bool masterChanged = threshold(rule.Less ? "Master below" : "Master from", "##Master", value.Master);
			if (expertChanged || masterChanged)
			{
				commit([&](auto& next) {
					next.Condition = value.Type + "," + BranchNumber(value.Expert) + "," + BranchNumber(value.Master) +
						(value.Comparison.empty() ? "" : "," + value.Comparison);
				});
				return;
			}
			if (ASCII::MatchesInsensitive(value.Type, "r") || ASCII::MatchesInsensitive(value.Type, "rb"))
			{
				const auto& lane = context.ActiveLane();
				const auto hits = course.PreviewRollHits(lane, *area, value, GetGridBeatSnap(*Settings.General.DrumrollAutoHitBarDivision));
				auto meets = [&](double threshold) { return rule.Less ? hits < threshold : hits >= threshold; };
				const auto target = lane.LevelHeldAt(area->Start) ? context.ChartSelectedBranch :
					meets(value.Master) ? BranchType::Master : meets(value.Expert) ? BranchType::Expert : BranchType::Normal;
				Gui::Property::PropertyTextValueFunc("Auto-play", [&]
				{
					const auto label = std::to_string(hits) + " hits  /  " + BranchNames[EnumToIndex(target)];
					if (Gui::Button(label.c_str(), fullWidth)) context.SetSelectedChart(&course, target);
					Gui::SetItemTooltip("View the route these automatic hits would select.");
				});
			}
		}

		Gui::Property::PropertyTextValueFunc("Branch area", [&]
		{
			const auto start = context.BeatToTime(area->Start).ToString();
			const auto end = context.BeatToTime(area->End).ToString();
			Gui::TextWrapped("%s - %s", start.c_str(), end.c_str());
		});
		Gui::Property::BeginPropertyColumn();
		if (!Gui::TreeNodeEx("More options", ImGuiTreeNodeFlags_NoTreePushOnOpen)) return;
		Gui::Property::PropertyText("TJA condition");
		Gui::Property::BeginValueColumn();
		Gui::SetNextItemWidth(-1);
		auto expression = area->Condition;
		const bool entered = Gui::InputText("##ConditionText", &expression, ImGuiInputTextFlags_EnterReturnsTrue);
		if ((entered || editFinished()) && expression != area->Condition)
		{
			TJA::BranchCondition proposed;
			if (TJA::ParseBranchCondition(expression, proposed))
			{
				commit([&](auto& next) { next.Condition = expression; });
				return;
			}
			Gui::OpenPopup("Invalid rule");
		}
		Gui::SetItemTooltip("Raw #BRANCHSTART rule for custom conditions and local counters.");
		if (Gui::BeginPopup("Invalid rule"))
		{
			Gui::TextUnformatted("Invalid condition. The original rule is unchanged.");
			Gui::EndPopup();
		}
		for (size_t i = 0; i < 3; ++i)
		{
			const auto type = static_cast<BranchType>(i);
			if (area->Path(type)) continue;
			Gui::Property::PropertyText(BranchNames[i]);
			Gui::Property::BeginValueColumn();
			Gui::PushID(static_cast<int>(i));
			defer { Gui::PopID(); };
			if (Gui::Button("Add route", fullWidth))
			{
				commit([&](auto& next) { next.Paths.push_back({ type }); });
				context.SetSelectedChart(&course, type);
				return;
			}
		}
	}

	void DrawBranchEvents(ChartContext& context, ChartTimeline& timeline)
	{
		using Kind = TJA::ParsedChartCommandType;
		auto& course = *context.ChartSelectedCourse;
		const bool focus = context.FocusBranchEvents;
		context.FocusBranchEvents = false;
		if (focus) Gui::SetNextItemOpen(true);
		if (!Gui::CollapsingHeader("Branches", ImGuiTreeNodeFlags_DefaultOpen)) return;
		if (focus) Gui::SetScrollHereY(0.0f);
		Gui::PushID("Branches");
		defer { Gui::PopID(); };

		const auto& selection = context.RangeSelection;
		const bool hasRange = selection.IsActiveAndHasEnd() && selection.GetDuration() > Beat::Zero();
		const Beat cursor = FloorBeatToGrid(context.GetCursorBeat(), GetGridBeatSnap(timeline.CurrentGridBarDivision));
		const auto* at = course.BranchAt(cursor);
		const auto* area = at;
		for (const auto& item : course.Branches)
			if (item.Start == cursor && item.End == cursor) { area = &item; break; }
		const auto index = area ? static_cast<size_t>(area - course.Branches.data()) : SIZE_MAX;
		const vec2 fullWidth(-1.0f, 0.0f);

		if (!context.BranchMessage.empty()) Gui::TextWrapped("%s", context.BranchMessage.c_str());
		if (!area && !hasRange) Gui::TextWrapped("Press Tab at the start and end of a range to create a branch.");
		if (!Gui::Property::BeginTable(ImGuiTableFlags_BordersInner)) return;
		defer { Gui::Property::EndTable(); };
		Gui::Property::PropertyText("Branch area");
		if (area)
		{
			const auto start = context.BeatToTime(area->Start).ToString();
			const auto end = context.BeatToTime(area->End).ToString();
			Gui::TextWrapped("%s - %s", start.c_str(), end.c_str());
		}
		Gui::Property::BeginValueColumn();
		const auto* overlap = hasRange ? course.BranchAt(selection.GetMin()) : nullptr;
		if (hasRange && !overlap)
			for (const auto& item : course.Branches)
				if (selection.GetMin() < item.End && item.Start < selection.GetMax()) { overlap = &item; break; }
		Gui::BeginDisabled(!hasRange);
		const bool set = Gui::Button(overlap ? "Resize to selection" : UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), fullWidth);
		Gui::EndDisabled();
		Gui::SetItemTooltip("Use Tab twice to select a range. The branch covers complete bars.");
		if (set)
		{
			context.SelectedArea = overlap ? static_cast<size_t>(overlap - course.Branches.data()) : SIZE_MAX;
			context.SetBranchFromSelection(overlap != nullptr);
			return;
		}
		if (area)
		{
			if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), fullWidth)) Gui::OpenPopup("Remove branch");
			if (Gui::BeginPopup("Remove branch"))
			{
				defer { Gui::EndPopup(); };
				Gui::PushTextWrapPos(Gui::GetCursorPosX() + GuiScale(300.0f));
				Gui::TextWrapped("Keep the Normal notes and remove the other routes and branch commands?");
				Gui::PopTextWrapPos();
				if (Gui::Button("Remove branch"))
				{
					context.RemoveBranches(index);
					Gui::CloseCurrentPopup();
					return;
				}
				Gui::SameLine();
				if (Gui::Button("Cancel")) Gui::CloseCurrentPopup();
			}
		}

		const auto* path = at ? at->Path(context.ChartSelectedBranch) : nullptr;
		const auto& events = path ? path->Commands : course.ExtraCommands;
		auto eventAt = [&](Kind kind) -> const Event*
		{
			for (const auto& event : events)
				if (event.first == cursor && event.second.Type == kind) return &event.second;
			return nullptr;
		};
		auto toggle = [&](const char* label, Kind kind, const char* description, bool before = false)
		{
			// A marker at a split can be before the decision, between the
			// decision and its first selector, or on the selected route.
			const bool split = at && cursor == at->Start;
			const bool local = !before && (at ? context.HasBranchCommand(cursor, kind) : eventAt(kind) != nullptr);
			const bool prefix = !before && !local && split && std::any_of(at->Prefix.begin(), at->Prefix.end(),
				[&](const auto& command) { return command.Type == kind; });
			const bool shared = !local && !prefix && split && std::any_of(course.ExtraCommands.begin(), course.ExtraCommands.end(),
				[&](const auto& e) { return e.first == cursor && e.second.Type == kind; });
			const bool exists = local || prefix || shared;
			Gui::PushID(label);
			defer { Gui::PopID(); };
			Gui::Property::PropertyText(label);
			Gui::Property::BeginValueColumn();
			Gui::BeginDisabled(cursor < Beat::Zero());
			const bool clicked = Gui::Button(exists ? UI_WindowName("ACT_EVENT_REMOVE") : UI_WindowName("ACT_EVENT_ADD"), fullWidth);
			Gui::EndDisabled();
			Gui::SetItemTooltip("%s", description);
			if (clicked && prefix)
			{
				Commands::EditBranches edit(course);
				auto& commands = edit.Areas[at - course.Branches.data()].Prefix;
				commands.erase(std::find_if(commands.begin(), commands.end(), [&](const auto& cmd) { return cmd.Type == kind; }));
				context.Undo.Execute<Commands::EditBranches>(std::move(edit));
				context.BranchMessage.clear();
			}
			else if (clicked) context.EditBranchCommand(cursor, { kind }, exists, before || shared);
			return clicked;
		};
		if (toggle("#SECTION", Kind::ResetAccuracyValues, "Start counting from here for branch decisions on all routes.")) return;
		if (toggle("#LEVELHOLD", Kind::BranchLevelHold, "Keep the player's current route for later branches.")) return;

		Gui::Property::BeginPropertyColumn();
		if (!Gui::TreeNodeEx("More options", ImGuiTreeNodeFlags_NoTreePushOnOpen)) return;
		if (at && at->Start == cursor)
		{
			if (toggle("#SECTION (before split)", Kind::ResetAccuracyValues, "Reset the counters before deciding the route.", true)) return;
			if (toggle("#LEVELHOLD (before split)", Kind::BranchLevelHold, "Lock the current route before deciding the next one.", true)) return;
		}
		if (path)
		{
			if (toggle("#GOGOSTART", Kind::GoGoStart, "Start Go-Go time on this route.")) return;
			if (toggle("#GOGOEND", Kind::GoGoEnd, "End Go-Go time on this route.")) return;
			const auto* event = eventAt(Kind::ChangeDelay);
			double delay = event ? event->Param.ChangeDelay.Value.ToSec() : 0;
			Gui::Property::PropertyText("#DELAY");
			Gui::Property::BeginValueColumn();
			Gui::SetNextItemWidth(-1);
			if (Gui::InputDouble("##Delay", &delay, 0, 0, "%.12g s") && std::isfinite(delay))
			{
				Event cmd { Kind::ChangeDelay };
				cmd.Param.ChangeDelay.Value = Time::FromSec(delay);
				context.EditBranchCommand(cursor, cmd, false);
				return;
			}
			if (event && Gui::Button("Remove #DELAY", fullWidth)) { context.EditBranchCommand(cursor, { Kind::ChangeDelay }, true); return; }
		}
		Gui::Property::PropertyText("#DIRECTION");
		Gui::Property::BeginValueColumn();
		int value = 0;
		for (const auto& [beat, cmd] : context.ActiveLane().ExtraCommands)
			if (beat <= cursor && cmd.Type == Kind::ChangeDirection) value = static_cast<int>(cmd.Param.ChangeDirection.Direction);
		Gui::SetNextItemWidth(-1);
		if (Gui::Combo("##Direction", &value, "Left\0Down\0Up\0Down left\0Up left\0Right\0Down right\0Up right\0"))
		{
			Event cmd { Kind::ChangeDirection };
			cmd.Param.ChangeDirection.Direction = static_cast<TJA::ScrollDirection>(value);
			context.EditBranchCommand(cursor, cmd, false);
			return;
		}
		if (eventAt(Kind::ChangeDirection) && Gui::Button("Remove #DIRECTION", fullWidth)) { context.EditBranchCommand(cursor, { Kind::ChangeDirection }, true); return; }
		bool hidden = course.OtherMetadata.count("HIDDENBRANCH") != 0;
		Gui::Property::PropertyText("HIDDENBRANCH");
		Gui::Property::BeginValueColumn();
		if (Gui::Checkbox("Hide in game", &hidden))
		{
			Commands::EditBranches edit(course);
			edit.Metadata = course.OtherMetadata;
			if (hidden) (*edit.Metadata)["HIDDENBRANCH"] = "1";
			else edit.Metadata->erase("HIDDENBRANCH");
			context.Undo.Execute<Commands::EditBranches>(std::move(edit));
		}
	}
}
