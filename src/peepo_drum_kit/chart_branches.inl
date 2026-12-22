// Included by chart.cpp. Branch data is projected onto the shared beat axis only
// after each authored path has been timed using its own divisions and meter.
namespace PeepoDrumKit
{
	bool BranchRange::Reachable(BranchType type) const
	{
		if (!Path(type)) return false;
		TJA::BranchCondition rule;
		if (!TJA::ParseBranchCondition(Condition, rule) || !rule.IsPercentage()) return true;
		// Check Master first, just like OpenTaiko. The middle interval may be empty.
		if (rule.Comparison == "l")
		{
			if (type == BranchType::Master) return rule.Master > 0;
			if (type == BranchType::Expert) return Max(0.0, rule.Master) <= 100 && Max(0.0, rule.Master) < rule.Expert;
			return Max(rule.Expert, rule.Master) <= 100;
		}
		if (type == BranchType::Master) return rule.Master <= 100;
		if (type == BranchType::Expert) return Max(0.0, rule.Expert) <= 100 && Max(0.0, rule.Expert) < rule.Master;
		return Min(rule.Expert, rule.Master) > 0;
	}

	const BranchRange* ChartCourse::BranchAt(Beat beat) const
	{
		auto after = std::upper_bound(Branches.begin(), Branches.end(), beat,
			[](Beat b, const BranchRange& area) { return b < area.Start; });
		if (after == Branches.begin()) return nullptr;
		const auto& area = *std::prev(after);
		return area.Contains(beat) ? &area : nullptr;
	}

	bool ChartCourse::CanPlaceNote(BranchType type, Beat start, Beat end) const
	{
		if (const auto* area = BranchAt(start))
		{
			const auto* path = area->Path(type);
			return path && start < area->End - path->ShortBy && end <= area->End - path->ShortBy;
		}
		if (type != BranchType::Normal) return false;
		for (const auto& area : Branches)
			if (start < area.Start && area.Start <= end && area.Start != area.End) return false;
		return true;
	}

	std::string ChartCourse::ValidateBranches() const
	{
		Beat previous = Beat::Zero();
		for (const auto& area : Branches)
		{
			if (area.Start < previous || area.End < area.Start)
				return "Overlapping or reversed branch at beat " + area.Start.ToString() + ".";
			if (area.Start != area.End && area.Paths.empty()) return "A branch area needs at least one path.";
			previous = area.End;
			for (const auto& path : area.Paths)
				for (const auto& event : path.Commands)
					if (event.first < area.Start || event.first > area.End - path.ShortBy)
						return "The branch edit would exclude a command at beat " + event.first.ToString() + ".";
		}
		for (auto type : { BranchType::Normal, BranchType::Expert, BranchType::Master })
		{
			if (type == BranchType::Normal && Branches.empty()) continue;
			for (const auto& note : GetNotes(type))
				if (!CanPlaceNote(type, note.BeatTime, note.GetEnd()))
					return std::string("Note outside its ") + "NEM"[EnumToIndex(type)] + " path or crossing a join at beat " +
						note.BeatTime.ToString() + ". Move the note or adjust the area.";
		}
		return {};
	}

	TjaCompat ChartCompat(const std::map<std::string, std::string>& metadata)
	{
		if (auto it = metadata.find("COMPAT"); it != metadata.end())
			for (size_t i = 0; i < std::size(TjaCompatNames); ++i)
				if (ASCII::MatchesInsensitive(it->second, TjaCompatNames[i])) return static_cast<TjaCompat>(i);
		return TjaCompat::OOS;
	}

	NoteDirection DirectionCursor::Next(const ChartCourse& course, Beat at, bool isRoll, bool isBar)
	{
		while (NextIndex < course.ExtraCommands.size() && course.ExtraCommands[NextIndex].first <= at)
		{
			const auto& cmd = course.ExtraCommands[NextIndex++].second;
			if (cmd.Type == TJA::ParsedChartCommandType::ChangeDirection) Value = cmd.Param.ChangeDirection.Direction;
		}
		// TJAP3 ignores #DIRECTION on both rolls and bar lines, but only rolls lose vertical motion.
		if ((isRoll || isBar) && course.Compat == TjaCompat::TJAP3)
			return { TJA::ScrollDirection::FromRight, course.Compat, isRoll };
		return { Value, course.Compat };
	}

	Complex NoteDirection::Apply(Complex displacement) const
	{
		const auto dir = EnumToIndex(Value);
		static constexpr int x[] = { 1, 0, 0, 1, 1, -1, -1, -1 };
		static constexpr int y[] = { 0, -1, 1, -1, 1, 0, -1, 1 };
		// OpenTaiko sets the imaginary axis before applying an explicit #DIRECTION.
		const bool keepY = Compat == TjaCompat::OOS || Compat == TjaCompat::TJAP3;
		const f32 dx = displacement.GetRealPart(), dy = displacement.GetImaginaryPart();
		if (HorizontalOnly) return Complex(dx, 0);
		if (!dir || dir >= std::size(x)) return Complex(dx, keepY ? dy : -dy);
		return Complex(x[dir] * dx, keepY && dy != 0 ? dy : y[dir] * dx);
	}

	namespace BranchPlayback
	{
		using Kind = TJA::ParsedChartCommandType;
		using Command = TJA::ParsedChartCommand;
		using Shift = TempoMapAccelerationStructure::Shift;

		// OpenTaiko's SwitchBranch restores scroll attributes independently of
		// the measure clock. GotoBranchEnd keeps the last written scroll state.
		struct State
		{
			Beat At;
			Time Elapsed = Time::Zero();
			Complex Distance = { 0, 0 };
			Tempo BPM = FallbackTempo;
			TimeSignature Meter;
			Complex HiSpeed = FallbackHiSpeed, Speed = { 1, 0 };
			ScrollMethod Method = ScrollMethod::NMSCROLL;
			TJA::ScrollDirection Direction = TJA::ScrollDirection::FromRight;
			TJA::GameType Game = TJA::GameType::Taiko;
			TJA::SuddenParams Sudden = SuddenOrDefault(nullptr);
			bool BarLine = true, GoGo = false;

