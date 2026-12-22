	// Included inside PeepoDrumKit next to the other Inspector property widgets.
	namespace Interpolation
	{
		struct Selection
		{
			std::vector<Point> Points;
			std::vector<std::pair<GenericList, size_t>> Keys;
			const ChartCourse* Course = nullptr;
			BranchType Branch = {};
			u64 Revision = 0;
			std::string Problem, Error;
			int Frame = -1;
			bool Bpm = false;
			ImGuiID Editing = 0;
			MultiEditDataUnion Ends = {};
		};

		struct Editor
		{
			Library Functions;
			Selection Selections[EnumCount<GenericMember>][2];
			size_t LastChoice[EnumCount<GenericMember>][2] = {};
			size_t Editing = SIZE_MAX, Source = SIZE_MAX;
			Curve Draft;
			std::string Error, SaveError;
			bool ConfirmDelete = false;

			void Start(size_t index, bool edit)
			{
				Source = index;
				Editing = edit ? index : SIZE_MAX;
				Draft.Name = edit ? Functions.Curves[index].Name : "";
				Draft.Expression = index == SIZE_MAX ? "t^3" : Functions.Curves[index].Expression;
				Error = Draft.Function.Compile(Draft.Expression);
				SaveError.clear();
				ConfirmDelete = false;
			}
		};
		static Editor& GetEditor() { static Editor editor; return editor; }

		struct PlotRange
		{
			double Low, High;
			void Include(double value)
			{
				if (!std::isfinite(value)) return;
				Low = std::min(Low, value);
				High = std::max(High, value);
			}
			float Y(double value) const
			{
				if (High == Low) return .5f;
				const double scale = std::isfinite(High - Low) ? 1 : .5;
				return float((High * scale - value * scale) / (High * scale - Low * scale));
			}
		};

		static void DrawLine(const Formula& fn, ImVec2 origin, ImVec2 size, ImU32 color, int stride)
		{
			PlotRange range{ 0, 1 };
			for (double sample : fn.Samples) range.Include(sample);
			ImVec2 last;
			for (int i = 0; i < int(fn.Samples.size()); i += stride)
			{
				ImVec2 p{ origin.x + size.x * i / (fn.Samples.size() - 1), origin.y + size.y * range.Y(fn.Samples[i]) };
				if (i) Gui::GetWindowDrawList()->AddLine(last, p, color, GuiScale(1.7f));
				last = p;
			}
		}

		static void Plot(const Formula& fn)
		{
			const float pad = GuiScale(9.f);
			const ImVec2 start = Gui::GetCursorScreenPos();
			const float width = Gui::GetContentRegionAvail().x;
			const ImVec2 size{width - 2 * pad, (width - 2 * pad) * .5f};
			const ImVec2 origin{start.x + pad, start.y + pad};
			Gui::Dummy({width, size.y + 2 * pad});
			auto* draw = Gui::GetWindowDrawList();
			draw->AddRectFilled(start, Gui::GetItemRectMax(), Gui::GetColorU32(ImGuiCol_FrameBg), Gui::GetStyle().FrameRounding);
			const auto grid = Gui::GetColorU32(ImGuiCol_Text, .13f);
			for (int i = 0; i <= 4; ++i)
			{
				const float x = origin.x + i * .25f * size.x, y = origin.y + i * .25f * size.y;
				draw->AddLine({x, origin.y}, {x, origin.y + size.y}, grid);
				draw->AddLine({origin.x, y}, {origin.x + size.x, y}, grid);
			}
			DrawLine(fn, origin, size, Gui::GetColorU32(ImGuiCol_PlotLinesHovered), 2);
		}

		static void CurveLabel(const Curve& curve, ImVec2 pos)
		{
			const float h = Gui::GetTextLineHeight();
			const auto color = Gui::GetColorU32(ImGuiCol_Text);
			DrawLine(curve.Function, pos, {2 * h, h}, color, 8);
			Gui::GetWindowDrawList()->AddText({pos.x + 2.5f * h, pos.y}, color, curve.Name.c_str());
		}

		static bool Picker(size_t& choice, cstr label = nullptr)
		{
			const auto& library = GetEditor().Functions;
			bool changed = false;
			const float h = Gui::GetTextLineHeight();
			const auto labelSize = [h](const Curve& c) { return ImVec2{2.5f * h + Gui::CalcTextSize(c.Name.c_str()).x, h}; };
			Gui::SetNextItemWidth(-1.f);
			if (Gui::BeginCombo("##Curve", nullptr, ImGuiComboFlags_HeightLarge | ImGuiComboFlags_CustomPreview))
			{
				for (size_t i = 0; i < library.Curves.size(); ++i)
				{
					if (i == library.Builtins) Gui::SeparatorText("My functions");
					const auto& curve = library.Curves[i];
					const ImVec2 pos = Gui::GetCursorScreenPos();
					Gui::PushID(int(i));
					if (Gui::Selectable("##Choose", choice == i, ImGuiSelectableFlags_SpanAvailWidth, labelSize(curve)))
					{
						choice = i;
						changed = true;
					}
					if (choice == i) Gui::SetItemDefaultFocus();
					Gui::SetItemTooltip("f(t) = %s", curve.Expression.c_str());
					CurveLabel(curve, pos);
					Gui::PopID();
				}
				Gui::EndCombo();
			}
			else if (label)
				Gui::SetItemTooltip("%s\n%s    f(t) = %s", label, library.Curves[choice].Name.c_str(), library.Curves[choice].Expression.c_str());

			if (Gui::BeginComboPreview())
			{
				if (choice == SIZE_MAX) Gui::TextUnformatted("New function");
				else
				{
					const auto& curve = library.Curves[choice];
					CurveLabel(curve, Gui::GetCursorScreenPos());
					Gui::Dummy(labelSize(curve));
				}
				Gui::EndComboPreview();
			}
			return changed;
		}

		static constexpr cstr LibraryPopup = "Interpolation functions###CurveLibrary";
		static constexpr auto PopupFlags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings;
		static void LibraryPopupGui()
		{
			if (!Gui::IsPopupOpen(LibraryPopup)) return;
			Gui::SetNextWindowSize({Gui::GetFontSize() * 29, 0});
			bool open = true;
			if (!Gui::BeginPopupModal(LibraryPopup, &open, PopupFlags)) return;
			auto& ui = GetEditor();
			auto& lib = ui.Functions;
			auto& draft = ui.Draft;
			size_t source = ui.Source;
			Gui::TextUnformatted("Start from a curve or edit a saved function");
			if (Picker(source)) ui.Start(source, source >= lib.Builtins);
			Gui::TextUnformatted("Name");
			Gui::SetNextItemWidth(-1.f);
			if (Gui::IsWindowAppearing()) Gui::SetKeyboardFocusHere();
			bool changed = Gui::InputText("##Name", &draft.Name);
			Gui::TextUnformatted("Formula   f(t)");
			Gui::SetNextItemWidth(-1.f);
			if (Gui::InputText("##Formula", &draft.Expression))
			{
				changed = true;
				ui.Error = draft.Function.Compile(draft.Expression);
			}
			if (changed) { ui.SaveError.clear(); ui.ConfirmDelete = false; }
			if (ui.Error.empty())
			{
				Plot(draft.Function);
				const auto& samples = draft.Function.Samples;
				Gui::Text("Start %.6g    Halfway %.6g    End %.6g", samples.front(), samples[256], samples.back());
			}
			else Gui::TextWrapped("%s", ui.Error.c_str());
			Gui::TextWrapped("t runs from 0 to 1. A result of 0 gives From and 1 gives To. Other values can go past either end.");
			if (Gui::TreeNode("Math and examples"))
			{
				Gui::TextWrapped("Use t, pi, + - * / ^ and parentheses. Write 2*t for multiplication. Angles use radians.");
				Gui::TextWrapped("sin(x), cos(x), sqrt(x), abs(x), min(a,b), max(a,b), clamp(x,lo,hi), step(edge,x)");
				Gui::TextWrapped("Try t^3 for a late rise, 1-t to reverse, or sin(pi*t) to rise and return.");
				Gui::TreePop();
			}
			const auto name = ASCII::Trim(draft.Name);
			const auto problem = lib.NameError(name, ui.Editing);
			if (!lib.Warning.empty()) Gui::TextWrapped("%s", lib.Warning.c_str());
			else if (!ui.SaveError.empty()) Gui::TextWrapped("%s", ui.SaveError.c_str());
			else if (!problem.empty()) Gui::TextWrapped("%s", problem.c_str());
			else Gui::TextWrapped("Saved in this Peepo installation. Existing chart values stay unchanged.");
			bool saved = false;
			Gui::BeginDisabled(!problem.empty() || !ui.Error.empty() || !lib.Warning.empty());
			if (Gui::Button(UI_Str("ACT_EDIT_SAVE")))
			{
				draft.Name = std::string(name);
				draft.Expression = std::string(ASCII::Trim(draft.Expression));
				ui.SaveError = lib.Save(ui.Editing, &draft);
				saved = ui.SaveError.empty();
			}
			Gui::EndDisabled();
			Gui::SameLine();
			if (Gui::Button(UI_Str("ACT_MSGBOX_CANCEL")) || (Gui::IsWindowFocused() && Gui::IsKeyPressed(ImGuiKey_Escape)))
				Gui::CloseCurrentPopup();
			if (ui.Editing != SIZE_MAX)
			{
				Gui::SameLine();
				if (Gui::Button("Duplicate"))
				{
					ui.Source = ui.Editing = SIZE_MAX;
					draft.Name += " copy";
					ui.ConfirmDelete = false;
					ui.SaveError.clear();
				}
				else
				{
					Gui::SameLine();
					if (Gui::Button(ui.ConfirmDelete ? "Confirm delete" : UI_Str("ACT_EDIT_DELETE")))
					{
						if (!ui.ConfirmDelete) ui.ConfirmDelete = true;
						else
						{
							ui.SaveError = lib.Save(ui.Editing, nullptr);
							if (ui.SaveError.empty())
							{
								for (auto& axes : ui.LastChoice) for (auto& pick : axes)
									if (pick == ui.Editing) pick = 0; else if (pick > ui.Editing) --pick;
								saved = true;
							}
						}
					}
				}
			}
			if (saved) Gui::CloseCurrentPopup();
			Gui::EndPopup();
		}

		template<typename T>
		static bool Endpoints(T* ends, const MultiEditWidgetParam& widget, int column, ImGuiID& active)
		{
			const cstr arrow = Gui::GetFont()->IsGlyphInFont(0x2192) ? u8" \u2192 " : " -> ";
			const float width = Floor((Gui::GetContentRegionAvail().x - Gui::CalcTextSize(arrow).x) * .5f);
			const bool spin = widget.EnableStepButtons && width >= 4.5f * Gui::GetFontSize();
			const cstr format = !spin && std::is_floating_point_v<T> ? "%g" : widget.FormatString;
			const T step = get<T[]>(widget.ButtonStep)[column], fast = get<T[]>(widget.ButtonStepFast)[column];
			Gui::InputScalarWithButtonsExData style{};
			style.TextColor = Gui::GetColorU32(ImGuiCol_Text);
			style.SpinButtons = true;
			bool changed = false;
			for (int i = 0; i < 2; ++i)
			{
				if (i)
				{
					Gui::SameLine(0, 0);
					Gui::TextUnformatted(arrow);
					Gui::SameLine(0, 0);
				}
				Gui::SetNextItemWidth(i ? -1.f : width);
				const auto result = Gui::InputScalar_WithExtraStuff(i ? "##To" : "##From", TypeToImGuiDataType<T>, &ends[i],
					spin ? &step : nullptr, spin ? &fast : nullptr, format, ImGuiInputTextFlags_None, &style);
				if (Gui::IsItemActive()) active = Gui::GetActiveID();
				Gui::SetItemTooltip("%s", i ? "To" : "From");
				if (result.ValueChanged)
				{
					if (widget.EnableClamp)
						ends[i] = Clamp(ends[i], get<T[]>(widget.ValueClampMin)[column], get<T[]>(widget.ValueClampMax)[column]);
					changed = true;
				}
			}
			return changed;
		}
	}

	void DrawInterpolationLibrary(bool open)
	{
		if (open)
		{
			Interpolation::GetEditor().Start(SIZE_MAX, false);
			Gui::OpenPopup(Interpolation::LibraryPopup);
		}
		Interpolation::LibraryPopupGui();
	}

	template<typename GetF, typename SetF>
	static void DrawInterpolationProperty(ChartContext& context, GenericMember member, cstr label, const MultiEditWidgetParam& widget,
		std::vector<TempChartItem>& items, GetF getValue, SetF setValue, int axis = 0, bool bpm = false)
	{
		using namespace Interpolation;
		using T = std::decay_t<std::invoke_result_t<GetF, const TempChartItem&, i32>>;
		const int column = widget.Components > 1 ? axis : 0;
		const bool balloon = member == GenericMember::I32_BalloonPopCount;
		const auto eligible = [&](const TempChartItem& item) { return !balloon || IsBalloonNote(item.MemberValues.NoteType()); };
		auto& editor = GetEditor();
		auto& choice = editor.LastChoice[EnumToIndex(member)][axis];
		auto& lib = editor.Functions;

		Gui::PushID(int(member) * 2 + axis);
		defer { Gui::PopID(); };

		// Each component owns its draft. Never carry endpoint edits across a selection,
		// course, unit or undo change, even if the new selection has the same count.
		auto& s = editor.Selections[EnumToIndex(member)][axis];
		auto& ends = get<T[]>(s.Ends);
		const int frame = Gui::GetFrameCount();
		const bool refresh = s.Frame + 1 != frame || context.ChartSelectedCourse != s.Course ||
			context.ChartSelectedBranch != s.Branch || context.Undo.Revision != s.Revision ||
			s.Bpm != bpm || s.Keys.size() != items.size() ||
			!std::equal(s.Keys.begin(), s.Keys.end(), items.begin(), [](auto key, const auto& item) { return key.first == item.List && key.second == item.Index; });

		if (refresh)
		{
			s = {};
			s.Course = context.ChartSelectedCourse;
			s.Branch = context.ChartSelectedBranch;
			s.Revision = context.Undo.Revision;
			s.Bpm = bpm;
			for (size_t i = 0; i < items.size(); ++i)
			{
				const auto& item = items[i];
				s.Keys.emplace_back(item.List, item.Index);
				if (!eligible(item)) continue;
				if (bpm && item.BaseScrollTempo.BPM == 0) s.Problem = "Zero base tempo. Switch the unit to x to interpolate.";
				const double value = getValue(item, column);
				if (!std::isfinite(value)) s.Problem = "The selected values are out of range.";
				s.Points.push_back({i, item.MemberValues.BeatStart(), value});
			}
			if (s.Problem.empty()) s.Problem = Prepare(s.Points);
		}
		s.Frame = frame;
		if (!s.Problem.empty())
		{
			if (s.Points.size() >= 2)
				Gui::Property::PropertyTextValueFunc(label, [&] { Gui::TextWrapped("%s", s.Problem.c_str()); });
			return;
		}

		if (refresh)
		{
			ends[0] = T(s.Points.front().Before);
			ends[1] = T(s.Points.back().Before);
		}
		bool changed = false;
		ImGuiID active = 0;
		Gui::Property::Property([&] {
			if (member == GenericMember::TimeSignature_V)
			{
				Gui::AlignTextToFramePadding();
				Gui::TextUnformatted(axis ? "Lower" : "Upper");
				Gui::SameLine();
			}
			changed = Picker(choice, label);
		});
		Gui::Property::Value([&] { changed |= Endpoints(ends, widget, column, active); });

		if (s.Editing && s.Editing != active)
		{
			context.Undo.DisallowMergeForLastCommand();
			s.Editing = 0;
		}
		if (changed)
		{
			s.Error = Preview(s.Points, lib.Curves[choice].Function, ends[0], ends[1], member == GenericMember::TimeSignature_V,
				widget.EnableClamp ? get<T[]>(widget.ValueClampMin)[column] : (std::numeric_limits<T>::lowest)(),
				widget.EnableClamp ? get<T[]>(widget.ValueClampMax)[column] : (std::numeric_limits<T>::max)());
			if (bpm && s.Error.empty())
				for (const auto& p : s.Points)
					if (!std::isfinite(float(p.After) / items[p.Index].BaseScrollTempo.BPM))
					{
						s.Error = "BPM conversion is out of range. Switch the unit to x.";
						break;
					}
		}
		if (!s.Error.empty())
		{
			Gui::TableNextRow();
			const float restore = TableFullRowBegin();
			Gui::TextWrapped("%s", s.Error.c_str());
			TableFullRowEnd(restore);
			return;
		}
		if (!changed) return;

		using Command = Commands::ChangeMultipleGenericProperties;
		std::vector<Command::Data> changes;
		for (const auto& p : s.Points)
		{
			if (p.Before == p.After) continue;
			auto& item = items[p.Index];
			GenericMemberUnion old;
			old = item.MemberValues[member];
			setValue(item, T(p.After), column);
			if (old == item.MemberValues[member]) continue;
			auto& data = changes.emplace_back();
			data.List = item.List;
			data.Index = item.Index;
			data.Member = member;
			data.NewValue = item.MemberValues[member];
		}
		if (changes.empty()) return;
		if (!s.Editing) context.Undo.DisallowMergeForLastCommand();
		context.Undo.Execute<Command>(context.ChartSelectedCourse, std::move(changes));
		s.Editing = active;
		if (!active) context.Undo.DisallowMergeForLastCommand();

		// A curve can return to its starting value. Keep both input ranges while
		// editing either component, even when the chart's last value is different.
		const auto previousRevision = s.Revision;
		for (auto& draft : editor.Selections[EnumToIndex(member)])
			if (draft.Revision == previousRevision) draft.Revision = context.Undo.Revision;
		for (auto& p : s.Points) p.Before = getValue(items[p.Index], column);
	}