			void Advance(Beat to)
			{
				const double beats = (to - At).BeatsFraction() * (Sign(Meter) < 0 ? -1 : 1);
				Elapsed += Time::FromSec(beats * 60.0 / SafetyCheckTempo(BPM).BPM);
				Distance = Distance + HiSpeed * static_cast<f32>(beats);
				At = to;
			}
		};

		static void InsertExtra(TimedCommands& events, Beat at, Command command)
		{
			auto it = std::upper_bound(events.begin(), events.end(), at, [](Beat b, const auto& e) { return b < e.first; });
			events.emplace(it, at, std::move(command));
		}

		static void Ranges(const std::map<Beat, bool>& changes, Beat end, SortedGoGoRangesList& result)
		{
			result.Sorted.clear();
			std::optional<Beat> start;
			for (const auto& [beat, on] : changes)
			{
				if (on && !start) start = beat;
				if (!on && start)
				{
					result.Sorted.push_back({ *start, beat - *start });
					start.reset();
				}
			}
			if (start && end > *start) result.Sorted.push_back({ *start, end - *start });
		}

		// A different path may put a shared command at a different song time.
		struct SharedEvent { Beat Start, BeatTime; Time Elapsed; const Command* Cmd; BranchType Path; };

		static void Project(const ChartCourse& source, BranchType type, ChartCourse& out)
		{
			const bool lastTiming = source.LastPathTiming();
			std::map<Beat, bool> gogo;
			for (const auto& range : source.GoGoRanges)
			{
				gogo[range.BeatTime] = true;
				gogo[range.GetEnd()] = false;
			}
			auto delayShift = [&](Beat at, Time delay, Tempo bpm, Complex hiSpeed)
			{
				if (source.Compat == TjaCompat::Jiro1 || source.Compat == TjaCompat::Jiro2)
					delay = Time::FromSec(std::trunc(delay.Seconds * 1000) / 1000);
				const Complex distance = lastTiming || delay < Time::Zero() ?
					hiSpeed * static_cast<f32>(delay.Seconds * bpm.BPM / 60.0) : Complex{ 0, 0 };
				return Shift{ at, delay, distance };
			};
			std::vector<Shift> shifts;
			std::vector<SharedEvent> shared;
			for (const auto& [at, cmd] : source.ExtraCommands)
				if (cmd.Type == Kind::Unknown && cmd.Param.RawLine == "#GOGOEND") gogo[at] = false;
			auto effects = gogo;

			for (const auto& area : source.Branches)
			{
				const Beat start = area.Start, end = area.End;
				const auto firstShared = shared.size();
				Time startDelay = Time::Zero();
				State entry;
				entry.At = start;
				entry.BPM = TempoOrDefault(out.TempoMap.Tempo.TryFindLastAtBeat(start));
				entry.Meter = area.EntryMeter.value_or(TimeSignatureOrDefault(out.TempoMap.Signature.TryFindLastAtBeat(start)));
				entry.HiSpeed = HiSpeedOrDefault(out.TempoMap.HiSpeed.TryFindLastAtBeat(start));
				entry.Speed = ScrollOrDefault(out.ScrollChanges.TryFindLastAtBeat(start));
				entry.Method = ScrollTypeOrDefault(out.ScrollTypes.TryFindLastAtBeat(start));
				entry.Game = out.GameTypeAt(start);
				entry.Sudden = SuddenOrDefault(out.SuddenChanges.TryFindLastAtBeat(start));
				entry.BarLine = VisibleOrDefault(out.BarLineChanges.TryFindLastAtBeat(start));
				if (auto it = gogo.upper_bound(start); it != gogo.begin()) entry.GoGo = std::prev(it)->second;
				for (const auto& [at, cmd] : out.ExtraCommands)
				{
					if (at > start) break;
					if (cmd.Type == Kind::ChangeDirection) entry.Direction = cmd.Param.ChangeDirection.Direction;
				}

				auto apply = [&](State& state, Beat at, const Command& cmd, BranchType route)
				{
					const bool selected = route == type || route == BranchType::Count;
					state.Advance(at);
					const auto& p = cmd.Param;
					if (SharedBranchEvent(cmd.Type) || (lastTiming && (cmd.Type == Kind::GoGoStart || cmd.Type == Kind::GoGoEnd)))
						shared.push_back({ start, at, state.Elapsed, &cmd, route });
					switch (cmd.Type)
					{
					case Kind::BranchLevelHold:
						// OpenTaiko locks the path when the decision is made.
						if (selected) InsertExtra(out.ExtraCommands, start, cmd);
						break;
					case Kind::ChangeTempo: state.BPM = p.ChangeTempo.Value; break;
					case Kind::ChangeTimeSignature: state.Meter = p.ChangeTimeSignature.Value; break;
					case Kind::ChangeHiSpeed: state.HiSpeed = p.ChangeHiSpeed.Value; break;
					case Kind::ChangeScrollSpeed: state.Speed = p.ChangeScrollSpeed.Value; break;
					case Kind::ChangeGameType: state.Game = p.ChangeGameType.Value; break;
					case Kind::ChangeBarLine: state.BarLine = p.ChangeBarLine.Visible; break;
					case Kind::SetSudden: state.Sudden = p.SetSudden; break;
					case Kind::ChangeDirection: state.Direction = p.ChangeDirection.Direction; break;
					case Kind::NMScroll: state.Method = ScrollMethod::NMSCROLL; break;
					case Kind::HBScroll: state.Method = ScrollMethod::HBSCROLL; break;
					case Kind::BMScroll: state.Method = ScrollMethod::BMSCROLL; break;
					case Kind::GoGoStart: state.GoGo = true; break;
					case Kind::GoGoEnd: state.GoGo = false; break;
					case Kind::ChangeDelay:
					{
						const auto shift = delayShift(at, p.ChangeDelay.Value, state.BPM, state.HiSpeed);
						state.Elapsed += shift.Elapsed;
						state.Distance = state.Distance + shift.Scroll;
						if (selected)
						{
							if (at == start) startDelay += shift.Elapsed;
							shifts.push_back(shift);
						}
						break;
					}
					default: break;
					}
				};

				auto publish = [&](Beat at, const State& old, const State& now, Kind authored = Kind::Unknown)
				{
					// Commands following the join take precedence over restoration.
					const bool join = at == end;
					auto put = [&](auto& dest, const auto& common, const auto& value)
					{
						if (!join || !common.TryFindExactAtBeat(at)) dest.InsertOrUpdate(value);
					};
					if (old.BPM.BPM != now.BPM.BPM || authored == Kind::ChangeTempo)
						put(out.TempoMap.Tempo, source.TempoMap.Tempo, TempoChange{ at, now.BPM });
					if (old.HiSpeed != now.HiSpeed || authored == Kind::ChangeHiSpeed)
						put(out.TempoMap.HiSpeed, source.TempoMap.HiSpeed, HiSpeedChange{ at, now.HiSpeed });
					if (old.Meter != now.Meter || authored == Kind::ChangeTimeSignature)
						put(out.TempoMap.Signature, source.TempoMap.Signature, TimeSignatureChange{ at, now.Meter });
					if (old.Speed != now.Speed || authored == Kind::ChangeScrollSpeed)
						put(out.ScrollChanges, source.ScrollChanges, ScrollChange{ at, now.Speed });
					if (old.Method != now.Method || authored == Kind::NMScroll || authored == Kind::HBScroll || authored == Kind::BMScroll)
						put(out.ScrollTypes, source.ScrollTypes, ScrollType{ at, now.Method });
					if (old.Game != now.Game || authored == Kind::ChangeGameType)
						put(out.GameTypeChanges, source.GameTypeChanges, GameTypeChange{ at, now.Game });
					if (old.BarLine != now.BarLine || authored == Kind::ChangeBarLine)
						put(out.BarLineChanges, source.BarLineChanges, BarLineChange{ at, now.BarLine });
					const auto& a = old.Sudden;
					const auto& b = now.Sudden;
					if (a.AppearanceOffset != b.AppearanceOffset || a.MovementOffset != b.MovementOffset || a.HideRoll != b.HideRoll || authored == Kind::SetSudden)
						put(out.SuddenChanges, source.SuddenChanges, SuddenChange{ at, b.AppearanceOffset, b.MovementOffset, b.HideRoll });
					if (old.Direction != now.Direction || authored == Kind::ChangeDirection)
					{
						Command cmd { Kind::ChangeDirection };
						cmd.Param.ChangeDirection.Direction = now.Direction;
						if (!join || std::none_of(source.ExtraCommands.begin(), source.ExtraCommands.end(),
							[&](const auto& e) { return e.first == at && e.second.Type == Kind::ChangeDirection; }))
							InsertExtra(out.ExtraCommands, at, cmd);
					}
					if ((old.GoGo != now.GoGo || authored == Kind::GoGoStart || authored == Kind::GoGoEnd) && (!join || !effects.count(at)))
						gogo[at] = now.GoGo;
				};

				for (const auto& cmd : area.Prefix)
				{
					const auto before = entry;
					apply(entry, start, cmd, BranchType::Count);
					publish(start, before, entry, cmd.Type);
				}
				if (area.Paths.empty()) continue;
				const auto* selectedPath = area.Path(type);
				if (selectedPath && !selectedPath->Bars.empty())
					erase_remove_if(out.TempoMap.Signature.Sorted, [&](const auto& change) { return area.Contains(change.Beat); });

				State chosen = entry, last = entry, firstTiming = entry, longest = entry;
				size_t maxBars = 0;
				bool gotTiming = false;
				for (const auto& path : area.Paths)
				{
					const bool selected = type == path.Type;
					State state = entry;
					const Beat stop = end - path.ShortBy;
					auto command = path.Commands.begin();
					auto through = [&](Beat until, bool inclusive)
					{
						while (command != path.Commands.end() && (command->first < until || (inclusive && command->first == until)))
						{
							const auto before = state;
							apply(state, command->first, command->second, path.Type);
							if (selected) publish(command->first, before, state, command->second.Type);
							++command;
						}
					};
					for (const auto& bar : path.Bars)
					{
						through(bar.Layout.Start, false);
						state.Advance(bar.Layout.Start);
						if (selected && (bar.Layout.Start == start || bar.Meter != state.Meter || !bar.Layout.Meters.empty()))
							out.TempoMap.Signature.InsertOrUpdate({ bar.Layout.Start, bar.Meter });
						state.Meter = bar.Meter;
					}
					through(stop, true);
					state.Advance(stop);
					if (!path.Boundary.Meters.empty()) state.Meter = path.Boundary.Meters.back().Value;
					if (!gotTiming) { firstTiming = state; gotTiming = stop > start; }
					const auto bars = path.Bars.empty() && stop > start ? size_t(1) : path.Bars.size();
					if (bars > maxBars || (bars == maxBars && state.Elapsed > longest.Elapsed))
					{
						longest = state;
						maxBars = bars;
					}
					last = state;
					if (selected) chosen = state;
				}
				// OpenTaiko uses the last route in OOS/TJAP3. Other modes use the
				// first nonempty path's timing commands and most measures (latest
				// time on ties). End-of-file forces the latter clock in every mode.
				const bool eof = area.Open && &area == &source.Branches.back();
				const auto& clock = lastTiming && !eof ? last : longest;
				// BeatToTime(start) already includes the selected path's initial delays.
				for (auto i = firstShared; i < shared.size(); ++i) shared[i].Elapsed -= startDelay;
				chosen.Advance(end);
				if (chosen.Elapsed != clock.Elapsed || chosen.Distance != clock.Distance)
					shifts.push_back({ end, clock.Elapsed - chosen.Elapsed, clock.Distance - chosen.Distance });
				if (!lastTiming) last.BPM = firstTiming.BPM;
				// A changed path meter can cause the writer to restore the existing
				// shared grid explicitly at #BRANCHEND.
				last.Meter = TimeSignatureOrDefault(source.TempoMap.Signature.TryFindLastAtBeat(end));
				chosen.Meter = TimeSignatureOrDefault(out.TempoMap.Signature.TryFindLastAtBeat(end));
				publish(end, chosen, last);
			}

			// Shared delays also affect the clock, including commands before a
			// split or after a join with no note on the same beat.
			const auto localCount = shifts.size();
			for (const auto& [at, cmd] : source.ExtraCommands)
				if (cmd.Type == Kind::ChangeDelay)
					shifts.push_back(delayShift(at, cmd.Param.ChangeDelay.Value,
						TempoOrDefault(out.TempoMap.Tempo.TryFindLastAtBeat(at)),
						HiSpeedOrDefault(out.TempoMap.HiSpeed.TryFindLastAtBeat(at))));
			std::inplace_merge(shifts.begin(), shifts.begin() + localCount, shifts.end(),
				[](const auto& a, const auto& b) { return a.At < b.At; });
			out.TempoMap.RebuildAccelerationStructure(shifts);
			for (const auto& event : shared)
			{
				const auto& cmd = *event.Cmd;
				const Time when = out.TempoMap.BeatToTime(event.Start) + event.Elapsed;
				Beat at = event.BeatTime;
				if (std::abs((out.TempoMap.BeatToTime(at) - when).Seconds) > 1e-8)
					at = Max(Beat::Zero(), out.TempoMap.TimeToBeat(when));
				if (SharedBranchEvent(cmd.Type) && event.Path != BranchType::Count)
					out.SharedMarkers.push_back({ at, event.BeatTime, event.Path, cmd.Type });
				if (cmd.Type == Kind::SetJPOSScroll)
					out.JPOSScrollChanges.InsertOrUpdate({ at, cmd.Param.ChangeJPOSScroll.Move, cmd.Param.ChangeJPOSScroll.Duration.ToSec_F32() });
				else if (cmd.Type == Kind::SetLyricLine) out.Lyrics.InsertOrUpdate({ at, cmd.Param.SetLyricLine.Value });
				else if (cmd.Type == Kind::ResetAccuracyValues) InsertExtra(out.ExtraCommands, at, cmd);
				else effects[at] = cmd.Type == Kind::GoGoStart;
			}
			const auto finish = Max(source.ImportedEndBeat, FindCourseMaxUsedBeat(source));
			Ranges(gogo, finish, out.GoGoRanges);
			if (lastTiming) Ranges(effects, finish, out.PreviewGoGoEffects.emplace());
		}
	}

	// Flatten a single playable lane for the existing preview, minimap and audio.
	void ChartCourse::ProjectBranch(BranchType type, ChartCourse& result) const
	{
		using Kind = TJA::ParsedChartCommandType;
		result = *this;
		result.Branches.clear();
		auto& notes = result.Notes_Normal.Sorted;
		if (type != BranchType::Normal)
		{
			erase_remove_if(notes, [&](const Note& n) { return BranchAt(n.BeatTime) != nullptr; });
			const auto middle = notes.size();
			const auto& local = GetNotes(type);
			notes.insert(notes.end(), local.begin(), local.end());
			std::inplace_merge(notes.begin(), notes.begin() + middle, notes.end(),
				[](const Note& a, const Note& b) { return a.BeatTime < b.BeatTime; });
		}
		result.Notes_Expert.Sorted.clear();
		result.Notes_Master.Sorted.clear();

		BranchPlayback::Project(*this, type, result);
		Time sharedDelay = Time::Zero();
		auto shared = ExtraCommands.begin();
		for (auto& note : notes)
		{
			while (shared != ExtraCommands.end() && shared->first <= note.BeatTime)
			{
				if (shared->second.Type == Kind::ChangeDelay) sharedDelay = shared->second.Param.ChangeDelay.Value;
				++shared;
			}
			// The legacy importer mirrors the last shared delay onto each note.
			// The projected tempo map already includes it.
			if (note.TimeOffset == sharedDelay) note.TimeOffset = Time::Zero();
			if (auto it = SharedBalloonCounts.find(note.BeatTime); it != SharedBalloonCounts.end() && note.BalloonPopCount == it->second[0])
				note.BalloonPopCount = it->second[EnumToIndex(type)];
		}
		result.RecalculateNoteStates(BranchType::Normal);
	}

	bool ChartCourse::LevelHeldAt(Beat split) const
	{
		using Kind = TJA::ParsedChartCommandType;
		bool held = false;
		for (const auto& [at, cmd] : ExtraCommands)
		{
			if (at >= split) break;
			if (cmd.Type == Kind::BranchLevelHold) held = true;
			if (cmd.Type == Kind::SetNextSong) held = false;
		}
		return held;
	}

	// OpenTaiko delays roll decisions until the last roll in the preceding
	// measure has ended. Count the same automatic hits as the preview lane.
	i64 ChartCourse::PreviewRollHits(const ChartCourse& lane, const BranchRange& area, const TJA::BranchCondition& rule, Beat interval) const
	{
		using Kind = TJA::ParsedChartCommandType;
		Beat judge = Beat::Zero(), reset = Beat::Zero();
		lane.TempoMap.ForEachBeatBar([&](const SortedTempoMap::ForEachBeatBarData& bar)
		{
			if (bar.Beat >= area.Start) return ControlFlow::Break;
			judge = bar.Beat;
			return ControlFlow::Continue;
		});
		for (const auto& n : lane.Notes_Normal)
		{
			if (n.BeatTime >= area.Start) break;
			if (IsLongNote(n.Type)) judge = Max(judge, Min(n.GetEnd(), area.Start));
		}
		auto section = [&](Beat beat, Kind kind)
		{
			if (beat <= judge && (kind == Kind::ResetAccuracyValues || kind == Kind::SetNextSong)) reset = Max(reset, beat);
		};
		for (const auto& [at, cmd] : lane.ExtraCommands) section(at, cmd.Type);
		const bool balloon = ASCII::MatchesInsensitive(rule.Type, "rb");
		const bool big = !rule.Type.empty() && rule.Type.front() == 'R';
		i64 hits = 0;
		for (const auto& n : lane.Notes_Normal)
		{
			if (n.BeatTime >= judge) break;
			if (n.GetEnd() < reset || (big && !IsBigNote(n.Type)) || !IsLongNote(n.Type) || n.BeatDuration <= Beat::Zero()) continue;
			if (balloon)
			{
				if (!IsBalloonNote(n.Type) || n.BalloonPopCount <= 0) continue;
				interval = n.BeatDuration / n.BalloonPopCount;
			}
			else if (!IsDrumrollNote(n.Type)) continue;
			const Beat skipped = Max(Beat::Zero(), reset - n.BeatTime);
			const i64 first = skipped / interval + ((skipped / interval) * interval < skipped);
			const i64 last = balloon ? n.BalloonPopCount - 1 : n.BeatDuration / interval;
			hits += Max(i64(0), last - first + 1);
		}
		return hits;
	}

	namespace BranchIO
	{
		using Command = TJA::ParsedChartCommand;
		using Kind = TJA::ParsedChartCommandType;
		using Measure = TJA::ConvertedMeasure;
		constexpr bool Selector(Kind kind) { return kind >= Kind::BranchNormal && kind <= Kind::BranchMaster; }

		struct Block
		{
			size_t Bar = 0;
			i32 Line = -1;
			std::vector<TJA::ConvertedCourse> Routes;
			BranchRange Range;
		};

		// The shared course gets empty measures for the longest path. In particular
		// #M/#E without #N is different from an empty forced decision.
		static bool Split(const TJA::ParsedTJA& document, const TJA::ParsedCourse& source, TJA::ParsedCourse& common,
			std::vector<Block>& blocks, TJA::ErrorList* warnings, std::string* error)
		{
			common.Metadata = source.Metadata;
			const auto& commands = source.ChartCommands;
			TimeSignature meter = TJA::DefaultTimeSignature;
			size_t bar = 0;
			bool partial = false;
			auto fail = [&](const Command& c, const char* message)
			{
				if (error) *error = "Line " + std::to_string(c.SourceLine + 1) + " - " + message;
				return false;
			};
			for (size_t i = 0; i < commands.size();)
			{
				const auto& command = commands[i++];
				if (command.Type == Kind::BranchEnd) return fail(command, "Unexpected #BRANCHEND without a branch.");
				if (Selector(command.Type)) return fail(command, "Route selector without a #BRANCHSTART.");
				if (command.Type != Kind::BranchStart)
				{
					if (command.Type == Kind::MeasureEnd) { ++bar; partial = false; }
					if (command.Type == Kind::MeasureNotes && !command.Param.MeasureNotes.Notes.empty()) partial = true;
					if (command.Type == Kind::ChangeTimeSignature) meter = command.Param.ChangeTimeSignature.Value;
					common.ChartCommands.push_back(command);
					continue;
				}
				if (partial) return fail(command, "#BRANCHSTART splits an unfinished measure. Check the preceding comma.");
				auto& block = blocks.emplace_back();
				block.Bar = bar;
				block.Line = command.SourceLine;
				auto& area = block.Range;
				area.Condition = command.Param.RawLine;
				area.EntryMeter = meter;
				size_t longest = 0;
				Beat duration = Beat::Zero();
				while (i < commands.size() && commands[i].Type != Kind::BranchStart && commands[i].Type != Kind::BranchEnd)
				{
					const auto& selector = commands[i++];
					if (!Selector(selector.Type))
					{
						if (selector.Type == Kind::MeasureNotes || selector.Type == Kind::MeasureEnd)
							return fail(selector, "Expected #N, #E or #M before the first path's notes.");
						area.Prefix.push_back(selector);
						if (selector.Type == Kind::ChangeTimeSignature) meter = selector.Param.ChangeTimeSignature.Value;
						continue;
					}
					const auto type = static_cast<BranchType>(EnumToIndex(selector.Type) - EnumToIndex(Kind::BranchNormal));
					if (area.Path(type)) return fail(selector, "The same path is defined twice in this branch.");
					area.Paths.push_back({ type });
					TJA::ParsedCourse input;
					while (i < commands.size() && !Selector(commands[i].Type) && commands[i].Type != Kind::BranchStart && commands[i].Type != Kind::BranchEnd)
						input.ChartCommands.push_back(commands[i++]);
					auto& route = block.Routes.emplace_back(TJA::ConvertParsedToConvertedCourse(document, input, &meter));
					auto& last = route.Measures.back();
					if (last.Layout.Slots && !(last.Layout.Slots == 1 && last.Notes.size() == 1 && last.Notes[0].Type == TJA::NoteType::End_BalloonOrDrumroll))
					{
						if (i != commands.size()) return fail(selector, "Unfinished route measure. Check the comma before the next branch command.");
						Measure sentinel {};
						sentinel.StartTime = last.StartTime + last.Layout.Duration;
						route.Measures.push_back(std::move(sentinel));
					}
					if (route.Measures.back().StartTime > duration)
					{
						duration = route.Measures.back().StartTime;
						longest = block.Routes.size() - 1;
					}
				}
				area.Open = i == commands.size() || commands[i].Type == Kind::BranchStart;
				if (!area.Open) ++i;
				if (block.Routes.empty())
				{
					// Empty forced decisions are point events. Reserve their exact order
					// between commands on the same beat, including at an implicit join.
					if (area.Prefix.empty())
					{
						common.ChartCommands.push_back(command);
						if (!area.Open) common.ChartCommands.push_back({ Kind::BranchEnd });
					}
					continue;
				}
				TimeSignature active = *area.EntryMeter;
				auto setMeter = [&](TimeSignature value)
				{
					if (value == active) return;
					Command change { Kind::ChangeTimeSignature };
					change.Param.ChangeTimeSignature.Value = active = value;
					common.ChartCommands.push_back(std::move(change));
				};
				for (const auto& measure : block.Routes[longest].Measures)
				{
					if (measure.StartTime >= duration) break;
					setMeter(measure.TimeSignature);
					common.ChartCommands.push_back({ Kind::MeasureEnd });
					++bar;
				}
				const auto compat = ChartCompat(document.Metadata.Others);
				const bool last = compat == TjaCompat::OOS || compat == TjaCompat::TJAP3;
				auto timing = block.Routes.begin();
				while (timing + 1 != block.Routes.end() && timing->Measures.size() == 1) ++timing;
				meter = (last ? block.Routes.back() : *timing).Measures.back().TimeSignature;
				setMeter(meter);
				for (size_t p = 0; p < block.Routes.size(); ++p)
				{
					auto& path = area.Paths[p];
					path.ShortBy = duration - block.Routes[p].Measures.back().StartTime;
					if (path.ShortBy > Beat::Zero() && warnings)
						warnings->Push(block.Line, "Path #%c ends earlier than the longest path. Its original length is preserved.", "NEM"[EnumToIndex(path.Type)]);
				}
			}
			return true;
		}

		static bool Import(ChartCourse& course, const TJA::ConvertedCourse& common, std::vector<Block>& blocks,
			TJA::ErrorList* warnings, std::string* error)
		{
			for (auto& block : blocks)
			{
				auto& area = block.Range;
				area.Start = area.End = common.Measures[block.Bar].StartTime;
				size_t join = block.Bar;
				for (const auto& route : block.Routes)
				{
					const auto end = area.Start + route.Measures.back().StartTime;
					if (end > area.End)
					{
						area.End = end;
						join = block.Bar + route.Measures.size() - 1;
					}
				}
				const auto& after = common.Measures[join].Notes;
				area.SharedRollEnd = !after.empty() && after.front().TimeWithinMeasure == Beat::Zero() &&
					after.front().Type == TJA::NoteType::End_BalloonOrDrumroll;
				for (size_t p = 0; p < block.Routes.size(); ++p)
				{
					auto& path = area.Paths[p];
					auto& notes = course.GetNotes(path.Type).Sorted;
					auto& measures = block.Routes[p].Measures;
					const size_t first = notes.size();
					for (auto& measure : measures)
					{
						const Beat start = area.Start + measure.StartTime;
						if (&measure == &measures.back()) path.Boundary = std::move(measure.Layout);
						else
						{
							measure.Layout.Start = start;
							path.Bars.push_back({ measure.TimeSignature, std::move(measure.Layout) });
						}
						for (auto& [offset, cmd] : measure.ExtraCommands)
						{
							path.Commands.emplace_back(start + offset, std::move(cmd));
						}
						for (auto& src : measure.Notes)
						{
							Beat at = start + src.TimeWithinMeasure;
							if (src.Type == TJA::NoteType::End_BalloonOrDrumroll)
							{
								if (notes.size() == first || !IsLongNote(notes.back().Type) || notes.back().BeatDuration > Beat::Zero())
								{
									if (error) *error = "Unmatched roll end in branch at beat " + at.ToString() + ".";
									return false;
								}
								notes.back().BeatDuration = at - notes.back().BeatTime;
							}
							else if (auto type = ConvertTJANoteType(src.Type); type != NoteType::Count)
							{
								auto& note = notes.emplace_back();
								note.BeatTime = at;
								note.Type = type;
							}
						}
					}
					if (notes.size() > first && IsLongNote(notes.back().Type) && notes.back().BeatDuration == Beat::Zero())
					{
						if (area.SharedRollEnd && path.ShortBy == Beat::Zero()) notes.back().BeatDuration = area.End - notes.back().BeatTime;
						else if (warnings) warnings->Push(block.Line, "Unterminated roll on path #%c at beat %s.", "NEM"[EnumToIndex(path.Type)], notes.back().BeatTime.ToString().c_str());
					}
				}
				if (warnings && !area.Paths.empty())
				{
					auto goGoChanges = [](const BranchPath& path)
					{
						std::vector<std::pair<Beat, Kind>> changes;
						for (const auto& [beat, cmd] : path.Commands)
							if (cmd.Type == Kind::GoGoStart || cmd.Type == Kind::GoGoEnd) changes.emplace_back(beat, cmd.Type);
						return changes;
					};
					const auto first = goGoChanges(area.Paths.front());
					if (std::any_of(area.Paths.begin() + 1, area.Paths.end(), [&](const auto& p) { return goGoChanges(p) != first; }))
						warnings->Push(block.Line, course.LastPathTiming() ?
							"Go-Go timing differs by path. OpenTaiko shares Go-Go effects in OOS and TJAP3." :
							"Go-Go timing differs by path. Preview each path to check its intervals.");
					for (const auto& path : area.Paths)
						for (const auto& [beat, cmd] : path.Commands)
							if (SharedBranchEvent(cmd.Type))
								warnings->Push(cmd.SourceLine, "%s on #%c affects all paths at this song time.",
									cmd.Type == Kind::SetJPOSScroll ? "#JPOSSCROLL" : cmd.Type == Kind::SetLyricLine ? "#LYRIC" : "#SECTION",
									"NEM"[EnumToIndex(path.Type)]);
				}
				course.Branches.push_back(std::move(area));
			}
			if (!blocks.empty())
				std::stable_sort(course.Notes_Normal.begin(), course.Notes_Normal.end(), [](const Note& a, const Note& b) { return a.BeatTime < b.BeatTime; });
			return true;
		}

		// One counter for a common BALLOON list, and one per playable path for
		// BALLOONNOR/EXP/MAS. Shared symbols occur only once in the text.
		template<class Course, typename Func>
		static void ForEachBalloon(Course& course, Func visit)
		{
			size_t next[3] = {};
			auto through = [&](BranchType type, const Beat* end, bool shared)
			{
				auto& list = course.GetNotes(type);
				size_t& i = next[EnumToIndex(type)];
				while (i < list.size() && (!end || list[i].BeatTime < *end))
				{
					auto& note = list[i++];
					if (IsBalloonNote(note.Type)) visit(note, shared, EnumToIndex(type));
				}
			};
			for (const auto& area : course.Branches)
			{
				through(BranchType::Normal, &area.Start, true);
				for (const auto& path : area.Paths) through(path.Type, &area.End, false);
			}
			through(BranchType::Normal, nullptr, true);
		}

		static void ReadBalloons(ChartCourse& course, const TJA::ParsedCourseMetadata& meta, TJA::ErrorList* warnings)
		{
			course.SeparateBalloons = meta.BALLOON.empty() && (!meta.BALLOON_Normal.empty() ||
				!meta.BALLOON_Expert.empty() || !meta.BALLOON_Master.empty());
			const std::vector<i32>* counts[] = { &meta.BALLOON_Normal, &meta.BALLOON_Expert, &meta.BALLOON_Master };
			size_t next[3] = {};
			auto take = [&](const std::vector<i32>& values, size_t i, Beat at)
			{
				if (i < values.size()) return values[i];
				if (warnings) warnings->Push(-1, "Missing balloon count at beat %s. Using 5 hits.", at.ToString().c_str());
				return 5;
			};
			ForEachBalloon(course, [&](Note& note, bool shared, size_t route)
			{
				if (!course.SeparateBalloons)
					note.BalloonPopCount = take(meta.BALLOON, next[0]++, note.BeatTime);
				else if (!shared)
					note.BalloonPopCount = take(*counts[route], next[route]++, note.BeatTime);
				else
				{
					std::array<i32, 3> pops;
					for (size_t i = 0; i < 3; ++i) pops[i] = take(*counts[i], next[i]++, note.BeatTime);
					note.BalloonPopCount = pops[0];
					if (pops[0] != pops[1] || pops[0] != pops[2]) course.SharedBalloonCounts[note.BeatTime] = pops;
				}
			});
		}

		static void WriteBalloons(const ChartCourse& course, TJA::ParsedCourseMetadata& meta)
		{
			std::vector<i32>* counts[] = { &meta.BALLOON_Normal, &meta.BALLOON_Expert, &meta.BALLOON_Master };
			ForEachBalloon(course, [&](const Note& note, bool shared, size_t route)
			{
				if (!course.SeparateBalloons) meta.BALLOON.push_back(note.BalloonPopCount);
				else if (!shared) counts[route]->push_back(note.BalloonPopCount);
				else
				{
					auto it = course.SharedBalloonCounts.find(note.BeatTime);
					for (size_t i = 0; i < 3; ++i)
						counts[i]->push_back(it != course.SharedBalloonCounts.end() && it->second[0] == note.BalloonPopCount ?
							it->second[i] : note.BalloonPopCount);
				}
			});
		}

		// Commands at the start of a split belong before the selectors. In particular
		// a shared #GOGOSTART must not turn into three nested #GOGOSTARTs.
		static Measure TakeSharedStart(Measure& bar)
		{
			Measure start {};
			start.StartTime = bar.StartTime;
			start.TimeSignature = bar.TimeSignature;
			start.Layout = bar.Layout;
			start.EndOnly = true;
			auto take = [](auto& from, auto& to, auto atStart)
			{
				auto split = std::stable_partition(from.begin(), from.end(), atStart);
				to.assign(from.begin(), split);
				from.erase(from.begin(), split);
			};
			auto event = [&](auto member) { take(bar.*member, start.*member, [](const auto& v) { return v.TimeWithinMeasure == Beat::Zero(); }); };
			event(&Measure::TempoChanges);
			event(&Measure::HiSpeedChanges);
			event(&Measure::DelayChanges);
			event(&Measure::ScrollChanges);
			event(&Measure::ScrollTypes);
			event(&Measure::GameTypeChanges);
			event(&Measure::SuddenChanges);
			event(&Measure::JPOSScrollChanges);
			event(&Measure::BarLineChanges);
			event(&Measure::LyricChanges);
			event(&Measure::GoGoChanges);
			take(bar.ExtraCommands, start.ExtraCommands, [](const auto& v) { return v.first == Beat::Zero(); });
			bar.Layout.Meters.clear();
			return start;
		}

		static bool Write(const ChartCourse& course, std::vector<Measure>& common, std::vector<Command>& output, std::string* error)
		{
			if (course.Branches.empty()) return TJA::ConvertConvertedMeasuresToParsedCommands(common, output, error);
			auto fail = [&](std::string message) { if (error) *error = std::move(message); return false; };
			size_t cursor = 0;
			TimeSignature meter = TJA::DefaultTimeSignature;
			auto sharedUntil = [&](Beat end, bool finish)
			{
				size_t first = cursor;
				while (cursor < common.size() && (finish || common[cursor].StartTime < end)) ++cursor;
				if (first != cursor)
				{
					std::vector<Measure> bars(std::make_move_iterator(common.begin() + first), std::make_move_iterator(common.begin() + cursor));
					if (!TJA::ConvertConvertedMeasuresToParsedCommands(bars, output, error, meter)) return false;
					meter = bars.back().TimeSignature;
				}
				return true;
			};
			const Beat finalBeat = common.back().EndOnly ? common.back().StartTime :
				common.back().StartTime + abs(common.back().TimeSignature.GetDurationPerBar());
			for (const auto& area : course.Branches)
			{
				if (!sharedUntil(area.Start, false)) return false;
				const size_t first = cursor;
				while (cursor < common.size() && common[cursor].StartTime < area.End) ++cursor;
				if ((first == common.size() ? finalBeat : common[first].StartTime) != area.Start ||
					(cursor == common.size() ? finalBeat : common[cursor].StartTime) != area.End)
					return fail("Branch at beat " + area.Start.ToString() + " must start and end on bar lines.");
				if (area.Paths.empty() && area.Prefix.empty() && first < common.size())
				{
					Command decision { Kind::BranchStart };
					decision.Param.RawLine = area.Condition;
					common[first].ExtraCommands.emplace_back(Beat::Zero(), std::move(decision));
					if (!area.Open) common[first].ExtraCommands.emplace_back(Beat::Zero(), Command { Kind::BranchEnd });
					continue;
				}
				if (first < cursor)
				{
					auto start = TakeSharedStart(common[first]);
					// The shared time axis follows the longest path. Its first meter
					// change belongs inside that path, not before the decision.
					if (first < cursor && area.EntryMeter && start.TimeSignature != *area.EntryMeter)
					{
						start.TimeSignature = *area.EntryMeter;
					}
					if (!TJA::ConvertConvertedMeasuresToParsedCommands({ start }, output, error, meter)) return false;
					meter = start.TimeSignature;
				}
				Command start { Kind::BranchStart };
				start.Param.RawLine = area.Condition;
				output.push_back(std::move(start));
				output.insert(output.end(), area.Prefix.begin(), area.Prefix.end());
				for (const auto& cmd : area.Prefix)
					if (cmd.Type == Kind::ChangeTimeSignature) meter = cmd.Param.ChangeTimeSignature.Value;
				const auto sharedPath = std::find_if(area.Paths.begin(), area.Paths.end(), [](const auto& p) { return p.ShortBy == Beat::Zero(); });
				for (const auto& path : area.Paths)
				{
					output.push_back(Command { static_cast<Kind>(EnumToIndex(Kind::BranchNormal) + EnumToIndex(path.Type)) });
					std::vector<Measure> bars;
					const Beat end = area.End - path.ShortBy;
					const bool ownLayout = !path.Bars.empty() && path.Bars.front().Layout.Start == area.Start &&
						path.Bars.back().Layout.Start + path.Bars.back().Layout.Duration == end;
					for (size_t j = 0; ownLayout ? j < path.Bars.size() : first + j < cursor; ++j)
					{
						const auto at = ownLayout ? path.Bars[j].Layout.Start : common[first + j].StartTime;
						if (at >= end) break;
						auto& bar = bars.emplace_back();
						if (!ownLayout) bar = common[first + j];
						if (ownLayout)
						{
							bar.StartTime = at;
							bar.TimeSignature = path.Bars[j].Meter;
							bar.Layout = path.Bars[j].Layout;
						}
					}
					// Keep commands and roll tails at the join on the path that owns them.
					auto& boundary = bars.emplace_back();
					boundary.StartTime = end;
					boundary.TimeSignature = bars.size() == 1 ? meter : bars[bars.size() - 2].TimeSignature;
					boundary.EndOnly = true;
					boundary.Layout = path.Boundary;
					if (!boundary.Layout.Meters.empty()) boundary.TimeSignature = boundary.Layout.Meters.back().Value;
					auto barAt = [&](Beat at) -> Measure&
					{
						return *std::prev(std::upper_bound(bars.begin(), bars.end(), at,
							[](Beat b, const Measure& bar) { return b < bar.StartTime; }));
					};
					// Shared edits inside a branch may fall in a different bar on
					// another path. Map by exact beat, never by the bar's index.
					if (ownLayout)
					{
						for (size_t j = first; j < cursor; ++j)
						{
							const auto& src = common[j];
							if (src.StartTime >= end) break;
							auto copy = [&](auto member)
							{
								for (auto event : src.*member)
								{
									const auto at = src.StartTime + event.TimeWithinMeasure;
									if (at >= end) continue;
									auto& dest = barAt(at);
									event.TimeWithinMeasure = at - dest.StartTime;
									(dest.*member).push_back(std::move(event));
								}
							};
							copy(&Measure::Notes);
							copy(&Measure::TempoChanges);
							copy(&Measure::HiSpeedChanges);
							copy(&Measure::DelayChanges);
							copy(&Measure::ScrollChanges);
							copy(&Measure::ScrollTypes);
							copy(&Measure::GameTypeChanges);
							copy(&Measure::SuddenChanges);
							copy(&Measure::JPOSScrollChanges);
							copy(&Measure::BarLineChanges);
							copy(&Measure::LyricChanges);
							copy(&Measure::GoGoChanges);
							for (const auto& [offset, command] : src.ExtraCommands)
							{
								const auto at = src.StartTime + offset;
								if (at >= end) continue;
								auto& dest = barAt(at);
								dest.ExtraCommands.emplace_back(at - dest.StartTime, command);
							}
						}
					}
					// New song-wide edits need a single location in the file. Keep
					// already authored commands below on their original paths.
					if (sharedPath != area.Paths.end() && &path != &*sharedPath)
						for (auto& bar : bars)
						{
							bar.JPOSScrollChanges.clear();
							bar.LyricChanges.clear();
							erase_remove_if(bar.ExtraCommands, [](const auto& e) { return SharedBranchEvent(e.second.Type); });
						}
					for (const auto& [at, event] : path.Commands)
					{
						auto& bar = barAt(at);
						bar.ExtraCommands.emplace_back(at - bar.StartTime, event);
					}
					const auto& notes = course.GetNotes(path.Type);
					auto it = std::lower_bound(notes.begin(), notes.end(), area.Start, [](const Note& n, Beat b) { return n.BeatTime < b; });
					auto extra = course.ExtraCommands.begin();
					Time inheritedDelay = Time::Zero();
					for (; it != notes.end() && it->BeatTime < end; ++it)
					{
						auto& bar = barAt(it->BeatTime);
						bar.Notes.push_back({ it->BeatTime - bar.StartTime, ConvertTJANoteType(it->Type) });
						while (extra != course.ExtraCommands.end() && extra->first <= it->BeatTime)
						{
							if (extra->second.Type == Kind::ChangeDelay) inheritedDelay = extra->second.Param.ChangeDelay.Value;
							++extra;
						}
						if (it->TimeOffset != Time::Zero() && it->TimeOffset != inheritedDelay)
							bar.DelayChanges.push_back({ it->BeatTime - bar.StartTime, it->TimeOffset });
						if (it->BeatDuration > Beat::Zero())
						{
							if (area.SharedRollEnd && it->GetEnd() == area.End && cursor < common.size())
							{
								auto& shared = common[cursor].Notes;
								if (shared.empty() || shared.front().TimeWithinMeasure != Beat::Zero())
									shared.insert(shared.begin(), { Beat::Zero(), TJA::NoteType::End_BalloonOrDrumroll });
								if (shared.front().Type == TJA::NoteType::End_BalloonOrDrumroll) continue;
							}
							auto& tail = barAt(it->GetEnd());
							tail.Notes.push_back({ it->GetEnd() - tail.StartTime, TJA::NoteType::End_BalloonOrDrumroll });
						}
					}
					if (!TJA::ConvertConvertedMeasuresToParsedCommands(bars, output, error, meter)) return false;
				}
				if (first < cursor)
				{
					const BranchPath* timing = &area.Paths.back();
					if (!course.LastPathTiming())
						for (const auto& path : area.Paths)
							if (area.End - path.ShortBy > area.Start) { timing = &path; break; }
					if (!timing->Boundary.Meters.empty()) meter = timing->Boundary.Meters.back().Value;
					else if (!timing->Bars.empty()) meter = timing->Bars.back().Meter;
					else if (area.End - timing->ShortBy > area.Start) meter = common[cursor - 1].TimeSignature;
				}
				// A new shared bar after a formerly open branch must not become part of its last path.
				const bool trailing = &area == &course.Branches.back() ? cursor < common.size() && !common[cursor].EndOnly :
					(&area + 1)->Start > area.End;
				if (!area.Open || trailing) output.push_back({ Kind::BranchEnd });
			}
			return sharedUntil(Beat::Zero(), true);
		}
	}
}
