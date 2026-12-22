#include "chart_editor_widgets.h"
#include "chart_editor_settings.h"
#include "chart_editor_undo.h"
#include "chart_editor_i18n.h"
#include "core_build_info.h"

#include <map>

// TODO: Populate char[U8Max] lookup table using provided flags and index into instead of using a switch (?)
enum class EscapeSequenceFlags : u32 { NewLines };

static void ResolveEscapeSequences(const std::string_view in, std::string& out, EscapeSequenceFlags flags)
{
	assert(flags == EscapeSequenceFlags::NewLines);
	for (size_t i = 0; i < in.size(); i++)
	{
		if (in[i] == '\\' && i + 1 < in.size())
		{
			switch (in[i + 1])
			{
			case '\\': { out += '\\'; i++; } break;
			case 'n': { out += '\n'; i++; } break;
			}
		}
		else { out += in[i]; }
	}
}

static void ConvertToEscapeSequences(const std::string_view in, std::string& out, EscapeSequenceFlags flags)
{
	assert(flags == EscapeSequenceFlags::NewLines);
	out.reserve(out.size() + in.size());
	for (const char c : in)
	{
		switch (c)
		{
		case '\\': { out += "\\\\"; } break;
		case '\n': { out += "\\n"; } break;
		default: { out += c; } break;
		}
	}
}

namespace PeepoDrumKit
{
	static b8 GuiDragLabelScalar(std::string_view label, ImGuiDataType dataType, void* inOutValue, f32 speed = 1.0f, const void* min = nullptr, const void* max = nullptr, ImGuiSliderFlags flags = ImGuiSliderFlags_None)
	{
		b8 valueChanged = false;
		Gui::BeginGroup();
		Gui::PushID(Gui::StringViewStart(label), Gui::StringViewEnd(label));
		{
			const ImVec2 topLeftCursorPos = Gui::GetCursorScreenPos();

			Gui::PushStyleColor(ImGuiCol_Text, 0); Gui::PushStyleColor(ImGuiCol_FrameBg, 0); Gui::PushStyleColor(ImGuiCol_FrameBgHovered, 0); Gui::PushStyleColor(ImGuiCol_FrameBgActive, 0);
			valueChanged = Gui::DragScalar("##DragScalar", dataType, inOutValue, speed, min, max, nullptr, flags | ImGuiSliderFlags_NoInput);
			Gui::SetDragScalarMouseCursor();
			Gui::PopStyleColor(4);

			// NOTE: Calling GetColorU32(ImGuiCol_Text) here instead of GetStyleColorVec4() causes the disabled-item alpha factor to get applied twice
			Gui::SetCursorScreenPos(topLeftCursorPos);
			Gui::PushStyleColor(ImGuiCol_Text, Gui::IsItemActive() ? DragTextActiveColor : Gui::IsItemHovered() ? DragTextHoveredColor : Gui::ColorConvertFloat4ToU32(Gui::GetStyleColorVec4(ImGuiCol_Text)));
			Gui::AlignTextToFramePadding(); Gui::TextUnformatted(Gui::StringViewStart(label), Gui::FindRenderedTextEnd(Gui::StringViewStart(label), Gui::StringViewEnd(label)));
			Gui::PopStyleColor(1);
		}
		Gui::PopID();
		Gui::EndGroup();
		return valueChanged;
	}

	static f32 getInsertButtonWidth(int count = 1)
	{
		return std::max(1.0f, ImGui::GetContentRegionAvail().x - 1 - count * (Gui::GetStyle().ItemInnerSpacing.x + Gui::GetFrameHeight()));
	}

	b8 GuiInputFraction(cstr label, ivec2* inOutValue, std::optional<ivec2> valueRange, i32 step, i32 stepFast, const u32* textColorOverride, std::string_view divisionText, int insertButtonCount)
	{
		static constexpr i32 components = 2;
		const f32 divisionLabelWidth = Gui::CalcTextSize(Gui::StringViewStart(divisionText), Gui::StringViewEnd(divisionText)).x;
		const f32 componentsWidth = getInsertButtonWidth(insertButtonCount) - divisionLabelWidth;
		const f32 perComponentInputFloatWidth = Floor((componentsWidth / static_cast<f32>(components)));

		b8 anyValueChanged = false;
		for (i32 component = 0; component < components; component++)
		{
			Gui::PushID(&(*inOutValue)[component]);

			const b8 isLastComponent = ((component + 1) == components);
			Gui::SetNextItemWidth(perComponentInputFloatWidth);

			Gui::InputScalarWithButtonsExData exData {}; exData.TextColor = (textColorOverride != nullptr) ? *textColorOverride : Gui::GetColorU32(ImGuiCol_Text); exData.SpinButtons = true;
			Gui::InputScalarWithButtonsResult result = Gui::InputScalarN_WithExtraStuff("##Component", ImGuiDataType_S32, &(*inOutValue)[component], 1, &step, &stepFast, nullptr, ImGuiInputTextFlags_None, &exData);
			if (result.ValueChanged)
			{
				if (valueRange.has_value()) (*inOutValue)[component] = Clamp((*inOutValue)[component], valueRange->x, valueRange->y);
				anyValueChanged = true;
			}

			if (!isLastComponent)
			{
				Gui::SameLine(0.0f, 0.0f);
				Gui::TextUnformatted(divisionText);
				Gui::SameLine(0.0f, 0.0f);
			}

			Gui::PopID();
		}
		return anyValueChanged;
	}

	static b8 GuiDifficultyLevelWidget(ChartCourse& course, b8& starsFitLastFrame, b8& hoveredLastFrame)
	{
		const auto starColor = [&](i32 level)
		{
			return IsExtendedLevel(course.Type, level) ? IM_COL32(255, 122, 122, 255) : Gui::GetColorU32(ImGuiCol_Text);
		};

		std::string text = course.LevelText();
		i32 whole = 0;
		ASCII::TryParse(std::string_view(text).substr(0, text.find('.')), whole);
		whole = Clamp(whole, i32(DifficultyLevel::Min), i32(DifficultyLevel::Max));

		Gui::PushID(&course);
		Gui::SetNextItemWidth(-1.0f);
		Gui::PushStyleColor(ImGuiCol_Text, starsFitLastFrame ? 0u : starColor(whole));
		Gui::PushStyleColor(ImGuiCol_SliderGrab, Gui::GetStyleColorVec4(hoveredLastFrame ? ImGuiCol_ButtonHovered : ImGuiCol_Button));
		Gui::PushStyleColor(ImGuiCol_SliderGrabActive, Gui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		Gui::PushStyleColor(ImGuiCol_FrameBgHovered, Gui::GetStyleColorVec4(ImGuiCol_FrameBg));
		Gui::PushStyleColor(ImGuiCol_FrameBgActive, Gui::GetStyleColorVec4(ImGuiCol_FrameBg));
		const b8 sliderChanged = Gui::SliderInt("##DifficultyLevel", &whole, DifficultyLevel::Min, DifficultyLevel::Max, u8"★ %d", ImGuiSliderFlags_AlwaysClamp);
		Gui::PopStyleColor(5);

		const Rect sliderRect = Gui::GetItemRect();
		const f32 starWidth = sliderRect.GetWidth() / DifficultyLevel::Max;
		if (starsFitLastFrame)
		{
			const f32 radius = Min(starWidth, sliderRect.GetHeight()) * 0.44f;
			for (i32 i = 0; i < DifficultyLevel::Max; i++)
			{
				const vec2 center = { sliderRect.TL.x + (i + 0.5f) * starWidth, sliderRect.GetCenter().y };
				Gui::DrawStar(Gui::GetWindowDrawList(), center, radius, radius * 0.5f, starColor(i + 1), i < whole ? 0.0f : 1.0f);
			}
		}
		starsFitLastFrame = starWidth >= Gui::GetFontSize() && !Gui::IsItemBeingEditedAsText();
		hoveredLastFrame = Gui::IsItemHovered() || Gui::IsItemActive();

		Gui::SetNextItemWidth(-1.0f);
		const b8 textChanged = Gui::InputText("##DifficultyLevelValue", &text, ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_AutoSelectAll);
		Gui::PopID();

		// InputText can write its previous value on blur. Apply the slider last, keeping all fractional digits.
		if (sliderChanged)
			text.replace(0, text.find('.'), ASCII::ToString(whole));
		else if (!textChanged)
			return false;

		f64 level;
		if (text.find_first_not_of("0123456789.") != std::string::npos || !ASCII::TryParse(text, level) || level >= DifficultyLevel::Max + 1)
			return false;

		const auto point = text.find('.');
		const size_t places = point == std::string::npos ? 0 : text.size() - point - 1;
		if (places > std::numeric_limits<f64>::max_digits10 || (course.Level == level && course.LevelDecimalPlaces == places))
			return false;

		course.Level = level;
		course.LevelDecimalPlaces = static_cast<u8>(places);
		return true;
	}

	template <typename T, typename MultiEditDataUnionT, expect_type_t<MultiEditDataUnionT, union MultiEditDataUnion> = true>
	constexpr decltype(auto) get(MultiEditDataUnionT&& value)
	{
		if constexpr (expect_type_v<T, f64, f64[]>) return (std::forward<MultiEditDataUnionT>(value).F64_V);
		else if constexpr (expect_type_v<T, f32, f32[]>) return (std::forward<MultiEditDataUnionT>(value).F32_V);
		else if constexpr (expect_type_v<T, i32, i32[]>) return (std::forward<MultiEditDataUnionT>(value).I32_V);
		else if constexpr (expect_type_v<T, i16, i16[]>) return (std::forward<MultiEditDataUnionT>(value).I16_V);
	}

	union MultiEditDataUnion
	{
		f64 F64; f32 F32; i32 I32; i16 I16;
		f64 F64_V[2]; f32 F32_V[4]; i32 I32_V[4]; i16 I16_V[8];
	};
	struct MultiEditWidgetResult
	{
		u32 HasValueExact;
		u32 HasValueIncrement;
		MultiEditDataUnion ValueExact;
		MultiEditDataUnion ValueIncrement;
	};
	struct MultiEditWidgetParam
	{
		ImGuiDataType DataType = ImGuiDataType_Float;
		i32 Components = 1;
		b8 EnableStepButtons = false;
		b8 UseSpinButtonsInstead = false;
		b8 EnableDragLabel = true;
		b8 EnableClamp = false;
		u32 HasMixedValues = false;
		MultiEditDataUnion Value = {};
		MultiEditDataUnion MixedValuesMin = {};
		MultiEditDataUnion MixedValuesMax = {};
		MultiEditDataUnion ValueClampMin = {};
		MultiEditDataUnion ValueClampMax = {};
		MultiEditDataUnion ButtonStep = {};
		MultiEditDataUnion ButtonStepFast = {};
		f32 DragLabelSpeed = 1.0f;
		cstr FormatString = nullptr;
		u32* TextColorOverride = nullptr;
	};

	template <ImGuiDataType_ Type>
	auto get()
	{
		if constexpr (Type == ImGuiDataType_S8) return i8{};
		else if constexpr (Type == ImGuiDataType_U8) return u8{};
		else if constexpr (Type == ImGuiDataType_S16) return i16{};
		else if constexpr (Type == ImGuiDataType_U16) return u16{};
		else if constexpr (Type == ImGuiDataType_S32) return i32{};
		else if constexpr (Type == ImGuiDataType_U32) return u32{};
		else if constexpr (Type == ImGuiDataType_S64) return i64{};
		else if constexpr (Type == ImGuiDataType_U64) return u64{};
		else if constexpr (Type == ImGuiDataType_Float) return f32{};
		else if constexpr (Type == ImGuiDataType_Double) return f64{};
		else if constexpr (Type == ImGuiDataType_Bool) return b8{};
		else if constexpr (Type == ImGuiDataType_String) return cstr{};
		else static_assert(false, "unhandled or invalid ImGuiDataType type");
	}
	template <ImGuiDataType_ type>
	using ImGuiDataTypeToType = decltype(get<type>());

	template <ImGuiDataType_ type, typename MultiEditDataUnionT, expect_type_t<MultiEditDataUnionT, union MultiEditDataUnion> = true>
	constexpr decltype(auto) get(MultiEditDataUnionT&& value)
	{
		return get<ImGuiDataTypeToType<type>>(std::forward<MultiEditDataUnionT>(value));
	}

	template <>
	struct EnumCountMemberHelper<ImGuiDataType_> : std::integral_constant<ImGuiDataType_, ImGuiDataType_COUNT> {};
	template <typename T>
	constexpr auto TypeToImGuiDataType = TypeToEnum<ImGuiDataTypeToType, T, ImGuiDataType_>;

	// Apply `action` on `args` resolved by `type` if valid, otherwise return `vError`
	// If `TRet` is not specified, all of `action`'s possible return values and `vError` must have the same type
	template <typename TRet = keep_deduced_t, typename TDefault, typename FAction, typename... TCastedArgs>
	constexpr decltype(auto) ApplySingleImGuiDataType(ImGuiDataType type, FAction&& action, TDefault&& vError, TCastedArgs&&... args)
	{
		// unfortunately, as for C++20, there are no ways to make a switch-like lookup reliably without typing out all the cases
		switch (type) {
#define X(_Type) \
		{ case (_Type): return keep_or_static_cast<TRet>(action(get_or_forward<(_Type)>(std::forward<TCastedArgs>(args))...)); }
			X(ImGuiDataType_S8)
			X(ImGuiDataType_U8)
			X(ImGuiDataType_S16)
			X(ImGuiDataType_U64)
			X(ImGuiDataType_U16)
			X(ImGuiDataType_S32)
			X(ImGuiDataType_U32)
			X(ImGuiDataType_S64)
			X(ImGuiDataType_Float)
			X(ImGuiDataType_Double)
			X(ImGuiDataType_Bool)
			X(ImGuiDataType_String)
#undef X
		default: assert(false); return keep_or_static_cast<TRet>(vError);
		}
	}

	template <typename T>
	static b8 GuiDragLabel(std::string_view label, T* inOutValue, f32 speed = 1.0f, const T& min = {}, const T& max = {}, ImGuiSliderFlags flags = ImGuiSliderFlags_None)
	{
		return GuiDragLabelScalar(label, TypeToImGuiDataType<T>, inOutValue, speed, &min, &max, flags);
	}

	template <typename T>
	static b8 GuiDragLabel(std::string_view label, T* inOutValue, f32 speed, ImGuiSliderFlags flags)
	{
		return GuiDragLabel(label, inOutValue, speed, T{}, T{}, flags);
	}

	using TailWidgetDrawer = void(Gui::InputScalarWithButtonsResult* result, ImGuiDataType type, MultiEditDataUnion* v);
	static MultiEditWidgetResult GuiPropertyMultiSelectionEditWidget(std::string_view label, const MultiEditWidgetParam& in, f32 valueWidth = -1.0f, std::function<TailWidgetDrawer> drawTailWidgets = nullptr)
	{
		MultiEditWidgetResult out = {};
		Gui::PushID(Gui::StringViewStart(label), Gui::StringViewEnd(label));
		Gui::Property::Property([&]
		{
			if (in.EnableDragLabel)
			{
				MultiEditDataUnion v = in.Value;
				Gui::SetNextItemWidth(-1.0f);
				if (GuiDragLabelScalar(label, in.DataType, &v, in.DragLabelSpeed, in.EnableClamp ? &in.ValueClampMin : nullptr, in.EnableClamp ? &in.ValueClampMax : nullptr))
				{
					for (i32 c = 0; c < in.Components; c++)
					{
						out.HasValueIncrement |= (1 << c);
						using TT = decltype(get<ImGuiDataType_Float>(in.Value));
						constexpr b8 a = has_get_v<MultiEditDataUnion, ImGuiDataType_Float>;
						ApplySingleImGuiDataType(in.DataType, overloaded{
							[&](MultiEditDataUnion& outInc, const auto& v, const auto& inV) { assert(false && "unsupported type"); return 0; },
							[&](auto&& outInc, const auto& v, const auto& inV) { outInc[c] = (v[c] - inV[c]); return 0; },
							}, 0,
							out.ValueIncrement, v, in.Value);
					}
				}
			}
			else
			{
				Gui::AlignTextToFramePadding();
				Gui::TextUnformatted(label);
			}
		});
		Gui::Property::Value([&]()
		{
			const auto& style = Gui::GetStyle();
			cstr formatString = (in.FormatString != nullptr) ? in.FormatString : Gui::DataTypeGetInfo(in.DataType)->PrintFmt;

			b8& textInputActiveLastFrame = *Gui::GetStateStorage()->GetBoolRef(Gui::GetID("TextInputActiveLastFrame"), false);
			const b8 showMixedValues = (in.HasMixedValues && !textInputActiveLastFrame);

			Gui::SetNextItemWidth(valueWidth);
			MultiEditDataUnion v = in.Value;
			Gui::InputScalarWithButtonsExData exData {}; exData.TextColor = showMixedValues ? 0 : (in.TextColorOverride != nullptr) ? *in.TextColorOverride : Gui::GetColorU32(ImGuiCol_Text); exData.SpinButtons = in.UseSpinButtonsInstead;
			Gui::InputScalarWithButtonsResult result = Gui::InputScalarN_WithExtraStuff("##Input", in.DataType, &v, in.Components, in.EnableStepButtons ? &in.ButtonStep : nullptr, in.EnableStepButtons ? &in.ButtonStepFast : nullptr, formatString, ImGuiInputTextFlags_None, &exData);
			if (drawTailWidgets)
				drawTailWidgets(&result, in.DataType, &v);
			if (result.ValueChanged)
			{
				for (i32 c = 0; c < in.Components; c++)
				{
					if (result.ButtonClicked & (1 << c))
						out.HasValueIncrement |= ((result.ValueChanged & (1 << c)) ? 1 : 0) << c;
					else
						out.HasValueExact |= ((result.ValueChanged & (1 << c)) ? 1 : 0) << c;

					if (in.EnableClamp)
					{
						ApplySingleImGuiDataType(in.DataType, overloaded{
							[&](MultiEditDataUnion& v, const auto& clampMin, const auto& clampMax) { assert(false && "unsupported type"); return 0; },
							[&](auto&& v, const auto& clampMin, const auto& clampMax) { v[c] = Clamp(v[c], clampMin[c], clampMax[c]); return 0;},
							}, 0,
							v, in.ValueClampMin, in.ValueClampMax);
					}

					ApplySingleImGuiDataType(in.DataType, overloaded{
						[&](MultiEditDataUnion& outV, auto&& outInc, const auto& v, const auto& inV) { assert(false && "unsupported type"); return 0; },
						[&](auto&& outV, auto&& outInc, const auto& v, const auto& inV) { outV[c] = v[c]; outInc[c] = (v[c] - inV[c]); return 0; },
						}, 0,
						out.ValueExact, out.ValueIncrement, v, in.Value);
				}
			}
			textInputActiveLastFrame = result.IsTextItemActive;

			if (showMixedValues)
			{
				if (in.TextColorOverride != nullptr) Gui::PushStyleColor(ImGuiCol_Text, *in.TextColorOverride);
				for (i32 c = 0; c < in.Components; c++)
				{
					if (in.HasMixedValues & (1 << c))
					{
						char min[64], max[64];
						ApplySingleImGuiDataType(in.DataType, overloaded{
							[&](const MultiEditDataUnion& inMin, const auto& inMax) { assert(false && "unsupported type"); min[0] = max[0] = '\0'; return 0; },
							[&](const auto& inMin, const auto& inMax) { sprintf_s(min, formatString, inMin[c]); sprintf_s(max, formatString, inMax[c]); return 0; },
							}, 0,
							in.MixedValuesMin, in.MixedValuesMax);
						char multiSelectionPreview[128]; sprintf_s(multiSelectionPreview, "(%s ... %s)", min, max);

						Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_Text, 0.6f));
						Gui::RenderTextClipped(result.TextItemRect[c].TL + vec2(style.FramePadding.x, 0.0f), result.TextItemRect[c].BR, multiSelectionPreview, nullptr, nullptr, { 0.0f, 0.5f });
						Gui::PopStyleColor();
					}
					else
					{
						char preview[64];
						ApplySingleImGuiDataType(in.DataType, overloaded{
							[&](const MultiEditDataUnion& inV) { assert(false && "unsupported type"); preview[0] = '\0'; return 0; },
							[&](const auto& inV) { sprintf_s(preview, formatString, inV[c]); return 0; },
							}, 0,
							in.MixedValuesMin);
						Gui::RenderTextClipped(result.TextItemRect[c].TL + vec2(style.FramePadding.x, 0.0f), result.TextItemRect[c].BR, preview, nullptr, nullptr, { 0.0f, 0.5f });
					}
				}
				if (in.TextColorOverride != nullptr) Gui::PopStyleColor();
			}
		});
		Gui::PopID();
		return out;
	}

	template <typename T>
	static b8 GuiPropertyRangeInterpolationEditWidget(std::string_view label, T inOutStartEnd[2], T step, T stepFast, b8 enableClamp, T minValue, T maxValue, cstr format, const cstr previewStrings[2])
	{
		b8 wasValueChanged = false;
		Gui::PushID(Gui::StringViewStart(label), Gui::StringViewEnd(label));
		Gui::Property::PropertyTextValueFunc(label, [&]
		{
			static constexpr i32 components = 2; // NOTE: Unicode "Rightwards Arrow" U+2192
			static constexpr std::string_view divisionText = u8"  →  "; // "  ->  "; // " < > ";
			const f32 divisionLabelWidth = Gui::CalcTextSize(Gui::StringViewStart(divisionText), Gui::StringViewEnd(divisionText)).x;
			const f32 perComponentInputFloatWidth = Floor(((Gui::GetContentRegionAvail().x - divisionLabelWidth) / static_cast<f32>(components)));

			for (i32 component = 0; component < components; component++)
			{
				Gui::PushID(&inOutStartEnd[component]);
				b8& textInputActiveLastFrame = *Gui::GetStateStorage()->GetBoolRef(Gui::GetID("TextInputActiveLastFrame"), false);
				const b8 showPreviewStrings = ((previewStrings[component] != nullptr) && !textInputActiveLastFrame);
				const b8 isLastComponent = ((component + 1) == components);

				Gui::SetNextItemWidth(isLastComponent ? (Gui::GetContentRegionAvail().x - 1.0f) : perComponentInputFloatWidth);
				Gui::InputScalarWithButtonsExData exData {}; exData.TextColor = Gui::GetColorU32(ImGuiCol_Text, showPreviewStrings ? 0.0f : 1.0f); exData.SpinButtons = true;
				Gui::InputScalarWithButtonsResult result = Gui::InputScalar_WithExtraStuff("##Component", TypeToImGuiDataType<T>, &inOutStartEnd[component], &step, &stepFast, format, ImGuiInputTextFlags_None, &exData);
				if (result.ValueChanged)
				{
					if (enableClamp)
						inOutStartEnd[component] = Clamp(inOutStartEnd[component], minValue, maxValue);
					wasValueChanged = true;
				}
				textInputActiveLastFrame = result.IsTextItemActive;

				if (showPreviewStrings)
				{
					Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_Text, 0.6f));
					Gui::RenderTextClipped(result.TextItemRect[0].TL + vec2(Gui::GetStyle().FramePadding.x, 0.0f), result.TextItemRect[0].BR, previewStrings[component], nullptr, nullptr, { 0.0f, 0.5f });
					Gui::PopStyleColor();
				}

				if (!isLastComponent)
				{
					Gui::SameLine(0.0f, 0.0f);
					Gui::TextUnformatted(divisionText);
					Gui::SameLine(0.0f, 0.0f);
				}
				Gui::PopID();
			}
		});
		Gui::PopID();
		return wasValueChanged;
	}
}

namespace PeepoDrumKit
{
	cstr LoadingTextAnimation::UpdateFrameAndGetText(b8 isLoadingThisFrame, f32 deltaTimeSec)
	{
		static constexpr cstr TextFrames[] = { "Loading o....", "Loading .o...", "Loading ..o..", "Loading ...o.", "Loading ....o", "Loading ...o.", "Loading ..o..", "Loading .o..." };
		static constexpr f32 FrameIntervalSec = (1.0f / 12.0f);

		if (!WasLoadingLastFrame && isLoadingThisFrame)
			RingIndex = 0;

		WasLoadingLastFrame = isLoadingThisFrame;
		if (isLoadingThisFrame)
			AccumulatedTimeSec += deltaTimeSec;

		cstr loadingText = TextFrames[RingIndex];
		if (AccumulatedTimeSec >= FrameIntervalSec)
		{
			AccumulatedTimeSec -= FrameIntervalSec;
			if (++RingIndex >= ArrayCountI32(TextFrames))
				RingIndex = 0;
		}
		return loadingText;
	}

	void ChartUpdateNotesWindow::DrawGui(ChartContext& context)
	{
		static struct
		{
			u32 GreenDark = 0xFFACF7DC;
			u32 GreenBright = 0xFF95CCB8;
			u32 RedDark = 0xFF9BBAEF;
			u32 RedBright = 0xFF93B2E7;
			u32 WhiteDark = 0xFF95DCDC;
			u32 WhiteBright = 0xFFBBD3D3;
			b8 Show = false;
		} colors;

		Gui::PushStyleColor(ImGuiCol_Border, Gui::GetColorU32(ImGuiCol_Separator));
		Gui::BeginChild("BackgroundChild", Gui::GetContentRegionAvail(), true);
		Gui::PopStyleColor(1);
		defer{ Gui::EndChild(); };

		Gui::UpdateSmoothScrollWindow();

		Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
		Gui::PushTextWrapPos();
		{
			// Header with current version
			{
				Gui::PushStyleColor(ImGuiCol_Text, colors.GreenDark);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
				Gui::TextUnformatted("Update Notes");
				Gui::PopFont();
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, colors.GreenBright);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
				Gui::Text("Current version: %s", BuildInfo::CurrentVersion());
				Gui::Separator();
				Gui::PopFont();
				Gui::PopStyleColor();
			}

			// Update Log wrapper
			{
				Gui::PushStyleColor(ImGuiCol_Text, colors.RedDark);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
				Gui::TextUnformatted("Release History");
				Gui::PopFont();
				Gui::PopStyleColor();

				// v1.2.3
			{
				Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
				Gui::TextUnformatted("v1.2.3");
				Gui::PopFont();
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
				Gui::TextWrapped("- Create branch areas with Tab selections and edit OpenTaiko conditions, #SECTION and #LEVELHOLD.");
				Gui::TextWrapped("- Edit and preview Normal, Expert and Master routes. Red lanes mark unreachable paths.");
				Gui::TextWrapped("- Follow OpenTaiko command scope and timing when routes split and rejoin.");
				Gui::TextWrapped("- Set COMPAT in Chart Properties to control branch timing and vertical #SCROLL direction.");
				Gui::TextWrapped("- Review import warnings with line numbers and details when a chart cannot be opened.");
				Gui::TextUnformatted("");
				Gui::PopFont();
				Gui::PopStyleColor();
			}

			// v1.2.2
				{
					Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
					Gui::TextUnformatted("v1.2.2");
					Gui::PopFont();

					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
					Gui::TextUnformatted(u8"- Switch between Taiko and Bongo with #GAMETYPE. The editor reads Konga and saves it as Bongo.");
					Gui::TextUnformatted(u8"- Edit all Bongo notes and rolls, including Clap (H) and Pa (I) rolls.");
					Gui::TextUnformatted("");
					Gui::PopFont();
					Gui::PopStyleColor();
				}

				// v1.2.1
				{
					Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
					Gui::TextUnformatted("v1.2.1");
					Gui::PopFont();

					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
					Gui::TextUnformatted(u8"- Beat now uses integer fractions. Odd divisions like 1/11 and 1/13 keep their exact timing when you edit, save, and reopen a chart.");
					Gui::TextUnformatted(u8"- The grid arrows now include odd divisions by default. Enable \"Skip Odd Grid Divisions\" in General Settings to jump from 1/16 to 1/24.");
					Gui::TextUnformatted(u8"- The song jacket moved from Game Preview to Chart Properties. The preview below the file path updates when you press Enter or leave the field.");
					Gui::TextUnformatted(u8"- Type a decimal difficulty below the 0–20 slider. The slider preserves the decimal part, and course tabs show the full level.");
					Gui::TextUnformatted(u8"- Support #SUDDEN (simulating TJAP3 behavior), with support for stretching rolls");
					Gui::TextUnformatted(u8"- Refine handed notes and go-go animations");
					Gui::TextUnformatted(u8"- Many complex values are now displayed in 2 lines");
					Gui::TextUnformatted(u8"- Fix unexpected SENote assignment in BMScroll");
					Gui::TextUnformatted(u8"- Fix wrong distance range of selected JPosScroll in Chart Inspector");
					Gui::TextUnformatted(u8"- Add linear interpolation for all numeral values in Chart Inspector");
					Gui::TextUnformatted(u8"- Allow input or use less limited number values in Chart Events, Chart Timeline (now directly inputtable), & Chart Inspector");
					Gui::TextUnformatted(u8"- Fix balloon-type note hits could have non-constant speed or hit at wrong time");
					Gui::TextUnformatted(u8"- Allow showing SENote for KaDon, Adlib, Bomb, & Fuse if the image is given (not pre-bundled for now)");
					Gui::TextUnformatted(u8"- Allow vertical timeline scrolling by Ctrl-scroll, normal scrolling on the left panel, by box-selecting out of window, or using the scroll bar");
					Gui::TextUnformatted(u8"- Customize three grid presets. Hold Shift for coarse steps or Alt for the full set of divisions.");
					Gui::TextUnformatted(u8"- Simplify course tab name for same difficulty, player-count, & side");
					Gui::TextUnformatted(u8"- Allow \"Set from range selection\" for many duration properties in Chart Events & Chart Inspector");
					Gui::TextUnformatted(u8"- Fix \"Set from range selection\" snapped inserted go-go time to current beat division");
					Gui::TextUnformatted(u8"- Ctrl-A now binds to \"Select All\" by default");
					Gui::TextUnformatted(u8"- Enable ImGui keyboard & gamepad navigation");
					Gui::TextUnformatted(u8"- Double-click course tab or select Edit... now jumps to the Selected Course section in Chart Properties for editing");
					Gui::TextUnformatted(u8"- Add \"drag tabs to reorder\" tip for course tabs");
					Gui::TextUnformatted(u8"- Add outline and background to nested collapsed headers in Chart Properties");
					Gui::TextUnformatted(u8"- Fix smooth scrolling had extra bouncing and enable smooth scrolling for dragging scroll bar in Chart Timeline");
					Gui::TextUnformatted(u8"- Allow switching currently editing course by clicking the lane for the course in comparison mode");
					Gui::TextUnformatted(u8"- Allow using Chart Timeline keybinds in Game Preview window");
					Gui::TextUnformatted(u8"- Adding new course now copies all non-note events from the currently editing course");
					Gui::TextUnformatted(u8"- Allow resizing box-selected 0-length events by dragging the side near to their end");
					Gui::TextUnformatted(u8"- Allow editing or interpolating vertical scroll speed in BPM by selecting the unit directly");
					Gui::TextUnformatted(u8"- The displayed current JPosScroll position is now kept within the game preview window");
					Gui::TextUnformatted(u8"- Choose the OpTk/TJAP3 or Jiro2 convention for vertical scroll direction and adjust the four-beat scroll distance.");
					Gui::TextUnformatted(u8"- Allow adjusting BPM by Ctrl-left-drag the top part of bar lines to adjust BPM (adapted from Steve-xmh)");
					Gui::TextUnformatted(u8"- Fix extra bar lines were inserted when loading and saving the charts");
					Gui::TextUnformatted(u8"- Edit range now automatically extends to the last note");
					Gui::TextUnformatted(u8"- The end-of-chart bar line is now gray out in Chart Timeline and hidden in Game Preview");
					Gui::TextUnformatted(u8"- Optimize searching some non-long note by beat position by using binary search");
					Gui::TextUnformatted(u8"- Update JA localization by kam1o (miokamioka)");
					Gui::TextUnformatted(u8"- Add combo display by kam1o (miokamioka)");
					Gui::TextUnformatted(u8"- Add shorter aliases (without _16bit_44100 or also without taiko_) to sound effects audio files");
					Gui::TextUnformatted(u8"- Allow use any of .ogg, .wav, .flag, & .mp3 for sound effects audio files");
					Gui::TextUnformatted(u8"- Fix timeline cursor could jump to different time when switching course or loading different song");
					Gui::TextUnformatted(u8"- Properly update resources' (song audio or jacket) path to be relative to chart file when saving (as) new chart");
					Gui::TextUnformatted(u8"- Migrate to ThorVG 1.0.4 and fix ABGR image loading problems");
					Gui::TextUnformatted(u8"- Fix blurry balloon pop count text");
					Gui::TextUnformatted(u8"- Allow use any of .svg, .png, .jpg & .jpeg for sprite image files");
					Gui::TextUnformatted(u8"- Add box selection, hitbox around selected note, & note attributes display when hovered in Game Preview");
					Gui::TextUnformatted(u8"- Fix ThorVG-rendered sprites' semi-transparent part was too dark due to incorrect transparency format");
					Gui::TextUnformatted(u8"- Increase balloon pop count's range to 32-bit integer and fix lags for playing roll-type notes' hitsound");
					Gui::TextUnformatted(u8"- Fix unnecessary scrolling when scroll-seeking the chart while the chart fits in screen on Chart Timeline");
					Gui::TextUnformatted(u8"- Fix wrong horizontal scroll bar position and length when scrolled outside of scrollable range in Chart Timeline");
					Gui::TextUnformatted(u8"- Make previously uneditable metadata editable as other metadata");
					Gui::TextUnformatted(u8"- Add options to quantize chart items to grid in Transform -> Scale/Quantize Items/Range");
					Gui::TextUnformatted(u8"- Box selecting (mouse right-drag) no longer clears range selection (Tab) (press Tab twice to clear range selection)");
					Gui::TextUnformatted(u8"  (otherwise \"Set from range selection\" in Chart Events would require clearning box-selecting first before range-selection)");
					Gui::TextUnformatted(u8"- Fix crash when keeping the window minimized for too long since Samyuu's 2022 version");
					Gui::TextUnformatted(u8"- Remove zoom limits in Chart Timeline");
					Gui::TextUnformatted(u8"- Chart Duration and Song Demo Start are now directly inputtable.");
					Gui::TextUnformatted(u8"- Support complex-valued #HISPEED from OpenTaiko 0.7.0, compatible with #HISPEED from TaikoManyGimmicks's TJA format");
					Gui::TextUnformatted(u8"- Support negative-duration timing (MEASURE / BPM being negative)");
					Gui::TextUnformatted(u8"- (for the full change list, please refer to the commit history)");
					Gui::TextUnformatted("");
					Gui::PopFont();
					Gui::PopStyleColor();
				}

				// v1.2
				{
					Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
					Gui::TextUnformatted("v1.2");
					Gui::PopFont();

					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
					Gui::TextUnformatted(u8"- Add the possibility to reorder difficulties by dragging difficulty tabs");
					Gui::TextUnformatted(u8"- Add support for STYLE: and #START P<n>");
					Gui::TextUnformatted(u8"- Add comparison mode to compare difficulties side-by-side");
					Gui::TextUnformatted(u8"- Add current #JPOSSCROLL position display on the judge mark");
					Gui::TextUnformatted(u8"- The gameplay lane border now show the visible region in simulators when in wide view");
					Gui::TextUnformatted(u8"- Add sound volume limiter and remove sound effects' play frequency limits");
					Gui::TextUnformatted(u8"- AdLibs are now shown semi-transparent instead of hidden");
					Gui::TextUnformatted(u8"- KaDon are now played with Don + Ka sounds instead of just Don");
					Gui::TextUnformatted(u8"- Balloon-type notes' pop count is now shown when they are being popped");
					Gui::TextUnformatted(u8"- Add “Buffer Frame Size” option for manually fixing audio distortion due to insufficient buffer size (in Settings → Audio Settings)");
					Gui::TextUnformatted(u8"- Add proper SENote assignment and the コ (Ko) SENote");
					Gui::TextUnformatted(u8"- Add Go-go time effect");
					Gui::TextUnformatted(u8"- Add support for editing any localized TITLE: and SUBTITLE: with custom locales");
					Gui::TextUnformatted(u8"- Fix #JPOSSCROLL's overlapping behavior (was not stopped by next #JPOSSCROLL as in simulators)");
					Gui::TextUnformatted(u8"- Add support for the Handed Don (A) and Handed Katsu (B) notes");
					Gui::TextUnformatted(u8"- Remove restriction of creating existing difficulties, for creating multiplayer charts and using comparison mode");
					Gui::TextUnformatted(u8"- Fix inaccurate time interval of balloon-type note popping sound");
					Gui::TextUnformatted(u8"- Add support for editing any unknown TJA headers");
					Gui::TextUnformatted(u8"- Add support for number-less NOTESDESIGNER: and file-scope usage of numbered NOTESDESIGNER headers");
					Gui::TextUnformatted(u8"- Fix notes in negative BPM were wrongly flipped horizontally and SENotes in positive BPM were wrongly rotated 180 degree");
					Gui::TextUnformatted(u8"- (the following are hotfixes)");
					Gui::TextUnformatted(u8"- Fix crash when player side and count numbers are too long");
					Gui::TextUnformatted(u8"- Fix compared lanes wrongly used selected lane's beat and time position if their timing commands differ");
					Gui::TextUnformatted(u8"- Fix flying notes moved with on-going #JPOSSCROLLs again due to reworking of #JPOSSCROLL in v1.2");
					Gui::TextUnformatted(u8"- Fix undefined default Chart Stats tab docking position since v1.1.1");
					Gui::TextUnformatted(u8"- (for the full change list, please refer to the commit history)");
					Gui::TextUnformatted("");
					Gui::PopFont();
					Gui::PopStyleColor();
				}

				// v1.1.1
				{
					Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
					Gui::TextUnformatted("v1.1.1");
					Gui::PopFont();

					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
					Gui::TextUnformatted(u8"- Fix notes' and bar lines' position in #HBSCROLL and #BMSCROLL (when past judgement or around #BPMCHANGEs)");
					Gui::TextUnformatted(u8"- Fix #JPOSSCROLL distance (was 720px/lane instead of simulators' 948px/lane), direction 0 mode (failed to flip vertically)");
					Gui::TextUnformatted(u8"- Fix could not set #JPOSSCROLL duration in Chart Inspector");
					Gui::TextUnformatted(u8"- Improve compatibility and performance of chart importing and exporting");
					Gui::TextUnformatted(u8"- Widen allowed BPM's and time signature's input and effective range (negative allowed)");
					Gui::TextUnformatted(u8"- Add .ini localization; add zh-CN and zh-TW localizations");
					Gui::TextUnformatted(u8"- Fix displayed position of balloons and flying notes with non-positive #SCROLL");
					Gui::TextUnformatted(u8"- Add TaikoJiro2-like note display supporting complex-valued #SCROLL and stretching rolls with bar");
					Gui::TextUnformatted(u8"- Add the possibility to edit notes' and long events' end position by dragging their end when selected");
					Gui::TextUnformatted(u8"- #JPOSSCROLL is now visualized and editable as long event");
					Gui::TextUnformatted(u8"- Widen playback speed range to 10%–200%");
					Gui::TextUnformatted(u8"- Add Chart Stats tab");
					Gui::TextUnformatted(u8"- Tweak difficulty number display and remove star view for decimal");
					Gui::TextUnformatted(u8"- Add support of editing Tower charts and view Dan charts");
					Gui::TextUnformatted(u8"- Add “Insert at Selected Items”, the successor of “Selection to Scroll Changes” which applies to all chart events");
					Gui::TextUnformatted(u8"- Migrate to Dear ImGui 1.92.0-docking and solve missing font glyph issues");
					Gui::TextUnformatted(u8"- Add “Select to End of Chart”");
					Gui::TextUnformatted(u8"- Add advanced chart scale options, fix “missing notes after undo” problem when scaling");
					Gui::TextUnformatted(u8"- (for the full change list, please refer to the commit history)");
					Gui::TextUnformatted("");
					Gui::PopFont();
					Gui::PopStyleColor();
				}

				// v1.1
				{
					Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
					Gui::TextUnformatted("v1.1");
					Gui::PopFont();

					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
					Gui::TextUnformatted("- Add support for #HBSCROLL and #BMSCROLL methods");
					Gui::TextUnformatted("- Add support for the #JPOSSCROLL gimmick");
					Gui::TextUnformatted("- Add support for complex #SCROLL changes (y axis)");
					Gui::TextUnformatted("- Add support for the PREIMAGE metadata");
					Gui::TextUnformatted("- Add support for more tuplet subdivisions (Quintuplets, Septuplets, Nonuplets)");
					Gui::TextUnformatted("- Add the possibility to add courses real time (Only regular difficulties for the moment)");
					Gui::TextUnformatted("- Automatically convert #DIRECTION tags to complex #SCROLL values");
					Gui::TextUnformatted("- Fix display for the Fuseroll (D) tails");
					Gui::TextUnformatted("");
					Gui::PopFont();
					Gui::PopStyleColor();
				}

				// v1.0
				{
					Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
					Gui::TextUnformatted("v1.0");
					Gui::PopFont();

					Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
					Gui::TextUnformatted("- Add support for the Bomb (C) note");
					Gui::TextUnformatted("- Add support for the Fuseroll (D) note");
					Gui::TextUnformatted("- Add support for the ADLib (F) note");
					Gui::TextUnformatted("- Add support for the Swap (G) note");
					Gui::TextUnformatted("");
					Gui::PopFont();
					Gui::PopStyleColor();
				}
			}


		}
		Gui::PopTextWrapPos();
		Gui::PopFont();
	}

	void ChartChartStatsWindow::DrawGui(ChartContext& context)
	{
		auto trimPrefix = [](std::string str) -> std::string {
			if (str.rfind("--", 0) == 0 || str.rfind("++", 0) == 0) return str.substr(2);
			return str;
		};

		static struct
		{
			u32 GreenDark = 0xFFACF7DC;
			u32 GreenBright = 0xFF95CCB8;
			u32 RedDark = 0xFF9BBAEF;
			u32 RedBright = 0xFF93B2E7;
			u32 WhiteDark = 0xFF95DCDC;
			u32 WhiteBright = 0xFFBBD3D3;
			b8 Show = false;
		} colors;

		assert(context.ChartSelectedCourse != nullptr);
		auto& chart = context.Chart;
		auto& course = *context.ChartSelectedCourse;

		Gui::PushStyleColor(ImGuiCol_Border, Gui::GetColorU32(ImGuiCol_Separator));
		Gui::BeginChild("BackgroundChild", Gui::GetContentRegionAvail(), true);
		Gui::PopStyleColor(1);
		defer{ Gui::EndChild(); };

		Gui::UpdateSmoothScrollWindow();

		Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
		{
			// Header with chart main information
			{
				Gui::PushStyleColor(ImGuiCol_Text, colors.GreenDark);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
				Gui::TextUnformatted("Chart Stats");
				Gui::PopFont();
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, colors.GreenBright);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
				Gui::Text("%s", chart.ChartTitle.c_str());
				Gui::PopFont();
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
				Gui::Text("%s", trimPrefix(chart.ChartSubtitle).c_str());
				Gui::Text("Charter: %s", course.CourseCreator.c_str());
				Gui::Text("%s Lv.%.*f %s", UI_StrRuntime(DifficultyTypeNames[(int)course.Type]), course.LevelDecimalPlaces, course.Level, GetStyleName(course.Style, course.PlayerSide).c_str());
				Gui::Separator();
				Gui::PopFont();
				Gui::PopStyleColor();
			}

			// Details
			{
				const auto& preview = context.Preview(*context.ChartSelectedCourse, context.ChartSelectedBranch);
				const auto& notes = preview.Notes_Normal;

				int _donCount = 0, _kaCount = 0, _kaDonCount = 0, _adLibCount = 0, _bombCount = 0, _maxCombo = 0;
				int red = 0, yellow = 0, pink = 0, clap = 0;
				for (const auto& note : notes)
				{
					_adLibCount += IsAdlibNote(note.Type);
					_bombCount += IsBombNote(note.Type);
					if (!IsComboNote(note.Type)) continue;
					++_maxCombo;
					switch (GetBongoHit(note.Type, preview.GameTypeAt(note.BeatTime)))
					{
					case BongoHit::Red: ++red; break;
					case BongoHit::Yellow: ++yellow; break;
					case BongoHit::Pink: ++pink; break;
					case BongoHit::Clap: ++clap; break;
					default:
						_donCount += IsDonNote(note.Type);
						_kaCount += IsKaNote(note.Type);
						_kaDonCount += IsKaDonNote(note.Type);
						break;
					}
				}

				f64 _density = _maxCombo / chart.ChartDuration.Seconds;

				Gui::PushStyleColor(ImGuiCol_Text, colors.RedDark);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
				Gui::Text("Max Combo: %d", _maxCombo);
				Gui::PopFont();
				Gui::PopStyleColor();

				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));

				Gui::PushStyleColor(ImGuiCol_Text, colors.RedDark);
				Gui::Text("Density: %.3f hit/s", _density);
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 122, 122, 255));
				Gui::Text("Don: %d", _donCount);
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, IM_COL32(122, 122, 255, 255));
				Gui::Text("Ka: %d", _kaCount);
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 122, 255, 255));
				Gui::Text("KaDon: %d", _kaDonCount);
				Gui::PopStyleColor();

				if (red + yellow + pink + clap > 0)
				{
					auto count = [](BongoHit hit, cstr label, int value)
					{
						Gui::PushStyleColor(ImGuiCol_Text, BongoHitColor(hit));
						Gui::Text("%s: %d", label, value);
						Gui::PopStyleColor();
					};
					count(BongoHit::Red, UI_Str("NOTE_TYPE_BONGO_RED"), red);
					count(BongoHit::Yellow, UI_Str("NOTE_TYPE_BONGO_YELLOW"), yellow);
					count(BongoHit::Pink, UI_Str("NOTE_TYPE_BONGO_PINK"), pink);
					count(BongoHit::Clap, UI_Str("NOTE_TYPE_BONGO_CLAP"), clap);
				}

				Gui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
				Gui::Text("Adlib: %d", _adLibCount);
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, IM_COL32(122, 122, 122, 255));
				Gui::Text("Bomb: %d", _bombCount);
				Gui::PopStyleColor();
				
				Gui::PopFont();

			}


		}
		Gui::PopFont();
	}

	std::string NoteTypeLabel(NoteType type)
	{
		auto pair = [](cstr taiko, cstr bongo) { return std::string(taiko) + " / " + bongo; };
		switch (type)
		{
		case NoteType::Don: return pair(UI_Str("NOTE_TYPE_DON"), UI_Str("NOTE_TYPE_BONGO_RED"));
		case NoteType::DonBig: return pair(UI_Str("NOTE_TYPE_DON_BIG"), UI_Str("NOTE_TYPE_BONGO_PINK"));
		case NoteType::Ka: return pair(UI_Str("NOTE_TYPE_KA"), UI_Str("NOTE_TYPE_BONGO_YELLOW"));
		case NoteType::KaBig: return pair(UI_Str("NOTE_TYPE_KA_BIG"), UI_Str("NOTE_TYPE_BONGO_CLAP"));
		case NoteType::Drumroll: return pair(UI_Str("NOTE_TYPE_DRUMROLL"), UI_Str("NOTE_TYPE_ROLL_PO"));
		case NoteType::DrumrollBig: return pair(UI_Str("NOTE_TYPE_DRUMROLL_BIG"), UI_Str("NOTE_TYPE_ROLL_DOUBLE"));
		case NoteType::Balloon: return UI_Str("NOTE_TYPE_BALLOON");
		case NoteType::BalloonSpecial: return UI_Str("NOTE_TYPE_BALLOON_EX");
		case NoteType::DonBigHand: return pair(UI_Str("NOTE_TYPE_DON_HAND"), UI_Str("NOTE_TYPE_BONGO_PINK")) + " [A]";
		case NoteType::KaBigHand: return pair(UI_Str("NOTE_TYPE_KA_HAND"), UI_Str("NOTE_TYPE_BONGO_CLAP")) + " [B]";
		case NoteType::KaDon: return pair(UI_Str("NOTE_TYPE_KADON"), UI_Str("NOTE_TYPE_BONGO_PINK")) + " [G]";
		case NoteType::Bomb: return UI_Str("NOTE_TYPE_BOMB");
		case NoteType::Adlib: return UI_Str("NOTE_TYPE_ADLIB");
		case NoteType::Fuse: return UI_Str("NOTE_TYPE_FUSEROLL");
		case NoteType::RollClap: return pair(UI_Str("NOTE_TYPE_DRUMROLL_BIG"), UI_Str("NOTE_TYPE_ROLL_CLAP")) + " [H]";
		case NoteType::RollPa: return pair(UI_Str("NOTE_TYPE_DRUMROLL"), UI_Str("NOTE_TYPE_ROLL_PA")) + " [I]";
		default: return {};
		}
	}

	void ChartHelpWindow::DrawGui(ChartContext& context)
	{
		static struct
		{
			u32 GreenDark = 0xFFACF7DC; // 0xFF60BE9C;
			u32 GreenBright = 0xFF95CCB8; // 0xFF60BE9C;
			u32 RedDark = 0xFF9BBAEF; // 0xFF72A0ED; // 0xFF71A4FA; // 0xFF7474EF; // 0xFF6363DE;
			u32 RedBright = 0xFF93B2E7; // 0xFFBAC2E4; // 0xFF6363DE;
			u32 WhiteDark = 0xFF95DCDC; // 0xFFEAEAEA;
			u32 WhiteBright = 0xFFBBD3D3; // 0xFFEAEAEA;
			b8 Show = false;
		} colors;
#if PEEPO_DEBUG
		if (Gui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && Gui::IsKeyPressed(ImGuiKey_GraveAccent))
			colors.Show ^= true;
		if (colors.Show)
		{
			Gui::ColorEdit4_U32("Green Dark", &colors.GreenDark);
			Gui::ColorEdit4_U32("Green Bright", &colors.GreenBright);
			Gui::ColorEdit4_U32("Red Dark", &colors.RedDark);
			Gui::ColorEdit4_U32("Red Bright", &colors.RedBright);
			Gui::ColorEdit4_U32("White Dark", &colors.WhiteDark);
			Gui::ColorEdit4_U32("White Bright", &colors.WhiteBright);
		}
#endif

		Gui::PushStyleColor(ImGuiCol_Border, Gui::GetColorU32(ImGuiCol_Separator));
		Gui::BeginChild("BackgroundChild", Gui::GetContentRegionAvail(), true);
		Gui::PopStyleColor(1);
		defer { Gui::EndChild(); };

		Gui::UpdateSmoothScrollWindow();

		// TODO: Maybe use .md markup language to write instructions (?) (how feasable would it be to integrate peepo emotes inbetween text..?)
		Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
		{
			{
				Gui::PushStyleColor(ImGuiCol_Text, colors.GreenDark);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
				Gui::TextUnformatted("Welcome to Peepo Drum Kit (OpenTaiko team version)");
				Gui::PopFont();
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, colors.GreenBright);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
				Gui::TextWrapped("Things are still very much WIP and subject to change with some features still missing " UTF8_FeelsOkayMan);
				Gui::Separator();
				Gui::TextUnformatted("");
				Gui::PopFont();
				Gui::PopStyleColor();
			}

			{
				Gui::PushStyleColor(ImGuiCol_Text, colors.RedDark);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
				Gui::TextUnformatted("Basic Controls:");
				Gui::PopFont();
				Gui::PopStyleColor();

				Gui::PushStyleColor(ImGuiCol_Text, colors.RedBright);
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Small));
				if (Gui::BeginTable("ControlsTable", 2, ImGuiTableFlags_BordersInner | ImGuiTableFlags_NoSavedSettings))
				{
					static constexpr auto row = [&](auto funcLeft, auto funcRight)
					{
						Gui::TableNextRow();
						Gui::TableSetColumnIndex(0); funcLeft();
						Gui::TableSetColumnIndex(1); funcRight();
					};
					static constexpr auto rowSeparator = []() { row([] { Gui::Text(""); }, [] {}); };

					row([] { Gui::Text("Move cursor"); }, [] { Gui::Text("Mouse Left"); });
					row([] { Gui::Text("Select items"); }, [] { Gui::Text("Mouse Right"); });
					row([] { Gui::Text("Scroll"); }, [] { Gui::Text("Mouse Wheel"); });
					row([] { Gui::Text("Scroll panning"); }, [] { Gui::Text("Mouse Middle"); });
					row([] { Gui::Text("Zoom"); }, [] { Gui::Text("Alt + Mouse Wheel"); });
					row([] { Gui::Text("Fast (Action)"); }, [] { Gui::Text("Shift + { Action }"); });
					row([] { Gui::Text("Slow (Action)"); }, [] { Gui::Text("Alt + { Action }"); });
					rowSeparator();
					row([] { Gui::Text("Play / pause"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_TogglePlayback).Data); });
					row([] { Gui::Text("Taiko / Bongo"); }, [] { Gui::Text("Add / remove note"); });
					auto noteRow = [&](NoteType type, const MultiInputBinding& keys, bool alt = false)
					{
						row([&] { Gui::TextWrapped("%s", NoteTypeLabel(type).c_str()); }, [&]
						{
							std::string shortcuts;
							for (const auto& key : keys)
							{
								if (!shortcuts.empty()) shortcuts += " / ";
								if (alt) shortcuts += "Alt + ";
								shortcuts += ToShortcutString(key).Data;
							}
							Gui::TextWrapped("%s", shortcuts.c_str());
						});
					};
					noteRow(NoteType::Don, *Settings.Input.Timeline_PlaceNoteDon);
					noteRow(NoteType::Ka, *Settings.Input.Timeline_PlaceNoteKa);
					noteRow(NoteType::DonBig, *Settings.Input.Timeline_PlaceNoteDon, true);
					noteRow(NoteType::KaBig, *Settings.Input.Timeline_PlaceNoteKa, true);
					noteRow(NoteType::Drumroll, *Settings.Input.Timeline_PlaceNoteDrumroll);
					noteRow(NoteType::DrumrollBig, *Settings.Input.Timeline_PlaceNoteDrumroll, true);
					noteRow(NoteType::RollPa, *Settings.Input.Timeline_PlaceNoteRollPa);
					noteRow(NoteType::RollClap, *Settings.Input.Timeline_PlaceNoteRollClap);
					noteRow(NoteType::Balloon, *Settings.Input.Timeline_PlaceNoteBalloon);
					noteRow(NoteType::BalloonSpecial, *Settings.Input.Timeline_PlaceNoteBalloon, true);
					rowSeparator();
					row([] { Gui::Text("Fill range-selection with notes"); }, [] { Gui::Text("Shift + { Note }"); });
					row([] { Gui::Text("Start / end range-selection"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_StartEndRangeSelection).Data); });
					row([] { Gui::Text("Grid division"); }, [] { Gui::Text("Mouse [X1/X2] / [%s/%s]", ToShortcutString(*Settings.Input.Timeline_IncreaseGridDivision).Data, ToShortcutString(*Settings.Input.Timeline_DecreaseGridDivision).Data); });
					row([] { Gui::Text("Step cursor"); }, [] { Gui::Text("%s / %s", ToShortcutString(*Settings.Input.Timeline_StepCursorLeft).Data, ToShortcutString(*Settings.Input.Timeline_StepCursorRight).Data); });
					rowSeparator();
					row([] { Gui::Text("Move selected items"); }, [] { Gui::Text("Mouse Left (Hover)"); });
					row([] { Gui::Text("Cut selected items"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_Cut).Data); });
					row([] { Gui::Text("Copy selected items"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_Copy).Data); });
					row([] { Gui::Text("Paste selected items"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_Paste).Data); });
					row([] { Gui::Text("Delete selected items"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_DeleteSelection).Data); });
					rowSeparator();
					row([] { Gui::Text("Playback speed"); }, [] { Gui::Text("%s / %s", ToShortcutString(*Settings.Input.Timeline_DecreasePlaybackSpeed).Data, ToShortcutString(*Settings.Input.Timeline_IncreasePlaybackSpeed).Data); });
					row([] { Gui::Text("Toggle metronome"); }, [] { Gui::Text(ToShortcutString(*Settings.Input.Timeline_ToggleMetronome).Data); });

					Gui::EndTable();
				}
				Gui::PopFont();
				Gui::PopStyleColor();
			}

			{
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
				Gui::PushStyleColor(ImGuiCol_Text, colors.WhiteDark);
				Gui::TextUnformatted("");
				Gui::TextUnformatted("About reading and writing TJAs:");
				Gui::PopStyleColor();
				Gui::Separator();

				Gui::PushStyleColor(ImGuiCol_Text, colors.WhiteBright);
				Gui::TextWrapped(
					"NOTE: This is an altered, unofficial version of Peepo Drum Kit aimed to support wider gimmicks and to be a best fit with OpenTaiko.\n"
					"Some main components are altered, like the 1/192nd grid being extended to be able to support odd tuplets (Quintuplets, Septuplets, Nonuplets.)\n"
					"Saving a TJA may change formatting, comments and unsupported commands.\n"
					"Check Help > Import diagnostics for details about the current chart.\n"
					"\n"
					"To prevent the user from accidentally overwriting existing TJAs, that have not originally been created via this program (as marked by a \"PeepoDrumKit\" comment),\n"
					"edited TJAs will therefore have a \".bak\" backup file created in-place before being overwritten.\n"
					"\n"
					"With that said, none of this should be a problem when creating new charts from inside the program itself\n"
					"as the goal is for the user to not have to interact with the \".tja\" in text form at all " UTF8_PeepoCoffeeBlonket);
				Gui::PopStyleColor();
				Gui::PopFont();
			}
		}
		Gui::PopFont();
	}

	void ChartUndoHistoryWindow::DrawGui(ChartContext& context)
	{
		const auto& undoStack = context.Undo.UndoStack;
		const auto& redoStack = context.Undo.RedoStack;
		i32 undoClickedIndex = -1, redoClickedIndex = -1;

		const auto& style = Gui::GetStyle();
		// NOTE: Desperate attempt for the table row selectables to not having any spacing between them
		Gui::PushStyleVar(ImGuiStyleVar_CellPadding, { style.CellPadding.x, GuiScale(4.0f) });
		Gui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { style.ItemSpacing.x, GuiScale(8.0f) });
		Gui::PushStyleColor(ImGuiCol_Header, Gui::GetColorU32(ImGuiCol_Header, 0.5f));
		Gui::PushStyleColor(ImGuiCol_HeaderHovered, Gui::GetColorU32(ImGuiCol_HeaderHovered, 0.5f));
		defer { Gui::PopStyleColor(2); Gui::PopStyleVar(2); };

		if (Gui::BeginTable("UndoHistoryTable", 2, ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, Gui::GetContentRegionAvail()))
		{
			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
			Gui::TableSetupScrollFreeze(0, 1);
			Gui::TableSetupColumn(UI_Str("UNDO_HISTORY_DESCRIPTION"), ImGuiTableColumnFlags_None);
			Gui::TableSetupColumn(UI_Str("UNDO_HISTORY_TIME"), ImGuiTableColumnFlags_None);
			Gui::TableHeadersRow();
			Gui::PopFont();

			static constexpr auto undoCommandRow = [](Undo::CommandInfo commandInfo, CPUTime creationTime, const void* id, b8 isSelected)
			{
				Gui::TableNextRow();
				Gui::TableSetColumnIndex(0);
				char labelBuffer[256]; sprintf_s(labelBuffer, "%.*s###%p", FmtStrViewArgs(commandInfo.Description), id);
				const b8 clicked = Gui::Selectable(labelBuffer, isSelected, ImGuiSelectableFlags_SpanAllColumns);

				// TODO: Display as formatted local time instead of time relative to program startup (?)
				Gui::TableSetColumnIndex(1);
				Gui::TextDisabled("%s", CPUTime::DeltaTime(CPUTime {}, creationTime).ToString().c_str());
				return clicked;
			};

			if (undoCommandRow(Undo::CommandInfo { UI_Str("UNDO_HISTORY_INITIAL_STATE") }, CPUTime {}, nullptr, undoStack.empty()))
				context.Undo.Undo(undoStack.size());

			if (!undoStack.empty())
			{
				ImGuiListClipper clipper; clipper.Begin(static_cast<i32>(undoStack.size()));
				while (clipper.Step())
				{
					for (i32 i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
					{
						if (undoCommandRow(undoStack[i]->GetInfo(), undoStack[i]->CreationTime, undoStack[i].get(), ((i + 1) == undoStack.size())))
							undoClickedIndex = i;
					}
				}
			}

			if (!redoStack.empty())
			{
				Gui::PushStyleColor(ImGuiCol_Text, Gui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				ImGuiListClipper clipper; clipper.Begin(static_cast<i32>(redoStack.size()));
				while (clipper.Step())
				{
					for (i32 i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
					{
						const i32 redoIndex = ((static_cast<i32>(redoStack.size()) - 1) - i);
						if (undoCommandRow(redoStack[redoIndex]->GetInfo(), redoStack[redoIndex]->CreationTime, redoStack[redoIndex].get(), false))
							redoClickedIndex = redoIndex;
					}
				}
				Gui::PopStyleColor();
			}

			// NOTE: Auto scroll if not already at bottom
			if (Gui::GetScrollY() >= Gui::GetScrollMaxY())
				Gui::SetScrollHereY(1.0f);

			Gui::EndTable();
		}

		if (InBounds(undoClickedIndex, undoStack))
			context.Undo.Undo(undoStack.size() - undoClickedIndex - 1);
		else if (InBounds(redoClickedIndex, redoStack))
			context.Undo.Redo(redoStack.size() - redoClickedIndex);
	}

	void TempoCalculatorWindow::DrawGui(ChartContext& context)
	{
		Gui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
		Gui::PushStyleColor(ImGuiCol_Button, Gui::GetStyleColorVec4(ImGuiCol_Header));
		Gui::PushStyleColor(ImGuiCol_ButtonHovered, Gui::GetStyleColorVec4(ImGuiCol_HeaderHovered));
		Gui::PushStyleColor(ImGuiCol_ButtonActive, Gui::GetStyleColorVec4(ImGuiCol_HeaderActive));
		{
			const b8 windowFocused = Gui::IsWindowFocused() && (Gui::GetActiveID() == 0);
			const b8 tapPressed = windowFocused && Gui::IsAnyPressed(*Settings.Input.TempoCalculator_Tap, false);
			const b8 resetPressed = windowFocused && Gui::IsAnyPressed(*Settings.Input.TempoCalculator_Reset, false);
			const b8 resetDown = windowFocused && Gui::IsAnyDown(*Settings.Input.TempoCalculator_Reset);

			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
			{
				const Time lastBeatDuration = Time::FromSec(60.0 / Round(Calculator.LastTempo.BPM));
				const f32 tapBeatLerpT = ImSaturate((Calculator.TapCount == 0) ? 1.0f : static_cast<f32>(Calculator.LastTap.GetElapsed() / lastBeatDuration));
				const ImVec4 animatedButtonColor = ImLerp(Gui::GetStyleColorVec4(ImGuiCol_ButtonActive), Gui::GetStyleColorVec4(ImGuiCol_Button), tapBeatLerpT);

				const b8 hasTimedOut = Calculator.HasTimedOut();
				Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_Text, (Calculator.TapCount > 0 && hasTimedOut) ? 0.8f : 1.0f));
				Gui::PushStyleColor(ImGuiCol_Button, animatedButtonColor);
				Gui::PushStyleColor(ImGuiCol_ButtonHovered, (Calculator.TapCount > 0 && !hasTimedOut) ? animatedButtonColor : Gui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
				Gui::PushStyleColor(ImGuiCol_ButtonActive, (Calculator.TapCount > 0 && !hasTimedOut) ? animatedButtonColor : Gui::GetStyleColorVec4(ImGuiCol_ButtonActive));

				char buttonName[32]; sprintf_s(buttonName, (Calculator.TapCount == 0) ? UI_Str("ACT_TEMPO_CALCULATOR_TAP") : (Calculator.TapCount == 1) ? UI_Str("INFO_TEMPO_CALCULATOR_TAP_FIRST_BEAT") : "%.2f BPM", Calculator.LastTempo.BPM);
				if (tapPressed | Gui::ButtonEx(buttonName, vec2(-1.0f, Gui::GetFrameHeightWithSpacing() * 3.0f), ImGuiButtonFlags_PressedOnClick))
				{
					context.SfxVoicePool.PlaySound(SoundEffectType::MetronomeBeat);
					Calculator.Tap();
				}

				Gui::PopStyleColor(4);
			}
			Gui::PopFont();

			Gui::PushStyleColor(ImGuiCol_Text, Gui::GetStyleColorVec4((Calculator.TapCount > 0) ? ImGuiCol_Text : ImGuiCol_TextDisabled));
			Gui::PushStyleColor(ImGuiCol_Button, Gui::GetStyleColorVec4(resetDown ? ImGuiCol_ButtonActive : ImGuiCol_Button));
			if (resetPressed | Gui::Button(UI_WindowName("ACT_TEMPO_CALCULATOR_RESET"), vec2(-1.0f, Gui::GetFrameHeightWithSpacing() * 1.0f)))
			{
				if (Calculator.TapCount > 0)
					context.SfxVoicePool.PlaySound(SoundEffectType::MetronomeBar);
				Calculator.Reset();
			}
			Gui::PopStyleColor(2);
		}
		Gui::PopStyleColor(3);
		Gui::PopStyleVar(1);

		Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
		if (Gui::BeginTable("Table", 2, ImGuiTableFlags_BordersInner | ImGuiTableFlags_NoSavedSettings, Gui::GetContentRegionAvail()))
		{
			cstr formatStrBPM_g = (Calculator.TapCount > 1) ? "%g BPM" : "--.-- BPM";
			cstr formatStrBPM_2f = (Calculator.TapCount > 1) ? "%.2f BPM" : "--.-- BPM";
			static constexpr auto row = [&](auto funcLeft, auto funcRight)
			{
				Gui::TableNextRow();
				Gui::TableSetColumnIndex(0); Gui::AlignTextToFramePadding(); funcLeft();
				Gui::TableSetColumnIndex(1); Gui::AlignTextToFramePadding(); Gui::SetNextItemWidth(-1.0f); funcRight();
			};
			row([&] { Gui::TextUnformatted(UI_Str("LABEL_TEMPO_CALCULATOR_NEAREST_WHOLE")); }, [&]
			{
				f32 v = Round(Calculator.LastTempo.BPM);
				Gui::InputFloat("##NearestWhole", &v, 0.0f, 0.0f, formatStrBPM_g, ImGuiInputTextFlags_ReadOnly);
			});
			row([&] { Gui::TextUnformatted(UI_Str("LABEL_TEMPO_CALCULATOR_NEAREST")); }, [&]
			{
				f32 v = Calculator.LastTempo.BPM;
				Gui::InputFloat("##Nearest", &v, 0.0f, 0.0f, formatStrBPM_2f, ImGuiInputTextFlags_ReadOnly);
			});
			row([&] { Gui::TextUnformatted(UI_Str("LABEL_TEMPO_CALCULATOR_MIN_AND_MAX")); }, [&]
			{
				f32 v[2] = { Calculator.LastTempoMin.BPM, Calculator.LastTempoMax.BPM };
				Gui::InputFloat2("##MinMax", v, formatStrBPM_2f, ImGuiInputTextFlags_ReadOnly);
			});
			row([&] { Gui::TextUnformatted(UI_Str("LABEL_TEMPO_CALCULATOR_TAPS")); }, [&]
			{
				Gui::Text((Calculator.TapCount == 1) ? UI_Str("INFO_TEMPO_CALCULATOR_TAPS_FIRST_BEAT") : UI_Str("INFO_TEMPO_CALCULATOR_TAPS_FMT_%d_TAPS"), Calculator.TapCount);
			});
			// NOTE: ReadOnly InputFloats specifically to allow easy copy and paste
			Gui::EndTable();
		}
		Gui::PopFont();
	}

	template <typename T, typename TEUnit, typename TConvert, typename TClamp, typename TFloatEdit, typename... Ts>
	static b8 GuiEditInUnit(T* value, TEUnit unit,
		TConvert&& convertTo, TConvert&& convertFrom, TClamp&& clamp, TFloatEdit&& guiEdit, Ts&&... args)
	{
		size_t i_unit = EnumToIndex(unit);
		T v = convertTo[i_unit](*value, args...);
		b8 res = guiEdit(&v);
		*value = convertFrom[i_unit](clamp(v), std::forward<Ts>(args)...);
		return res;
	}

	template <typename T, typename TEUnit, typename TConvert, typename TClamp, typename TStep, typename... Ts>
	static b8 SpinInUnit(cstr label, T* value, TEUnit unit,
		TConvert&& convertTo, TConvert&& convertFrom, TClamp&& clamp, TStep&& step, TStep&& stepFast, cstr format, Ts&&... args)
	{
		size_t i_unit = EnumToIndex(unit);
		return GuiEditInUnit(value, unit, convertTo, convertFrom, clamp,
			[&](T* v)
			{
				if constexpr (expect_type_v<T, i32>)
					return Gui::SpinInt(label, v, step[i_unit], stepFast[i_unit], format);
				else if constexpr (expect_type_v<T, f32>)
					return Gui::SpinFloat(label, v, step[i_unit], stepFast[i_unit], format);
				else if constexpr (expect_type_v<T, f64>)
					return Gui::SpinDouble(label, v, step[i_unit], stepFast[i_unit], format);
				else
					return Gui::SpinScalar(label, v, step[i_unit], stepFast[i_unit], format);
			},
			args...);
	}

	template <typename T, typename TEUnit, typename TConvert, typename TClamp, typename TStep, typename... Ts>
	static b8 DragLabelInUnit(cstr label, T* value, TEUnit unit,
		TConvert&& convertTo, TConvert&& convertFrom, TClamp&& clamp, TStep&& dragSpeed, Ts&&... args)
	{
		size_t i_unit = EnumToIndex(unit);
		return GuiEditInUnit(value, unit, convertTo, convertFrom, clamp,
			[&](T* v) { return GuiDragLabel(label, v, dragSpeed[i_unit]); },
			args...);
	}

	enum class EScrollUnit { Scroll, BPM, Count };
	constexpr cstr scrollUnitNames[] = { "x", "BPM" };
	constexpr f32 scrollUnitStep[] = { 0.1f, 1.0f };
	constexpr f32 scrollUnitStepFast[] = { 0.5f, 10.0f };
	constexpr f32 scrollUnitDragSpeed[] = { 0.005f, 0.01f };
	std::function<f32(f32, Tempo)> scrollUnitConvertTo[] = {
		[](f32 v, Tempo tempo) { return v; },
		[](f32 v, Tempo tempo) { return ScrollSpeedToTempo(v, tempo).BPM; },
	};
	std::function<f32(f32, Tempo)> scrollUnitConvertFrom[] = {
		[](f32 v, Tempo tempo) { return v; },
		[](f32 v, Tempo tempo) { return ScrollTempoToSpeed(Tempo(v), tempo); },
	};
	constexpr f32 scrollUnitMin[] = { MinScrollSpeed, MinScrollBPM };
	constexpr f32 scrollUnitMax[] = { MaxScrollSpeed, MaxScrollBPM };
	static b8 DragLabelInUnit(cstr label, f32* value, EScrollUnit unit, Tempo tempoAtCursor)
	{
		size_t i_unit = EnumToIndex(unit);
		return DragLabelInUnit(label, value, unit, scrollUnitConvertTo, scrollUnitConvertFrom,
			[&](f32 v) { return Clamp(v, scrollUnitMin[i_unit], scrollUnitMax[i_unit]); },
			scrollUnitDragSpeed, tempoAtCursor);
	}
	static b8 SpinInUnit(cstr label, f32* value, EScrollUnit unit, cstr format, Tempo tempoAtCursor)
	{
		size_t i_unit = EnumToIndex(unit);
		return SpinInUnit(label, value, unit, scrollUnitConvertTo, scrollUnitConvertFrom,
			[&](f32 v) { return Clamp(v, scrollUnitMin[i_unit], scrollUnitMax[i_unit]); },
			scrollUnitStep, scrollUnitStepFast, format, tempoAtCursor);
	}

	using TempChartItem = ChartInspectorWindow::TempChartItem;

	template <typename HintT = keep_deduced_t, typename GetF, typename SetF, typename ClampF,
		typename DeducedT = std::invoke_result_t<GetF, const TempChartItem&, i32>,
		typename T = decltype(keep_or_static_cast<HintT>(std::declval<DeducedT>())),
		expect_type_t<std::invoke_result_t<SetF, TempChartItem&, T, i32>, void> = true,
		expect_type_t<std::invoke_result_t<ClampF, T, i32>, T, DeducedT> = true>
	static b8 SetPropertyMultiSelection(std::vector<TempChartItem>& SelectedItems, const MultiEditWidgetResult& widgetOut,
		GetF&& getValue, SetF&& setValue, ClampF&& clampValue, i32 components = 1)
	{
		if (!(widgetOut.HasValueExact || widgetOut.HasValueIncrement))
			return false;

		b8 valueWasChanged = false;
		for (i32 c = 0; c < components; ++c) {
			if (widgetOut.HasValueExact & (1 << c)) {
				for (auto& selectedItem : SelectedItems)
					setValue(selectedItem, get<T[]>(widgetOut.ValueExact)[c], c);
				valueWasChanged = true;
			} else if (widgetOut.HasValueIncrement & (1 << c)) {
				for (auto& selectedItem : SelectedItems)
					setValue(selectedItem, clampValue(T{ getValue(selectedItem, c) + get<T[]>(widgetOut.ValueIncrement)[c] }, c), c);
				valueWasChanged = true;
			}
		}
		return valueWasChanged;
	}

	template <typename HintT = keep_deduced_t, typename GetF, typename SetF,
		typename DeducedT = std::invoke_result_t<GetF, const TempChartItem&, i32>,
		typename T = decltype(keep_or_static_cast<HintT>(std::declval<DeducedT>()))>
	static b8 SetPropertyMultiSelection(std::vector<TempChartItem>& SelectedItems, const MultiEditWidgetParam& widgetIn, const MultiEditWidgetResult& widgetOut,
		GetF&& getValue, SetF&& setValue)
	{
		if (widgetIn.EnableClamp) {
			return SetPropertyMultiSelection<HintT>(SelectedItems, widgetOut, getValue, setValue,
				[&](const T& v, i32 c) { return Clamp(v, get<T[]>(widgetIn.ValueClampMin)[c], get<T[]>(widgetIn.ValueClampMax)[c]); }, widgetIn.Components);
		} else {
			return SetPropertyMultiSelection<HintT>(SelectedItems, widgetOut, getValue, setValue,
				[](auto&& v, i32) { return v; }, widgetIn.Components);
		}
	}

	template <typename GetF>
	constexpr auto getDefaultIsEqualValues(GetF&& getValue)
	{
		return [&](const TempChartItem& item, auto v, i32 c) { return ApproxmiatelySame(getValue(item, c), v); };
	}

	template <typename HintT = keep_deduced_t, typename GetF, typename SetF, typename EqualF,
		typename DeducedT = std::invoke_result_t<GetF, const TempChartItem&, i32>,
		typename T = decltype(keep_or_static_cast<HintT>(std::declval<DeducedT>())),
		expect_type_t<std::invoke_result_t<SetF, TempChartItem&, T, i32>, void> = true,
		expect_type_t<std::invoke_result_t<EqualF, const TempChartItem&, T, i32>, b8> = true>
	static b8 DrawInterpolationProperty(std::string_view label, T step, T stepFast, b8 enableClamp, T minValue, T maxValue, cstr format,
		std::vector<TempChartItem>& SelectedItems, b8 areAllValueTheSame,
		GetF&& getValue, SetF&& setValue, EqualF&& isEqualValues, i32 component = 0)
	{
		// TODO: Maybe option to switch between Beat/Time interpolation modes (?)
		static constexpr auto getT = [](const TempChartItem& item) -> f64 { return item.MemberValues.BeatStart().BeatsFraction(); };
		static constexpr auto getInterpolatedValue = [](const TempChartItem& startItem, const TempChartItem& endItem, const TempChartItem& thisItem, const T& startValue, const T& endValue) -> T
		{
			return ConvertRange(getT(startItem), getT(endItem), startValue, endValue, getT(thisItem));
		};

		TempChartItem* startItem = !SelectedItems.empty() ? &SelectedItems.front() : nullptr;
		TempChartItem* endItem = !SelectedItems.empty() ? &SelectedItems.back() : nullptr;
		T inOutStartEnd[2] = {
			static_cast<T>(startItem ? getValue(*startItem, component) : std::nan("")),
			static_cast<T>(endItem ? getValue(*endItem, component) : std::nan("")),
		};

		const b8 isSelectionTooSmall = (SelectedItems.size() < 2);
		b8 isSelectionAlreadyInterpolated = true;
		if (!isSelectionTooSmall) {
			for (const auto& thisItem : SelectedItems) {
				if (!isEqualValues(thisItem, getInterpolatedValue(*startItem, *endItem, thisItem, inOutStartEnd[0], inOutStartEnd[1]), component))
					isSelectionAlreadyInterpolated = false;
			}
		}

		// NOTE: Invalid selection		-> "..." dummied out
		//		 All the same			-> "=" marker
		//		 Mixed values			-> "()" values
		//		 Already interpolated	-> regular values
		char previewBuffersStartEnd[2][64];
		cstr previewStrings[2] = { nullptr, nullptr };
		if (isSelectionTooSmall) {
			previewStrings[0] = "...";
			previewStrings[1] = "...";
		} else if (areAllValueTheSame) {
			previewStrings[1] = "=";
		} else if (!isSelectionAlreadyInterpolated) {
			for (int i = 0; i < ArrayCountI32(previewStrings); ++i) {
				previewStrings[i] = previewBuffersStartEnd[i];
				strcpy_s(previewBuffersStartEnd[i], "(");
				sprintf_s(previewBuffersStartEnd[i] + 1, sizeof(previewBuffersStartEnd[i]) - 1, format, inOutStartEnd[i]);
				strcat_s(previewBuffersStartEnd[i], ")");
			}
		}

		Gui::BeginDisabled(isSelectionTooSmall);
		b8 valueWasChanged = false;
		if (GuiPropertyRangeInterpolationEditWidget(label, inOutStartEnd, step, stepFast, enableClamp, minValue, maxValue, format, previewStrings)) {
			for (auto& thisItem : SelectedItems)
				setValue(thisItem, getInterpolatedValue(*startItem, *endItem, thisItem, inOutStartEnd[0], inOutStartEnd[1]), component);
			valueWasChanged = true;
		}
		Gui::EndDisabled();
		return valueWasChanged;
	}

	template <typename HintT = keep_deduced_t, typename GetF, typename SetF, typename EqualF,
		typename DeducedT = std::invoke_result_t<GetF, const TempChartItem&, i32>,
		typename T = decltype(keep_or_static_cast<HintT>(std::declval<DeducedT>()))>
	static b8 DrawInterpolationProperty(std::string_view label, const MultiEditWidgetParam& widgetIn, std::vector<TempChartItem>& SelectedItems,
		GetF&& getValue, SetF&& setValue, EqualF&& equalValues, i32 component = 0)
	{
		return DrawInterpolationProperty<HintT>(label, get<T[]>(widgetIn.ButtonStep)[component], get<T[]>(widgetIn.ButtonStepFast)[component],
			widgetIn.EnableClamp, get<T[]>(widgetIn.ValueClampMin)[component], get<T[]>(widgetIn.ValueClampMax)[component], widgetIn.FormatString,
			SelectedItems, !(widgetIn.HasMixedValues & (1 << component)), getValue, setValue, equalValues, component);
	}

	template <typename HintT = keep_deduced_t, typename GetF, typename SetF>
	static b8 DrawInterpolationProperty(std::string_view label, const MultiEditWidgetParam& widgetIn, std::vector<TempChartItem>& SelectedItems,
		GetF&& getValue, SetF&& setValue, i32 component = 0)
	{
		return DrawInterpolationProperty<HintT>(label, widgetIn, SelectedItems, getValue, setValue, getDefaultIsEqualValues(getValue), component);
	}

	static std::map<std::tuple<SprID, u32, float, float, float, float>, ImImageQuad> sprImageQuadCache = {};
	// [{sprite_id, tint_col, uv0.x, uv0.y, uv1.x, uv1.y}] = quad;
	// Cannot use std::unordered_map because std::hash<std::tuple<...>> is not defined.
	static i32 sprImageGuiScaleCache = GuiScaleFactorCurrent;

	static bool SpriteButton(const char* tooltip_key, const ChartContext& context, SprID sprite_id, const ImVec2& button_size,
		const ImVec2& uv0 = ImVec2(0, 0), const ImVec2& uv1 = ImVec2(1, 1),
		const ImVec4& bg_col = ImVec4(0, 0, 0, 0), const ImVec4& tint_col = ImVec4(1, 1, 1, 1))
	{
		if (GuiScaleFactorCurrent != sprImageGuiScaleCache) {
			sprImageQuadCache.clear(); // remove invalidated textures
		}

		u32 u32_tint_col = Gui::ColorConvertFloat4ToU32(tint_col);
		ImImageQuad& quad = sprImageQuadCache[{sprite_id, u32_tint_col, uv0.x, uv0.y, uv1.x, uv1.y}];
		ImTextureID tex_id = quad.TexID;
		if (tex_id == 0) {
			SprUV quadUV = SprUV::FromRect(uv0, uv1);
			if (context.Gfx.GetImageQuad(quad, sprite_id, { {0, 0}, {0, 0}, {1, 1,}, 0 }, u32_tint_col, quadUV)) {
				tex_id = quad.TexID;
			}
			else {
				sprImageQuadCache.erase({ sprite_id, u32_tint_col, uv0.x, uv0.y, uv1.x, uv1.y });
				tex_id = 0;
			}
		}

		bool res;
		if (tex_id == 0) {
			res = Gui::Button(tooltip_key, button_size);
		}
		else {
			ImVec2 image_size = { button_size.x - 2 * Gui::GetStyle().FramePadding.x, button_size.y - 2 * Gui::GetStyle().FramePadding.y };
			res = Gui::ImageButton(tooltip_key, tex_id, image_size, uv0, uv1, bg_col, tint_col);
		}
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_ForTooltip)) {
			// prevent hidden ID from displaying
			std::string_view tooltip = tooltip_key;
			if (size_t idxID = tooltip.find_first_of("##"); idxID != tooltip.npos)
				tooltip = tooltip.substr(0, idxID);
			ImGui::SetTooltip("%.*s", tooltip.size(), tooltip.data());
		}
		return res;
	}

	auto GetRangeSelectToTimeTailButtonDrawer(const ChartContext& context, const ChartTimeline& timeline) {
		return [&](Gui::InputScalarWithButtonsResult* result, auto type, MultiEditDataUnion* v)
		{
			Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
			Gui::BeginDisabled(!context.RangeSelection.IsActiveAndHasEnd());
			if (SpriteButton(UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() })) {
				v->F64 = context.GetRangeSelectionDuration().Seconds;
				result->ValueChanged = true;
			}
			Gui::EndDisabled();
		};
	}

	void ChartInspectorWindow::DrawGui(ChartContext& context, const ChartTimeline& timeline)
	{
		Gui::UpdateSmoothScrollWindow();

		assert(context.ChartSelectedCourse != nullptr);
		auto& chart = context.Chart;
		auto& course = *context.ChartSelectedCourse;

		if (context.FocusBranchInspector) Gui::SetNextItemOpen(true);
		if (Gui::CollapsingHeader(UI_Str("DETAILS_INSPECTOR_SELECTED_ITEMS"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (context.FocusBranchInspector) Gui::SetScrollHereY(0.0f);
			context.FocusBranchInspector = false;
			defer { SelectedItems.clear(); };

			// fetch values from events
			BeatSortedForwardIterator<TempoChange> scrollTempoChangeIt {};
			ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it)
			{
				TempChartItem& out = SelectedItems.emplace_back();
				out.List = it.List;
				out.Index = it.Index;
				out.AvailableMembers = GetAvailableMemberFlags(it.List);

				for (GenericMember member = {}; member < GenericMember::Count; IncrementEnum(member))
				{
					if (out.AvailableMembers & EnumToFlag(member))
					{
						const b8 success = TryGet(course, it.List, it.Index, member, out.MemberValues[member]);
						assert(success);
					}
				}

				if (it.List == GenericList::ScrollChanges || it.List == GenericList::HiSpeedChanges)
					out.BaseScrollTempo = TempoOrDefault(scrollTempoChangeIt.Next(course.TempoMap.Tempo.Sorted, out.MemberValues.BeatStart()));
			});

			// get event count
			GenericMemberFlags commonAvailableMemberFlags = SelectedItems.empty() ? GenericMemberFlags_None : GenericMemberFlags_All;
			GenericList commonListType = SelectedItems.empty() ? GenericList::Count : SelectedItems[0].List;
			size_t perListSelectionCounts[EnumCount<GenericList>] = {};
			{

				for (const TempChartItem& item : SelectedItems)
				{
					commonAvailableMemberFlags &= item.AvailableMembers;
					perListSelectionCounts[EnumToIndex(item.List)]++;
					if (item.List != commonListType)
						commonListType = GenericList::Count;
				}
			}

			// get value range statistics
			GenericMemberFlags commonEqualMemberFlags = commonAvailableMemberFlags;
			AllGenericMembersUnionArray sharedValues = {};
			AllGenericMembersUnionArray mixedValuesMin = {};
			AllGenericMembersUnionArray mixedValuesMax = {};
			Tempo sharedScrollTempo = {};
			Tempo mixedScrollTempoMin = {};
			Tempo mixedScrollTempoMax = {};
			Tempo sharedScrollTempoImag = {};
			Tempo mixedScrollTempoImagMin = {};
			Tempo mixedScrollTempoImagMax = {};
			Tempo sharedHiSpeedTempo = {};
			Tempo mixedHiSpeedTempoMin = {};
			Tempo mixedHiSpeedTempoMax = {};
			Tempo sharedHiSpeedTempoImag = {};
			Tempo mixedHiSpeedTempoImagMin = {};
			Tempo mixedHiSpeedTempoImagMax = {};
			b8 isAnyRegularNoteSelected = false, isAnyDrumrollNoteSelected = false, isAnyBalloonNoteSelected = false;
			b8 areAllSelectedNotesSmall = true, areAllSelectedNotesBig = true, areAllSelectedNotesHand = true;
			b8 perNoteTypeHasAtLeastOneSelected[EnumCount<NoteType>] = {};
			b8 isAnyTimeSignatureInvalid = false;
			if (!SelectedItems.empty())
			{
				for (GenericMember member = {}; member < GenericMember::Count; IncrementEnum(member))
				{
					mixedValuesMin[member] = mixedValuesMax[member] = sharedValues[member] = SelectedItems[0].MemberValues[member];
					if (member == GenericMember::F32_ScrollSpeed) {
						mixedScrollTempoMin = mixedScrollTempoMax = sharedScrollTempo = ScrollSpeedToTempo(sharedValues[member].CPX.GetRealPart(), SelectedItems[0].BaseScrollTempo);
						mixedScrollTempoImagMin = mixedScrollTempoImagMax = sharedScrollTempoImag = ScrollSpeedToTempo(sharedValues[member].CPX.GetImaginaryPart(), SelectedItems[0].BaseScrollTempo);
					}
				}

				for (const TempChartItem& item : SelectedItems)
				{
					for (GenericMember member = {}; member < GenericMember::Count; IncrementEnum(member))
					{
						if ((commonAvailableMemberFlags & EnumToFlag(member)) && item.MemberValues[member] != sharedValues[member])
							commonEqualMemberFlags &= ~EnumToFlag(member);

						const auto& v = item.MemberValues[member];
						auto& min = mixedValuesMin[member];
						auto& max = mixedValuesMax[member];
						switch (member)
						{
						case GenericMember::B8_IsSelected:
						case GenericMember::B8_BarLineVisible:
						case GenericMember::I32_BalloonPopCount:
						case GenericMember::Beat_Start:
						case GenericMember::Beat_Duration:
						case GenericMember::Time_Offset:
						case GenericMember::F32_JPOSScrollDuration:
						case GenericMember::Time_AppearanceOffset:
						case GenericMember::Time_MovementOffset:
						case GenericMember::B8_SuddenHideRoll:
						{
							ApplySingleGenericMember(member,
								[&](auto&& typedV, auto&& typedMin, auto&& typedMax)
								{
									if constexpr (!expect_type_v<decltype(typedV), b8, i16, i32, f32, Beat, Time>) {
										return false;
									} else {
										typedMin = Min(typedMin, typedV);
										typedMax = Max(typedMax, typedV);
										return true;
									}
								}, false, false,
								v, min, max);
						} break;
						case GenericMember::F32_ScrollSpeed:
						case GenericMember::CPX_HiSpeed:
						case GenericMember::F32_JPOSScroll:
						{
							min.CPX.SetRealPart(Min(min.CPX.GetRealPart(), v.CPX.GetRealPart()));
							min.CPX.SetImaginaryPart(Min(min.CPX.GetImaginaryPart(), v.CPX.GetImaginaryPart()));
							max.CPX.SetRealPart(Max(max.CPX.GetRealPart(), v.CPX.GetRealPart()));
							max.CPX.SetImaginaryPart(Max(max.CPX.GetImaginaryPart(), v.CPX.GetImaginaryPart()));
							if (member == GenericMember::F32_ScrollSpeed || member == GenericMember::CPX_HiSpeed) {
								auto [mixedTempoMin, mixedTempoMax, mixedTempoImagMin, mixedTempoImagMax] = (member == GenericMember::F32_ScrollSpeed) ?
									std::tie(mixedScrollTempoMax, mixedScrollTempoMax, mixedScrollTempoImagMax, mixedScrollTempoImagMax)
									: std::tie(mixedHiSpeedTempoMax, mixedHiSpeedTempoMax, mixedHiSpeedTempoImagMax, mixedHiSpeedTempoImagMax);
								Tempo vTempo = ScrollSpeedToTempo(v.CPX.GetRealPart(), item.BaseScrollTempo);
								mixedTempoMin.BPM = Min(mixedTempoMin.BPM, vTempo.BPM);
								mixedTempoMax.BPM = Max(mixedTempoMax.BPM, vTempo.BPM);
								Tempo vTempoImag = ScrollSpeedToTempo(v.CPX.GetImaginaryPart(), item.BaseScrollTempo);
								mixedTempoImagMin.BPM = Min(mixedTempoImagMin.BPM, vTempoImag.BPM);
								mixedTempoImagMax.BPM = Max(mixedTempoImagMax.BPM, vTempoImag.BPM);
							}
						} break;
						case GenericMember::NoteType_V:
						{
							min.NoteType = static_cast<NoteType>(Min(EnumToIndex(min.NoteType), EnumToIndex(v.NoteType)));
							max.NoteType = static_cast<NoteType>(Max(EnumToIndex(max.NoteType), EnumToIndex(v.NoteType)));

							isAnyRegularNoteSelected |= IsRegularNote(v.NoteType);
							isAnyDrumrollNoteSelected |= IsDrumrollNote(v.NoteType);
							isAnyBalloonNoteSelected |= IsBalloonNote(v.NoteType);
							areAllSelectedNotesSmall &= IsSmallNote(v.NoteType);
							areAllSelectedNotesBig &= IsBigNote(v.NoteType);
							areAllSelectedNotesHand &= IsHandNote(v.NoteType);
							perNoteTypeHasAtLeastOneSelected[EnumToIndex(v.NoteType)] = true;
						} break;
						case GenericMember::Tempo_V: { min.Tempo.BPM = Min(min.Tempo.BPM, v.Tempo.BPM); max.Tempo.BPM = Max(max.Tempo.BPM, v.Tempo.BPM); } break;
						case GenericMember::TimeSignature_V:
						{
							min.TimeSignature.Numerator = Min(min.TimeSignature.Numerator, v.TimeSignature.Numerator);
							max.TimeSignature.Numerator = Max(max.TimeSignature.Numerator, v.TimeSignature.Numerator);
							min.TimeSignature.Denominator = Min(min.TimeSignature.Denominator, v.TimeSignature.Denominator);
							max.TimeSignature.Denominator = Max(max.TimeSignature.Denominator, v.TimeSignature.Denominator);
							isAnyTimeSignatureInvalid |= !IsTimeSignatureSupported(v.TimeSignature);
						} break;
						case GenericMember::CStr_Lyric: { /* ... */ } break;
						case GenericMember::GameType_V:
						case GenericMember::I8_ScrollType: { /* ... */ } break;
						default: assert(false); break;
						}
					}
				}
			}

			for (size_t i = 0; i < course.Branches.size(); ++i)
				if (course.Branches[i].IsSelected) DrawBranchInspector(context, i);
			if (SelectedItems.empty())
			{
				if (course.HasSelectedBranches()) return;
				Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Large));
				Gui::PushItemFlag(ImGuiItemFlags_Disabled, true);
				Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_TextDisabled));
				Gui::PushStyleColor(ImGuiCol_Button, 0x00000000);
				Gui::Button(UI_WindowName("INFO_INSPECTOR_NOTHING_SELECTED"), { Gui::GetContentRegionAvail().x, Gui::GetFrameHeight() * 2.0f });
				Gui::PopStyleColor(2);
				Gui::PopItemFlag();
				Gui::PopFont();
			}
			else
			{
				if (Gui::Property::BeginTable(ImGuiTableFlags_BordersInner))
				{
					const cstr listTypeNames[] = { UI_Str("SELECTED_EVENTS_TEMPOS"), UI_Str("SELECTED_EVENTS_TIME_SIGNATURES"), UI_Str("EVENT_NOTES"), UI_Str("EVENT_NOTES"), UI_Str("EVENT_NOTES"), UI_Str("SELECTED_EVENTS_SCROLL_SPEEDS"), UI_Str("SELECTED_EVENTS_BAR_LINE_VISIBILITIES"), UI_Str("SELECTED_EVENTS_GO_GO_RANGES"), UI_Str("EVENT_LYRICS"), UI_Str("SELECTED_EVENTS_SCROLL_TYPES"), UI_Str("SELECTED_EVENTS_JPOS_SCROLLS"), UI_Str("SELECTED_EVENTS_SUDDEN"), UI_Str("SELECTED_EVENTS_HISPEED"), UI_Str("EVENT_GAME_TYPE"), };
					static_assert(ArrayCount(listTypeNames) == EnumCount<GenericList>);

					Gui::Property::Property([&]
					{
						std::string_view selectedListName = (commonListType < GenericList::Count) ? listTypeNames[EnumToIndex(commonListType)] : UI_Str("SELECTED_EVENTS_ITEMS");
						if (SelectedItems.size() == 1 && ASCII::EndsWith(selectedListName, 's'))
							selectedListName = selectedListName.substr(0, selectedListName.size() - sizeof('s'));

						Gui::AlignTextToFramePadding();
						Gui::Text("%s%.*s: %zu", UI_Str("INFO_INSPECTOR_SELECTED_ITEM"), FmtStrViewArgs(selectedListName), SelectedItems.size());
					});
					Gui::Property::Value([&]()
					{
						const TimeSpace displaySpace = *Settings.General.DisplayTimeInSongSpace ? TimeSpace::Song : TimeSpace::Chart;
						auto chartToDisplaySpace = [&](Time v) -> Time { return ConvertTimeSpace(v, TimeSpace::Chart, displaySpace, context.Chart); };

						// TODO: Also account for + Beat_Duration (?)
						Gui::AlignTextToFramePadding();
						if (SelectedItems.size() == 1)
							Gui::TextDisabled("%s",
								chartToDisplaySpace(context.BeatToTime(mixedValuesMin.BeatStart())).ToString().c_str());
						else
							Gui::TextDisabled("(%s ... %s)",
								chartToDisplaySpace(context.BeatToTime(mixedValuesMin.BeatStart())).ToString().c_str(),
								chartToDisplaySpace(context.BeatToTime(mixedValuesMax.BeatStart())).ToString().c_str());
					});

					if (commonListType >= GenericList::Count)
					{
						Gui::Property::PropertyTextValueFunc(UI_Str("ACT_SELECTION_REFINE"), [&]
						{
							for (GenericList list = {}; list < GenericList::Count; IncrementEnum(list))
							{
								if (perListSelectionCounts[EnumToIndex(list)] == 0)
									continue;

								char buttonName[64];
								sprintf_s(buttonName, "[ %s ]  x%zu", listTypeNames[EnumToIndex(list)], perListSelectionCounts[EnumToIndex(list)]);
								if (list == GenericList::Notes_Master) { strcat_s(buttonName, " (Master)"); }
								if (list == GenericList::Notes_Expert) { strcat_s(buttonName, " (Expert)"); }

								Gui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, { 0.0f, 0.0f });
								Gui::PushStyleColor(ImGuiCol_Button, Gui::GetColorU32(ImGuiCol_FrameBg));
								Gui::PushStyleColor(ImGuiCol_ButtonHovered, Gui::GetColorU32(ImGuiCol_FrameBgHovered));
								Gui::PushStyleColor(ImGuiCol_ButtonActive, Gui::GetColorU32(ImGuiCol_FrameBgActive));
								if (Gui::Button(buttonName, vec2(-1.0f, 0.0f)))
								{
									for (const auto& selectedItem : SelectedItems)
									{
										if (selectedItem.List != list)
											TrySet<GenericMember::B8_IsSelected>(course, selectedItem.List, selectedItem.Index, false);
									}
								}
								Gui::PopStyleColor(3);
								Gui::PopStyleVar(1);
							}
						});
					}

					b8 disableChangePropertiesCommandMerge = false;
					GenericMemberFlags outModifiedMembers = GenericMemberFlags_None;
					for (const GenericMember member : { GenericMember::NoteType_V, GenericMember::I32_BalloonPopCount, GenericMember::Time_Offset,
						GenericMember::Tempo_V, GenericMember::TimeSignature_V, GenericMember::F32_ScrollSpeed, GenericMember::B8_BarLineVisible,
						GenericMember::I8_ScrollType, GenericMember::CPX_HiSpeed, GenericMember::GameType_V,
						GenericMember::F32_JPOSScroll, GenericMember::F32_JPOSScrollDuration,
						GenericMember::Time_AppearanceOffset, GenericMember::Time_MovementOffset, GenericMember::B8_SuddenHideRoll,
						}) {
						if (!(commonAvailableMemberFlags & EnumToFlag(member)))
							continue;

						char labelBuffer[128];

						b8 valueWasChanged = false;
						switch (member)
						{
						case GenericMember::B8_BarLineVisible:
						{
							Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_PROP_BAR_LINE_VISIBLE"), [&]
							{
								enum class VisibilityType { Visible, Hidden, Count };
								const cstr visibilityTypeNames[] = { UI_Str("BAR_LINE_VISIBILITY_VISIBLE"), UI_Str("BAR_LINE_VISIBILITY_HIDDEN"), };
								auto v = !(commonEqualMemberFlags & EnumToFlag(member)) ? VisibilityType::Count : sharedValues.BarLineVisible() ? VisibilityType::Visible : VisibilityType::Hidden;

								Gui::PushItemWidth(-1.0f);
								if (Gui::ComboEnum("##BarLineVisible", &v, visibilityTypeNames, ImGuiComboFlags_None))
								{
									for (auto& selectedItem : SelectedItems)
									{
										auto& isVisible = selectedItem.MemberValues.BarLineVisible();
										isVisible = (v == VisibilityType::Visible) ? true : (v == VisibilityType::Hidden) ? false : isVisible;
									}
									valueWasChanged = true;
									disableChangePropertiesCommandMerge = true;
								}
							});
						} break;
						case GenericMember::I32_BalloonPopCount:
						{
							cstr label = UI_Str("EVENT_PROP_BALLOON_POP_COUNT");
							MultiEditWidgetParam widgetIn = {};
							widgetIn.DataType = ImGuiDataType_S32;
							widgetIn.Value.I32 = sharedValues.BalloonPopCount();
							widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
							widgetIn.MixedValuesMin.I32 = mixedValuesMin.BalloonPopCount();
							widgetIn.MixedValuesMax.I32 = mixedValuesMax.BalloonPopCount();
							widgetIn.EnableStepButtons = true;
							widgetIn.ButtonStep.I32 = 1;
							widgetIn.ButtonStepFast.I32 = 4;
							widgetIn.FormatString = "%d";
							widgetIn.EnableDragLabel = true;
							widgetIn.DragLabelSpeed = 0.05f;
							widgetIn.EnableClamp = true;
							widgetIn.ValueClampMin.I32 = MinBalloonCount;
							widgetIn.ValueClampMax.I32 = MaxBalloonCount;
							Gui::BeginDisabled(!isAnyBalloonNoteSelected);
							const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(label, widgetIn);
							Gui::EndDisabled();

							auto getV = [](const TempChartItem& item, ...) { return item.MemberValues.BalloonPopCount(); };
							auto setV = [](TempChartItem& item, auto v, ...) { if (IsBalloonNote(item.MemberValues.NoteType())) item.MemberValues.BalloonPopCount() = v; };
							if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getV, setV))
								valueWasChanged = true;
							sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), label);
							if (DrawInterpolationProperty(labelBuffer, widgetIn, SelectedItems, getV, setV))
								valueWasChanged = true;
						} break;
						case GenericMember::F32_JPOSScroll:
						{
							cstr labels[2] = { UI_Str("EVENT_PROP_JPOS_SCROLL_MOVE"), UI_Str("EVENT_PROP_VERTICAL_JPOS_SCROLL_MOVE") };
							MultiEditWidgetParam widgetIns[2] = {};
							std::function<f32(const TempChartItem&, i32)> getVs[2] = {};
							std::function<void(TempChartItem&, f32, i32)> setVs[2] = {};

							for (size_t i = 0; i < 2; i++)
							{
								auto& widgetIn = widgetIns[i];
								widgetIn.EnableStepButtons = true;
								if (i == 0)
								{
									getVs[i] = [](const TempChartItem& item, ...) { return item.MemberValues.JPOSScrollMove().GetRealPart(); };
									setVs[i] = [](TempChartItem& item, auto v, ...) { item.MemberValues.JPOSScrollMove().SetRealPart(v); };
									widgetIn.Value.F32 = sharedValues.JPOSScrollMove().GetRealPart();
									widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
									widgetIn.MixedValuesMin.F32 = mixedValuesMin.JPOSScrollMove().GetRealPart();
									widgetIn.MixedValuesMax.F32 = mixedValuesMax.JPOSScrollMove().GetRealPart();
									widgetIn.ButtonStep.F32 = 1.f;
									widgetIn.ButtonStepFast.F32 = 5.f;
									widgetIn.DragLabelSpeed = 0.5f;
									widgetIn.FormatString = "%gpx";
									widgetIn.EnableClamp = true;
									widgetIn.ValueClampMin.F32 = MinJPOSScrollMove;
									widgetIn.ValueClampMax.F32 = MaxJPOSScrollMove;
								}
								else {
									getVs[i] = [](const TempChartItem& item, ...) { return item.MemberValues.JPOSScrollMove().GetImaginaryPart(); };
									setVs[i] = [](TempChartItem& item, f32 v, ...) { item.MemberValues.JPOSScrollMove().SetImaginaryPart(v); };
									widgetIn.Value.F32 = sharedValues.JPOSScrollMove().GetImaginaryPart();
									widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
									widgetIn.MixedValuesMin.F32 = mixedValuesMin.JPOSScrollMove().GetImaginaryPart();
									widgetIn.MixedValuesMax.F32 = mixedValuesMax.JPOSScrollMove().GetImaginaryPart();
									widgetIn.ButtonStep.F32 = 1.f;
									widgetIn.ButtonStepFast.F32 = 5.f;
									widgetIn.DragLabelSpeed = 0.5f;
									widgetIn.FormatString = "%gipx";
									widgetIn.EnableClamp = true;
									widgetIn.ValueClampMin.F32 = MinJPOSScrollMove;
									widgetIn.ValueClampMax.F32 = MaxJPOSScrollMove;
								}

								const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(labels[i], widgetIn);
								if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getVs[i], setVs[i]))
									valueWasChanged = true;
							}
							for (size_t i = 0; i < 2; i++) {
								sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), labels[i]);
								if (DrawInterpolationProperty(labelBuffer, widgetIns[i], SelectedItems, getVs[i], setVs[i]))
									valueWasChanged = true;
							}
						} break;
						case GenericMember::F32_JPOSScrollDuration:
						{
							cstr label = UI_Str("EVENT_PROP_JPOS_SCROLL_DURATION");
							MultiEditWidgetParam widgetIn = {};
							widgetIn.EnableStepButtons = true;
							widgetIn.Value.F32 = sharedValues.JPOSScrollDuration();
							widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
							widgetIn.MixedValuesMin.F32 = mixedValuesMin.JPOSScrollDuration();
							widgetIn.MixedValuesMax.F32 = mixedValuesMax.JPOSScrollDuration();
							widgetIn.ButtonStep.F32 = 0.1f;
							widgetIn.ButtonStepFast.F32 = 0.5f;
							widgetIn.DragLabelSpeed = 0.005f;
							widgetIn.FormatString = "%gs";
							widgetIn.EnableClamp = true;
							widgetIn.ValueClampMin.F32 = MinJPOSScrollDuration;
							widgetIn.ValueClampMax.F32 = MaxJPOSScrollDuration;

							const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(label, widgetIn, getInsertButtonWidth(), GetRangeSelectToTimeTailButtonDrawer(context, timeline));
							auto getV = [](const TempChartItem& item, ...) { return item.MemberValues.JPOSScrollDuration(); };
							auto setV = [](TempChartItem& item, f32 v, ...) { item.MemberValues.JPOSScrollDuration() = v; };
							if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getV, setV))
								valueWasChanged = true;
							sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), label);
							if (DrawInterpolationProperty(labelBuffer, widgetIn, SelectedItems, getV, setV))
								valueWasChanged = true;
						} break;
						case GenericMember::Time_AppearanceOffset:
						case GenericMember::Time_MovementOffset:
						{
							cstr label = (member == GenericMember::Time_AppearanceOffset) ? UI_Str("EVENT_PROP_SUDDEN_APPEARANCE_OFFSET") : UI_Str("EVENT_PROP_SUDDEN_MOVEMENT_OFFSET");
							MultiEditWidgetParam widgetIn = {};
							widgetIn.EnableStepButtons = true;
							widgetIn.DataType = ImGuiDataType_Double;
							widgetIn.Value.F64 = GetOrEmpty<Time>(member, sharedValues).Seconds;
							widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
							widgetIn.MixedValuesMin.F64 = GetOrEmpty<Time>(member, mixedValuesMin).Seconds;
							widgetIn.MixedValuesMax.F64 = GetOrEmpty<Time>(member, mixedValuesMax).Seconds;
							widgetIn.ButtonStep.F64 = 0.1;
							widgetIn.ButtonStepFast.F64 = 0.5;
							widgetIn.DragLabelSpeed = 0.005;
							widgetIn.FormatString = "%gs";
							widgetIn.EnableClamp = false;

							const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(label, widgetIn, getInsertButtonWidth(), GetRangeSelectToTimeTailButtonDrawer(context, timeline));
							auto getV = [&](const TempChartItem& item, ...) { return GetOrEmpty<Time>(member, item.MemberValues).Seconds; };
							auto setV = [&](TempChartItem& item, f64 v, ...) { TrySet(item.MemberValues, member, Time::FromSec(v)); };
							if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getV, setV))
								valueWasChanged = true;
							sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), label);
							if (DrawInterpolationProperty(labelBuffer, widgetIn, SelectedItems, getV, setV))
								valueWasChanged = true;
						} break;
						case GenericMember::B8_SuddenHideRoll:
						{
							Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_PROP_SUDDEN_HIDE_ROLL"), [&]
							{
								auto v = sharedValues.SuddenHideRoll();

								Gui::PushItemFlag(ImGuiItemFlags_MixedValue, !(commonEqualMemberFlags& EnumToFlag(member)));
								Gui::PushItemWidth(-1.0f);
								if (Gui::Checkbox("##SuddenHideRoll", &v)) {
									for (auto& selectedItem : SelectedItems)
										selectedItem.MemberValues.SuddenHideRoll() = v;
									valueWasChanged = true;
									disableChangePropertiesCommandMerge = true;
								}
								Gui::PopItemFlag();
								Gui::SetItemTooltip(UI_Str("EVENT_PROP_SUDDEN_HIDE_ROLL_TOOLTIPS"));
							});
						} break;
						case GenericMember::F32_ScrollSpeed:
						case GenericMember::CPX_HiSpeed:
						{
							static EScrollUnit unit = EScrollUnit::Scroll;
							size_t i_unit = EnumToIndex(unit);

							const auto [sharedTempo, mixedTempoMin, mixedTempoMax, sharedTempoImag, mixedTempoImagMin, mixedTempoImagMax] = (member == GenericMember::F32_ScrollSpeed) ?
								std::tie(sharedScrollTempo, mixedScrollTempoMax, mixedScrollTempoMax, sharedScrollTempoImag, mixedScrollTempoImagMax, mixedScrollTempoImagMax)
								: std::tie(sharedHiSpeedTempo, mixedHiSpeedTempoMax, mixedHiSpeedTempoMax, sharedHiSpeedTempoImag, mixedHiSpeedTempoImagMax, mixedHiSpeedTempoImagMax);

							b8 areAllSpeedsTheSame = (commonEqualMemberFlags & EnumToFlag(member));
							b8 areAllTemposTheSame = (mixedTempoMin.BPM == mixedTempoMax.BPM);
							b8 areAllTemposImagTheSame = (mixedTempoImagMin.BPM == mixedTempoImagMax.BPM);
							cstr labels[2] = {
								(member == GenericMember::F32_ScrollSpeed) ? UI_Str("EVENT_SCROLL_SPEED") : UI_Str("EVENT_HISPEED"),
								(member == GenericMember::F32_ScrollSpeed) ? UI_Str("EVENT_PROP_VERTICAL_SCROLL_SPEED") : UI_Str("EVENT_PROP_VERTICAL_HISPEED"),
							};
							MultiEditWidgetParam widgetIns[2]  = {};
							std::function<f32(const TempChartItem&, i32)> getVs[2] = {};
							std::function<void(TempChartItem&, f32, i32)> setVs[2] = {};
							std::function<b8(const TempChartItem& item, f32 v, i32)> equalVss[2] = {};

							auto GetSpeed = (member == GenericMember::F32_ScrollSpeed) ?
								std::function{ [](const AllGenericMembersUnionArray& values) -> auto& { return values.ScrollSpeed(); } }
								: std::function{ [](const AllGenericMembersUnionArray& values) -> auto& { return values.HiSpeed(); } };
							auto GetSpeedMut = (member == GenericMember::F32_ScrollSpeed) ?
								std::function{ [](AllGenericMembersUnionArray& values) -> auto& { return values.ScrollSpeed(); } }
								: std::function{ [](AllGenericMembersUnionArray& values) -> auto& { return values.HiSpeed(); } };

							for (size_t i = 0; i < 2; i++)
							{
								auto& widgetIn = widgetIns[i];
								widgetIn.EnableStepButtons = true;
								if (i == 0)
								{
									getVs[i] = [&](const TempChartItem& item, ...) { return scrollUnitConvertTo[i_unit](GetSpeed(item.MemberValues).GetRealPart(), item.BaseScrollTempo); };
									setVs[i] = [&](TempChartItem& item, f32 v, ...) { GetSpeedMut(item.MemberValues).SetRealPart(scrollUnitConvertFrom[i_unit](v, item.BaseScrollTempo)); };
									equalVss[i] = [&](const TempChartItem& item, f32 v, i32) { return ApproxmiatelySame(GetSpeed(item.MemberValues).GetRealPart(), scrollUnitConvertFrom[i_unit](v, item.BaseScrollTempo)); };
									switch (unit) {
									default:
									case EScrollUnit::Scroll:
										widgetIn.Value.F32 = GetSpeed(sharedValues).GetRealPart();
										widgetIn.HasMixedValues = !areAllSpeedsTheSame;
										widgetIn.MixedValuesMin.F32 = GetSpeed(mixedValuesMin).GetRealPart();
										widgetIn.MixedValuesMax.F32 = GetSpeed(mixedValuesMax).GetRealPart();
										break;
									case EScrollUnit::BPM:
										widgetIn.Value.F32 = sharedTempo.BPM;
										widgetIn.HasMixedValues = !areAllTemposTheSame;
										widgetIn.MixedValuesMin.F32 = mixedTempoMin.BPM;
										widgetIn.MixedValuesMax.F32 = mixedTempoMax.BPM;
										break;
									}
									widgetIn.FormatString = std::array{"%gx", "%g BPM"}[i_unit];
								}
								else if (i == 1)
								{
									getVs[i] = [&](const TempChartItem& item, ...) { return scrollUnitConvertTo[i_unit](GetSpeed(item.MemberValues).GetImaginaryPart(), item.BaseScrollTempo); };
									setVs[i] = [&](TempChartItem& item, f32 v, ...) { GetSpeedMut(item.MemberValues).SetImaginaryPart(scrollUnitConvertFrom[i_unit](v, item.BaseScrollTempo)); };
									equalVss[i] = [&](const TempChartItem& item, f32 v, i32) { return ApproxmiatelySame(GetSpeed(item.MemberValues).GetImaginaryPart(), scrollUnitConvertFrom[i_unit](v, item.BaseScrollTempo)); };
									switch (unit) {
									default:
									case EScrollUnit::Scroll:
										widgetIn.Value.F32 = GetSpeed(sharedValues).GetImaginaryPart();
										widgetIn.HasMixedValues = !areAllSpeedsTheSame;
										widgetIn.MixedValuesMin.F32 = GetSpeed(mixedValuesMin).GetImaginaryPart();
										widgetIn.MixedValuesMax.F32 = GetSpeed(mixedValuesMax).GetImaginaryPart();
										break;
									case EScrollUnit::BPM:
										widgetIn.Value.F32 = sharedTempoImag.BPM;
										widgetIn.HasMixedValues = !areAllTemposImagTheSame;
										widgetIn.MixedValuesMin.F32 = mixedTempoImagMin.BPM;
										widgetIn.MixedValuesMax.F32 = mixedTempoImagMax.BPM;
										break;
									}
									widgetIn.FormatString = std::array{ "%gix", "%gi BPM" }[i_unit];
								}
								widgetIn.ButtonStep.F32 = scrollUnitStep[i_unit];
								widgetIn.ButtonStepFast.F32 = scrollUnitStepFast[i_unit];
								widgetIn.DragLabelSpeed = scrollUnitDragSpeed[i_unit];
								widgetIn.EnableClamp = true;
								widgetIn.ValueClampMin.F32 = scrollUnitMin[i_unit];
								widgetIn.ValueClampMax.F32 = scrollUnitMax[i_unit];

								const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(labels[i], widgetIn);
								if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getVs[i], setVs[i]))
									valueWasChanged = true;
							}

							for (size_t i = 0; i < 2; i++) {
								sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), labels[i]);
								if (DrawInterpolationProperty(labelBuffer, widgetIns[i], SelectedItems, getVs[i], setVs[i], equalVss[i]))
									valueWasChanged = true;
							}

							cstr labelUnit = (member == GenericMember::F32_ScrollSpeed) ? UI_Str("EVENT_SCROLL_SPEED_UNIT") : UI_Str("EVENT_HISPEED_UNIT");
							Gui::Property::PropertyTextValueFunc(labelUnit, [&]
							{
								Gui::SetNextItemWidth(-1);
								Gui::ComboEnum("##HiSpeedUnit", &unit, scrollUnitNames); // shared unit
							});
						} break;
						case GenericMember::Time_Offset:
						{
							cstr label = UI_Str("EVENT_PROP_TIME_OFFSET");
							MultiEditWidgetParam widgetIn = {};
							widgetIn.EnableStepButtons = true;
							widgetIn.DataType = ImGuiDataType_Double;
							widgetIn.Value.F64 = sharedValues.TimeOffset().ToMS();
							widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
							widgetIn.MixedValuesMin.F64 = mixedValuesMin.TimeOffset().ToMS();
							widgetIn.MixedValuesMax.F64 = mixedValuesMax.TimeOffset().ToMS();
							widgetIn.ButtonStep.F64 = 1.0;
							widgetIn.ButtonStepFast.F64 = 5.0;
							widgetIn.EnableDragLabel = true;
							widgetIn.DragLabelSpeed = 1.0f;
							widgetIn.FormatString = "%g ms";
							widgetIn.EnableClamp = true;
							widgetIn.ValueClampMin.F64 = MinNoteTimeOffset.ToMS();
							widgetIn.ValueClampMax.F64 = MaxNoteTimeOffset.ToMS();
							const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(label, widgetIn, getInsertButtonWidth(), [&](Gui::InputScalarWithButtonsResult* result, auto type, MultiEditDataUnion* v)
							{
								Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
								Gui::BeginDisabled(!context.RangeSelection.IsActiveAndHasEnd());
								if (SpriteButton(UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() })) {
									v->F64 = context.GetRangeSelectionDuration().ToMS();
									result->ValueChanged = true;
								}
								Gui::EndDisabled();
							});

							auto getV = [](const TempChartItem& item, ...) { return item.MemberValues.TimeOffset().ToMS(); };
							auto setV = [](TempChartItem& item, f64 v, ...)
							{
								item.MemberValues.TimeOffset() = Time::FromMS(v);
								if (ApproxmiatelySame(item.MemberValues.TimeOffset().Seconds, 0.0))
									item.MemberValues.TimeOffset() = Time::Zero();
							};
							if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getV, setV))
								valueWasChanged = true;
							sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), label);
							if (DrawInterpolationProperty(labelBuffer, widgetIn, SelectedItems, getV, setV))
								valueWasChanged = true;
						} break;
						case GenericMember::NoteType_V:
						{
							Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_PROP_NOTE_TYPE"), [&]
							{
								std::string previewValue;
								for (NoteType i = {}; i < NoteType::Count; IncrementEnum(i))
								{
									if (!perNoteTypeHasAtLeastOneSelected[EnumToIndex(i)]) continue;
									if (!previewValue.empty()) previewValue += ", ";
									previewValue += NoteTypeLabel(i);
								}

								Gui::SetNextItemWidth(-1.0f);
								Gui::PushStyleColor(ImGuiCol_Text, Gui::GetColorU32(ImGuiCol_Text, (commonEqualMemberFlags & EnumToFlag(member)) ? 1.0f : 0.6f));
								const b8 beginCombo = Gui::BeginCombo("##NoteType", previewValue.c_str(), ImGuiComboFlags_None);
								Gui::PopStyleColor();
								if (!beginCombo && Gui::BeginItemTooltip())
								{
									Gui::TextDisabled("Taiko / Bongo");
									for (NoteType i = {}; i < NoteType::Count; IncrementEnum(i))
										if (perNoteTypeHasAtLeastOneSelected[EnumToIndex(i)])
											Gui::TextUnformatted(NoteTypeLabel(i));
									Gui::EndTooltip();
								}
								if (beginCombo)
								{
									Gui::TextDisabled("Taiko / Bongo");
									Gui::Separator();
									for (NoteType i = {}; i < NoteType::Count; IncrementEnum(i))
									{
										const b8 isSelected = perNoteTypeHasAtLeastOneSelected[EnumToIndex(i)];

										b8 isEnabled = false;
										isEnabled |= IsRegularNote(i) && isAnyRegularNoteSelected;
										isEnabled |= IsDrumrollNote(i) && isAnyDrumrollNoteSelected;
										isEnabled |= IsBalloonNote(i) && isAnyBalloonNoteSelected;

										if (Gui::Selectable(NoteTypeLabel(i).c_str(), isSelected, !isEnabled ? ImGuiSelectableFlags_Disabled : ImGuiSelectableFlags_None))
										{
											for (auto& selectedItem : SelectedItems)
											{
												// NOTE: Don't allow changing long notes and balloons for now at that would also require updating BeatDuration / BalloonPopCount
												auto& inOutNoteType = selectedItem.MemberValues.NoteType();
												if (IsLongNote(i) == IsLongNote(inOutNoteType) && IsBalloonNote(i) == IsBalloonNote(inOutNoteType))
													inOutNoteType = i;
											}
											valueWasChanged = true;
											disableChangePropertiesCommandMerge = true;
										}

										if (isSelected)
											Gui::SetItemDefaultFocus();
									}
									Gui::EndCombo();
								}
							});

							// All Bongo hits have the same size.
							bool hasBongo = false;
							for (const auto& item : SelectedItems)
								if (course.GameTypeAt(item.MemberValues.BeatStart()) == TJA::GameType::Konga) { hasBongo = true; break; }
							if (hasBongo) break;
							Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_PROP_NOTE_TYPE_SIZE"), [&]
							{
								enum class NoteSizeType { Small, Big, Hand, Count };
								const cstr noteSizeTypeNames[] = { UI_Str("NOTE_TYPE_SIZE_SMALL"), UI_Str("NOTE_TYPE_SIZE_BIG"), UI_Str("NOTE_TYPE_SIZE_HAND"), };
								auto v = !(areAllSelectedNotesSmall || areAllSelectedNotesBig || areAllSelectedNotesHand) ? NoteSizeType::Count
									: IsHandNote(sharedValues.NoteType()) ? NoteSizeType::Hand
									: IsBigNote(sharedValues.NoteType()) ? NoteSizeType::Big
									: NoteSizeType::Small;

								Gui::PushItemWidth(-1.0f);
								if (Gui::ComboEnum("##NoteTypeIsBig", &v, noteSizeTypeNames, ImGuiComboFlags_None))
								{
									for (auto& selectedItem : SelectedItems)
									{
										auto& inOutNoteType = selectedItem.MemberValues.NoteType();
										inOutNoteType = (v == NoteSizeType::Hand) ? ToHandNote(inOutNoteType)
											: (v == NoteSizeType::Big) ? ToBigNote(inOutNoteType)
											: (v == NoteSizeType::Small) ? ToSmallNote(inOutNoteType)
											: inOutNoteType;
									}
									valueWasChanged = true;
									disableChangePropertiesCommandMerge = true;
								}
							});
						} break;
						case GenericMember::Tempo_V:
						{
							// TODO: X0.5/x2.0 buttons (?)
							cstr label = UI_Str("EVENT_TEMPO");
							MultiEditWidgetParam widgetIn = {};
							widgetIn.Value.F32 = sharedValues.Tempo().BPM;
							widgetIn.HasMixedValues = !(commonEqualMemberFlags & EnumToFlag(member));
							widgetIn.MixedValuesMin.F32 = mixedValuesMin.Tempo().BPM;
							widgetIn.MixedValuesMax.F32 = mixedValuesMax.Tempo().BPM;
							widgetIn.EnableStepButtons = true;
							widgetIn.ButtonStep.F32 = 1.0f;
							widgetIn.ButtonStepFast.F32 = 10.0f;
							widgetIn.DragLabelSpeed = 1.0f;
							widgetIn.FormatString = "%g BPM";
							widgetIn.EnableClamp = true;
							widgetIn.ValueClampMin.F32 = MinBPM;
							widgetIn.ValueClampMax.F32 = MaxBPM;
							const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(label, widgetIn);
							auto getV = [](const TempChartItem& item, ...) { return item.MemberValues.Tempo().BPM; };
							auto setV = [](TempChartItem& item, f32 v, ...) { item.MemberValues.Tempo().BPM = v; };
							if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getV, setV))
								valueWasChanged = true;
							sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), label);
							if (DrawInterpolationProperty(labelBuffer, widgetIn, SelectedItems, getV, setV))
								valueWasChanged = true;
						} break;
						case GenericMember::TimeSignature_V:
						{
							static constexpr i32 components = 2;
							cstr label = UI_Str("EVENT_TIME_SIGNATURE");
							cstr label_components[2] = { UI_Str("EVENT_TIME_SIGNATURE_UPPER"), UI_Str("EVENT_TIME_SIGNATURE_LOWER") };
							MultiEditWidgetParam widgetIn = {};
							widgetIn.DataType = ImGuiDataType_S32;
							widgetIn.Components = components;
							widgetIn.EnableClamp = true;
							widgetIn.EnableStepButtons = true;
							widgetIn.UseSpinButtonsInstead = true;
							for (i32 c = 0; c < components; c++)
							{
								widgetIn.Value.I32_V[c] = sharedValues.TimeSignature()[c];
								widgetIn.HasMixedValues |= (static_cast<u32>(mixedValuesMin.TimeSignature()[c] != mixedValuesMax.TimeSignature()[c]) << c);
								widgetIn.MixedValuesMin.I32_V[c] = mixedValuesMin.TimeSignature()[c];
								widgetIn.MixedValuesMax.I32_V[c] = mixedValuesMax.TimeSignature()[c];
								widgetIn.ValueClampMin.I32_V[c] = MinTimeSignatureValue;
								widgetIn.ValueClampMax.I32_V[c] = MaxTimeSignatureValue;
								widgetIn.ButtonStep.I32_V[c] = 1;
								widgetIn.ButtonStepFast.I32_V[c] = 4;
							}
							widgetIn.EnableDragLabel = false;
							widgetIn.FormatString = "%d";
							widgetIn.TextColorOverride = isAnyTimeSignatureInvalid ? &InputTextWarningTextColor : nullptr;
							const MultiEditWidgetResult widgetOut = GuiPropertyMultiSelectionEditWidget(label, widgetIn, getInsertButtonWidth(), [&](Gui::InputScalarWithButtonsResult* result, auto type, MultiEditDataUnion* v)
							{
								Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
								Gui::BeginDisabled(!context.RangeSelection.IsActiveAndHasEnd());
								if (SpriteButton(UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() })) {
									auto timeSig = SignatureFromDuration(context.RangeSelection.GetDuration()).GetSimplified(4);
									v->I32_V[0] = timeSig.Numerator;
									v->I32_V[1] = timeSig.Denominator;
									result->ValueChanged = (1 << components) - 1;
								}
								Gui::EndDisabled();
							});
							auto getV = [](const TempChartItem& item, i32 c) { return item.MemberValues.TimeSignature()[c]; };
							auto setV = [](TempChartItem& item, i32 v, i32 c) { if (v != 0) item.MemberValues.TimeSignature()[c] = v; };
							if (SetPropertyMultiSelection(SelectedItems, widgetIn, widgetOut, getV, setV))
								valueWasChanged = true;
							for (i32 c = 0; c < components; c++) {
								sprintf_s(labelBuffer, UI_Str("EVENT_PROP_INTERPOLATE_%s"), label_components[c]);
								if (DrawInterpolationProperty(labelBuffer, widgetIn, SelectedItems, getV, setV, c))
									valueWasChanged = true;
							}
						} break;
						case GenericMember::GameType_V:
						{
							Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_GAME_TYPE"), [&]
							{
								const cstr names[] = { "Taiko", "Bongo" };
								auto type = (commonEqualMemberFlags & EnumToFlag(member)) ? sharedValues.GameType() : TJA::GameType::Count;
								Gui::SetNextItemWidth(-1.0f);
								if (Gui::ComboEnum("##GameType", &type, names))
								{
									for (auto& item : SelectedItems)
										item.MemberValues.GameType() = type;
									valueWasChanged = disableChangePropertiesCommandMerge = true;
								}
							});
						} break;
						case GenericMember::I8_ScrollType:
						{
							Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_SCROLL_TYPE"), [&]
								{
									enum class ScrollMethods { NMSCROLL, HBSCROLL, BMSCROLL, Count };
									const cstr scrollTypeNames[] = { UI_Str("SCROLL_TYPE_NMSCROLL"), UI_Str("SCROLL_TYPE_HBSCROLL"), UI_Str("SCROLL_TYPE_BMSCROLL"), };
									const i16 selectedType = sharedValues.ScrollType();

									auto v = !(commonEqualMemberFlags & EnumToFlag(member))
										? ScrollMethods::Count
										: static_cast<ScrollMethods>(selectedType);

									Gui::PushItemWidth(-1.0f);
									if (Gui::ComboEnum("##ScrollType", &v, scrollTypeNames, ImGuiComboFlags_None))
									{
										for (auto& selectedItem : SelectedItems)
										{
											auto& scrollType = selectedItem.MemberValues.ScrollType();
											scrollType = static_cast<i16>(v);
										}
										valueWasChanged = true;
										disableChangePropertiesCommandMerge = true;
									}
								});
						} break;
						default: { assert(false); } break;
						}

						if (valueWasChanged)
							outModifiedMembers |= EnumToFlag(member);
					}

					if (outModifiedMembers != GenericMemberFlags_None)
					{
						std::vector<Commands::ChangeMultipleGenericProperties::Data> propertiesToChange;
						propertiesToChange.reserve(SelectedItems.size());

						for (const TempChartItem& selectedItem : SelectedItems)
						{
							for (GenericMember member = {}; member < GenericMember::Count; IncrementEnum(member))
							{
								if (outModifiedMembers & EnumToFlag(member))
								{
									auto& out = propertiesToChange.emplace_back();
									out.Index = selectedItem.Index;
									out.List = selectedItem.List;
									out.Member = member;
									out.NewValue = selectedItem.MemberValues[member];
								}
							}
						}

						if (disableChangePropertiesCommandMerge)
							context.Undo.DisallowMergeForLastCommand();
						context.Undo.Execute<Commands::ChangeMultipleGenericProperties>(&course, std::move(propertiesToChange));
					}

					Gui::Property::EndTable();
				}
			}
		}
	}


	// ImGui #3565
	static f32 TableFullRowBegin()
	{
		ImGuiTable* table = Gui::GetCurrentTable();
		Gui::TableSetColumnIndex((table->LeftMostEnabledColumn >= 0) ? table->LeftMostEnabledColumn : 0);
		ImRect* workRect = &Gui::GetCurrentWindow()->WorkRect;
		f32 restore_x = workRect->Max.x;
		ImRect bgClipRect = table->BgClipRect;
		Gui::PushClipRect(bgClipRect.Min, bgClipRect.Max, false);
		workRect->Max.x = bgClipRect.Max.x;
		return restore_x;
	}

	static void TableFullRowEnd(f32 restore_x)
	{
		Gui::GetCurrentWindow()->WorkRect.Max.x = restore_x;
		Gui::PopClipRect();
	}

	template <typename FCharFilter, typename FKeyFilter>
	static void PropertyMapCollapsingHeader(ChartContext& context, const char* label, std::map<std::string, std::string>& properties,
		const char* labelAdd, std::string* pNewKey, FCharFilter&& charFilter, FKeyFilter&& keyFilter, const std::string& newDefault)
	{
		ImDrawList* drawList = Gui::GetWindowDrawList();
		ImGuiTable* table = Gui::GetCurrentTable();
		Gui::TableNextRow();
		f32 restoreX = TableFullRowBegin();

		drawList->ChannelsSplit(2);
		drawList->ChannelsSetCurrent(1);
		b8 isOpen = Gui::CollapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen);
		vec2 tl = Gui::GetItemRectMin();
		if (isOpen) {
			if (Gui::Property::BeginTable(ImGuiTableFlags_BordersInner)) {
				const std::string* localeToRemove = nullptr;
				for (auto&& [key, val] : properties) {
					if (&properties == &context.Chart.OtherMetadata && key == "COMPAT") continue;
					Gui::Property::PropertyTextValueFunc(key, [&]
					{
						Gui::SetNextItemWidth(getInsertButtonWidth());
						if (Gui::InputTextWithHint(("##" + key).c_str(), "n/a", &val))
							context.Undo.NotifyChangesWereMade();
						Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
						if (Gui::Button(("-##" + key).c_str(), {Gui::GetFrameHeight(), Gui::GetFrameHeight()}))
							localeToRemove = &key;
						Gui::SetItemTooltip(UI_Str("ACT_EVENT_REMOVE"));
					});
				}
				if (localeToRemove != nullptr) {
					properties.erase(*localeToRemove);
					context.Undo.NotifyChangesWereMade();
				}
				// add new entry
				Gui::Property::PropertyTextValueFunc(labelAdd, [&]
				{
					b8* pIsValid = Gui::GetStateStorage()->GetBoolRef(reinterpret_cast<ImGuiID>(pNewKey), keyFilter(newDefault));

					Gui::SetNextItemWidth(getInsertButtonWidth());
					Gui::PushStyleColor(ImGuiCol_Text, *pIsValid ? Gui::GetColorU32(ImGuiCol_Text) : InputTextWarningTextColor);
					b8 shouldAdd = Gui::InputTextWithHint("##new", newDefault.c_str(), pNewKey, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCharFilter, charFilter);
					if (Gui::IsItemEdited())
						*pIsValid = keyFilter(!pNewKey->empty() ? *pNewKey : newDefault);
					Gui::PopStyleColor();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!*pIsValid);
					if ((Gui::Button("+", { Gui::GetFrameHeight(), Gui::GetFrameHeight() }) || shouldAdd) && *pIsValid) {
						if (!pNewKey->empty()) {
							properties.try_emplace(std::move(*pNewKey), "");
							*pNewKey = "";
						}
						else if (!newDefault.empty())
							properties.try_emplace(newDefault, "");
						context.Undo.NotifyChangesWereMade();
					}
					Gui::SetItemTooltip(UI_Str("ACT_EVENT_ADD"));
					Gui::EndDisabled();
				});
				Gui::EndTable();
			}
		}
		drawList->ChannelsSetCurrent(0);
		// unclip, clip to window, and then draw background and border
		ImGuiStyle style = Gui::GetStyle();
		vec2 marginSize = style.CellPadding;
		f32 borderSize = style.ChildBorderSize;
		ImGuiWindow* window = Gui::GetCurrentWindow();
		drawList->PushClipRect(window->OuterRectClipped.Min, window->OuterRectClipped.Max, false);
		drawList->AddRectFilled(vec2{ tl.x, tl.y - marginSize.y }, vec2(Gui::GetItemRectMax()) + marginSize, Gui::GetColorU32(ImGuiCol_Separator, 0.1), ImDrawFlags_None, borderSize);
		drawList->AddRect(vec2{ tl.x, tl.y - marginSize.y }, vec2(Gui::GetItemRectMax()) + marginSize, Gui::GetColorU32(ImGuiCol_Separator), ImDrawFlags_None, borderSize);
		drawList->PopClipRect();
		TableFullRowEnd(restoreX);
		drawList->ChannelsMerge();
	}

	static void LocalizedPropertyCollapsingHeader(ChartContext& context, const char* label, std::map<std::string, std::string>& propertyLocalized, std::string* pNewLocale)
	{
		static constexpr auto charFilter = [](ImGuiInputTextCallbackData* data) -> int
		{
			data->EventChar = ASCII::IETFLangTagToTJALangTag(data->EventChar);
			return 0;
		};
		static constexpr auto keyFilter = [](std::string_view in) { return std::regex_match(std::begin(in), std::end(in), ASCII::PatIETFLangTagForTJA); };
		PropertyMapCollapsingHeader(context, label, propertyLocalized, UI_Str("ACT_ADD_NEW_LOCALE"), pNewLocale, charFilter, keyFilter, SelectedGuiLanguageTJA);
	}

	static void OtherMetadataCollapsingHeader(ChartContext& context, const char* label, std::map<std::string, std::string>& otherMetadata, std::string* pNewMetadataKey)
	{
		static constexpr auto charFilter = [](ImGuiInputTextCallbackData* data) -> int
		{
			data->EventChar = ASCII::IETFLangTagToTJALangTag(data->EventChar); // TJA-ize
			return 0;
		};
		static constexpr auto keyFilter = [](std::string_view in) { return !in.empty() && !ASCII::MatchesInsensitive(in, "COMPAT") && TJA::IsUnknownKeyColonValue(in); };
		PropertyMapCollapsingHeader(context, label, otherMetadata, UI_Str("ACT_ADD_NEW_METADATA"), pNewMetadataKey, charFilter, keyFilter, "");
	}

	namespace Commands
	{
		struct ChangeChartCompat : Undo::Command
		{
			ChartContext& Context;
			std::optional<std::string> Header;

			ChangeChartCompat(ChartContext& context, TjaCompat mode) : Context(context), Header(TjaCompatNames[EnumToIndex(mode)]) {}
			void Swap()
			{
				// Keep an absent header distinct from an explicit COMPAT:OOS on undo.
				auto& chart = Context.Chart;
				auto previous = chart.OtherMetadata.extract("COMPAT");
				if (Header) chart.OtherMetadata.emplace("COMPAT", *Header);
				Header = previous.empty() ? std::nullopt : std::optional<std::string>(std::move(previous.mapped()));
				const auto mode = ChartCompat(chart.OtherMetadata);
				for (auto& course : chart.Courses) course->Compat = mode;
				if (!Context.GetIsPlayback()) Context.SetCursorBeat(Context.GetCursorBeat());
			}
			void Undo() override { Swap(); }
			void Redo() override { Swap(); }
			Undo::MergeResult TryMerge(Undo::Command&) override { return Undo::MergeResult::Failed; }
			Undo::CommandInfo GetInfo() const override { return { "Change chart compatibility" }; }
		};
	}

	void ChartPropertiesWindow::DrawGui(ChartContext& context, const ChartPropertiesWindowIn& in, ChartPropertiesWindowOut& out)
	{
		Gui::UpdateSmoothScrollWindow();

		assert(context.ChartSelectedCourse != nullptr);
		auto& chart = context.Chart;
		auto& course = *context.ChartSelectedCourse;

		if (Gui::CollapsingHeader(UI_Str("DETAILS_CHART_PROPERTIES_CHART"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (Gui::Property::BeginTable(ImGuiTableFlags_BordersInner))
			{

				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_TITLE"), [&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (Gui::InputTextWithHint("##ChartTitle", "n/a", &chart.ChartTitle))
						context.Undo.NotifyChangesWereMade();
				});
				static std::string newTitleLocale = "";
				LocalizedPropertyCollapsingHeader(context, UI_Str("DETAILS_CHART_PROP_TITLE_LOCALIZED"), chart.ChartTitleLocalized, &newTitleLocale);
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_SUBTITLE"), [&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (Gui::InputTextWithHint("##ChartSubtitle", "n/a", &chart.ChartSubtitle))
						context.Undo.NotifyChangesWereMade();
				});
				static std::string newSubtitleLocale = "";
				LocalizedPropertyCollapsingHeader(context, UI_Str("DETAILS_CHART_PROP_SUBTITLE_LOCALIZED"), chart.ChartSubtitleLocalized, &newSubtitleLocale);
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_CREATOR"), [&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (Gui::InputTextWithHint("##ChartCreator", "n/a", &chart.ChartCreator))
						context.Undo.NotifyChangesWereMade();
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_COMPAT"), [&]
				{
					static constexpr cstr compatLabels[] = { "OOS (Default)", "TJAP3", "Jiro1", "Jiro2", "TMG" };
					auto mode = course.Compat;
					Gui::SetNextItemWidth(-1.0f);
					if (Gui::ComboEnum("##Compat", &mode, compatLabels) && mode != course.Compat)
						context.Undo.Execute<Commands::ChangeChartCompat>(context, mode);
					Gui::SetItemTooltip("Sets vertical #SCROLL direction and branch timing for all difficulties.");
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_SONG_FILE_NAME"), [&]
				{
					const b8 songIsLoading = in.IsSongAsyncLoading;
					cstr loadingText = SongLoadingTextAnimation.UpdateFrameAndGetText(songIsLoading, Gui::DeltaTime());
					SongFileNameInputBuffer = songIsLoading ? "" : chart.SongFileName;

					Gui::BeginDisabled(songIsLoading);
					const auto result = Gui::PathInputTextWithHintAndBrowserDialogButton("##SongFileName", "...##SongFileName",
						songIsLoading ? loadingText : "song.ogg", &SongFileNameInputBuffer, songIsLoading ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_EnterReturnsTrue);
					Gui::EndDisabled();

					if (result.InputTextEdited)
					{
						out.LoadNewSong = true;
						out.NewSongFilePath = SongFileNameInputBuffer;
					}
					else if (result.BrowseButtonClicked)
					{
						out.BrowseOpenSong = true;
					}
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_JACKET_FILE_NAME"), [&]
				{
					// Keep the edit buffer intact while typing so Escape can restore the original path.
					if (Gui::GetActiveID() != Gui::GetID("##JacketFileName"))
						JacketFileNameInputBuffer = chart.SongJacket;
					const auto result = Gui::PathInputTextWithHintAndBrowserDialogButton("##JacketFileName", "...##JacketFileName",
						"jacket.png", &JacketFileNameInputBuffer, ImGuiInputTextFlags_EnterReturnsTrue);

					if (result.BrowseButtonClicked)
					{
						out.BrowseOpenJacket = true;
					}
					else if ((result.InputTextEdited || result.InputTextDeactivatedAfterEdit) && JacketFileNameInputBuffer != chart.SongJacket)
					{
						out.LoadNewJacket = true;
						out.NewJacketFilePath = JacketFileNameInputBuffer;
					}

					cstr loadingText = JacketLoadingTextAnimation.UpdateFrameAndGetText(in.IsJacketAsyncLoading, Gui::DeltaTime());
					if (in.IsJacketAsyncLoading)
						Gui::TextDisabled("%s", loadingText);
					else if (context.JacketTexture.IsValid())
					{
						const vec2 size = context.JacketTexture.GetSizeF32();
						const f32 maxSide = Min(Gui::GetContentRegionAvail().x, Gui::GetFontSize() * 8.0f);
						Gui::AnimateExponential(&context.SongJacketFadeAnimationCurrent, 1.0f, *Settings.Animation.TimelineJacketFadeSpeed);
						if (maxSide > 0.0f && size.x > 0.0f && size.y > 0.0f)
							Gui::ImageWithBg(context.JacketTexture.GetTexID(), size * (maxSide / Max(size.x, size.y)),
								{ 0, 0 }, { 1, 1 }, {}, { 1, 1, 1, context.SongJacketFadeAnimationCurrent });
					}
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_SONG_VOLUME"), [&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (f32 v = ToPercent(chart.SongVolume); Gui::SliderFloat("##SongVolume", &v, ToPercent(MinVolume), ToPercent(MaxVolumeSoftLimit), "%.0f%%"))
					{
						chart.SongVolume = Clamp(FromPercent(v), MinVolume, MaxVolumeHardLimit);
						context.Undo.NotifyChangesWereMade();
					}
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("CHART_PROP_SOUND_EFFECT_VOLUME"), [&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (f32 v = ToPercent(chart.SoundEffectVolume); Gui::SliderFloat("##SoundEffectVolume", &v, ToPercent(MinVolume), ToPercent(MaxVolumeSoftLimit), "%.0f%%"))
					{
						chart.SoundEffectVolume = Clamp(FromPercent(v), MinVolume, MaxVolumeHardLimit);
						context.Undo.NotifyChangesWereMade();
					}
				});
				static std::string newChartMetadataKey = "";
				OtherMetadataCollapsingHeader(context, UI_Str("DETAILS_CHART_PROP_OTHER_METADATA"), chart.OtherMetadata, &newChartMetadataKey);
				Gui::Property::EndTable();
			}
		}

		if (FocusCoursePropertyHeaderNextFrame != EFocus::None)
			Gui::SetNextItemOpen(true);
		if (Gui::CollapsingHeader(UI_Str("DETAILS_CHART_PROPERTIES_COURSE"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			switch (FocusCoursePropertyHeaderNextFrame) {
			case EFocus::Focus:
				FocusCoursePropertyHeaderNextFrame = EFocus::Scroll;
				Gui::SetNavCursorVisible(true);
				Gui::FocusItem();
				break;
			case EFocus::Scroll:
				FocusCoursePropertyHeaderNextFrame = EFocus::None;
				Gui::SetScrollHereY(0);
				break;
			}

			if (Gui::Property::BeginTable(ImGuiTableFlags_BordersInner))
			{
				Gui::Property::PropertyTextValueFunc(UI_Str("COURSE_PROP_DIFFICULTY_TYPE"), [&]
				{
					cstr difficultyTypeNames[ArrayCount(DifficultyTypeNames)];
					for (size_t i = 0; i < ArrayCount(DifficultyTypeNames); i++)
						difficultyTypeNames[i] = UI_StrRuntime(DifficultyTypeNames[i]);

					Gui::SetNextItemWidth(-1.0f);
					if (Gui::ComboEnum("##DifficultyType", &course.Type, difficultyTypeNames))
						context.Undo.NotifyChangesWereMade();
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("COURSE_PROP_DIFFICULTY_LEVEL"), [&]
				{
					if (GuiDifficultyLevelWidget(course, DifficultySliderStarsFitOnScreenLastFrame, DifficultySliderStarsWasHoveredLastFrame))
						context.Undo.NotifyChangesWereMade();
				});
				Gui::Property::PropertyTextValueFunc(UI_Str("COURSE_PROP_PLAYER_SIDE_COUNT"), [&]
				{
					Gui::SetNextItemWidth(-1.0f);

					if (ivec2 v = { course.PlayerSide, course.Style };
						GuiInputFraction("##PlayerSideCount", &v, {}, 1, 5, nullptr)
						) {
						course.Style = std::max(v[1], 1);
						course.PlayerSide = std::clamp(v[0], 1, course.Style);
						context.Undo.NotifyChangesWereMade();
					}
				});

				// Tower
				if (course.Type == DifficultyType::Tower) {
					
					Gui::Property::PropertyTextValueFunc(UI_Str("COURSE_PROP_TOWER_LIFE"), [&]
						{
							Gui::SetNextItemWidth(-1.0f);
							if (Gui::SpinInt("##TowerLife", (i32*)(&course.Life), 1, 5))
								context.Undo.NotifyChangesWereMade();
					});
					
					Gui::Property::PropertyTextValueFunc(UI_Str("COURSE_PROP_TOWER_SIDE"), [&]
						{
							cstr sideNames[ArrayCount(TowerSideNames)];
							for (size_t i = 0; i < ArrayCount(TowerSideNames); i++)
								sideNames[i] = UI_StrRuntime(TowerSideNames[i]);

							Gui::SetNextItemWidth(-1.0f);
							if (Gui::ComboEnum("##TowerSide", &course.Side, sideNames))
								context.Undo.NotifyChangesWereMade();
					});
				}

#if 0 // TODO:
				Gui::Property::PropertyTextValueFunc("Score Init (TODO)", [&] { Gui::Text("%d", course.ScoreInit); });
				Gui::Property::PropertyTextValueFunc("Score Diff (TODO)", [&] { Gui::Text("%d", course.ScoreDiff); });
#endif
				Gui::Property::PropertyTextValueFunc(UI_Str("COURSE_PROP_CREATOR"), [&]
				{
					const cstr hint = (course.CourseCreator.empty() && !chart.ChartCreator.empty()) ? chart.ChartCreator.c_str() : "n/a";
					Gui::SetNextItemWidth(-1.0f);
					if (Gui::InputTextWithHint("##CourseCreator", hint, &course.CourseCreator))
						context.Undo.NotifyChangesWereMade();
				});

				static std::string newCourseMetadataKey = "";
				OtherMetadataCollapsingHeader(context, UI_Str("DETAILS_COURSE_PROP_OTHER_METADATA"), course.OtherMetadata, &newCourseMetadataKey);

				Gui::Property::EndTable();
			}
		}
	}

	template <typename TValue, typename... TLables>
	static b8 GuiEnumLikeButtons(cstr labelGroup, TValue* currentValue, TLables... labelNames)
	{
		b8 valueChanged = false;

		cstr labels[] = { labelNames... };

		Gui::PushID(labelGroup);
		Gui::SameLineMultiWidget(std::size(labels), [&](const Gui::MultiWidgetIt& i)
		{
			const f32 alphaFactor = (i.Index == static_cast<i32>(*currentValue)) ? 1.0f : 0.5f;
			Gui::PushStyleColor(ImGuiCol_Button, Gui::GetColorU32(ImGuiCol_Button, alphaFactor));
			Gui::PushStyleColor(ImGuiCol_ButtonHovered, Gui::GetColorU32(ImGuiCol_ButtonHovered, alphaFactor));
			Gui::PushStyleColor(ImGuiCol_ButtonActive, Gui::GetColorU32(ImGuiCol_ButtonActive, alphaFactor));
			if (Gui::Button(labels[i.Index], { Gui::CalcItemWidth(), 0.0f })) {
				*currentValue = static_cast<TValue>(i.Index);
				valueChanged = true;
			}
			Gui::PopStyleColor(3);
			return false;
		});
		Gui::PopID();
		return valueChanged;
	}

	void ChartTempoWindow::DrawGui(ChartContext& context, ChartTimeline& timeline)
	{
		Gui::UpdateSmoothScrollWindow();

		assert(context.ChartSelectedCourse != nullptr);
		auto& chart = context.Chart;
		auto& course = *context.ChartSelectedCourse;

		if (Gui::CollapsingHeader(UI_Str("DETAILS_EVENTS_SYNC"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (Gui::Property::BeginTable(ImGuiTableFlags_BordersInner))
			{
				static constexpr auto guiPropertyDragTimeAndSetCursorTimeButtonWidgets = [](ChartContext& context, const TimelineCamera& camera, cstr label, Time* inOutValue, TimeSpace storageSpace) -> b8
				{
					const TimeSpace displaySpace = *Settings.General.DisplayTimeInSongSpace ? TimeSpace::Song : TimeSpace::Chart;
					const Time min = ConvertTimeSpace(Time::Zero(), storageSpace, displaySpace, context.Chart), max = Time::FromSec(F64Max);

					b8 valueChanged = false;
					Gui::Property::Property([&]
					{
						Gui::SetNextItemWidth(-1.0f);
						Time v = ConvertTimeSpace(*inOutValue, storageSpace, displaySpace, context.Chart);
						if (GuiDragLabel(label, &v.Seconds, TimelineDragScalarSpeedAtZoomSec(camera), min.Seconds, max.Seconds))
						{
							*inOutValue = ConvertTimeSpace(v, displaySpace, storageSpace, context.Chart);
							valueChanged = true;
						}
					});
					Gui::Property::Value([&]
					{
						Gui::SetNextItemWidth(-1.0f);
						Gui::PushID(label);
						Time v = ConvertTimeSpace(*inOutValue, storageSpace, displaySpace, context.Chart);
						Gui::SameLineMultiWidget(2, [&](const Gui::MultiWidgetIt& i)
						{
							if (i.Index == 0 && DragTimestamp("##DragTime", &v, Time::FromSec(1), min, max,
								(*inOutValue <= Time::Zero()) ? "n/a" : nullptr, ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoRoundToFormat))
							{
								*inOutValue = ConvertTimeSpace(v, displaySpace, storageSpace, context.Chart);
								valueChanged = true;
							}
							else if (i.Index == 1 && Gui::Button(UI_WindowName("ACT_SYNC_SET_CURSOR"), { Gui::CalcItemWidth(), 0.0f }))
							{
								*inOutValue = ClampBot(ConvertTimeSpace(context.GetCursorTime(), TimeSpace::Chart, storageSpace, context.Chart), Time::Zero());
								context.Undo.DisallowMergeForLastCommand();
								valueChanged = true;
							}
							return false;
						});
						Gui::PopID();
					});
					return valueChanged;
				};

				if (Time v = chart.ChartDuration; guiPropertyDragTimeAndSetCursorTimeButtonWidgets(context, timeline.Camera, UI_Str("SYNC_CHART_DURATION"), &v, TimeSpace::Chart))
					context.Undo.Execute<Commands::ChangeChartDuration>(&chart, v);

				if (Time v = chart.SongDemoStartTime; guiPropertyDragTimeAndSetCursorTimeButtonWidgets(context, timeline.Camera, UI_Str("SYNC_SONG_DEMO_START"), &v, TimeSpace::Song))
					context.Undo.Execute<Commands::ChangeSongDemoStartTime>(&chart, v);

				Gui::Property::Property([&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (f64 v = chart.SongOffset.ToMS(); GuiDragLabel(UI_Str("SYNC_SONG_OFFSET"), &v, TimelineDragScalarSpeedAtZoomMS(timeline.Camera)))
						context.Undo.Execute<Commands::ChangeSongOffset>(&chart, Time::FromMS(v));
				});
				Gui::Property::Value([&]
				{
					Gui::SetNextItemWidth(-1.0f);
					if (f64 v = chart.SongOffset.ToMS(); Gui::SpinDouble("##SongOffset", &v, 1.0f, 10.0f, "%.2f ms", ImGuiSliderFlags_NoRoundToFormat))
						context.Undo.Execute<Commands::ChangeSongOffset>(&chart, Time::FromMS(v));
				});
				// TODO: Disable merge if made inactive this frame (?)
				// if (Gui::IsItemDeactivatedAfterEdit()) {}

				Gui::Property::EndTable();
			}
		}

		if (Gui::CollapsingHeader(UI_Str("DETAILS_CHART_EVENT_EVENTS"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (course.BranchAt(context.GetCursorBeat()))
			{
				Gui::Text("Editing the %s route", BranchNames[EnumToIndex(context.ChartSelectedBranch)]);
				Gui::SetItemTooltip("Edits affect this path. #SECTION and #JPOSSCROLL affect all paths.");
			}
			b8 isAnyItemOtherThanNotesSelected = false;
			b8 isAnyItemNotInListSelected[EnumCount<GenericList>] = {}; // all false
			ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it)
			{
				if (!IsNotesList(it.List)) isAnyItemOtherThanNotesSelected = true;
				for (GenericList list = {}; list != GenericList::Count; IncrementEnum(list)) {
					if (it.List != list) isAnyItemNotInListSelected[EnumToIndex(list)] = true;
				}
			});

			if (Gui::Property::BeginTable(ImGuiTableFlags_BordersInner))
			{
				// NOTE: This might seem like a strange design decision at first (hence it at least being optional)
				//		 but the widgets here can only be used for inserting / editing (single) changes directly underneath the cursor
				//		 which in case of an active selection (in the properties window) can become confusing
				//		 since there then are multiple edit widgets shown to the user with similar labels yet that differ in functionality.
				//		 To make it clear that selected items can only be edited via the properties window, these regular widgets here will therefore be disabled.
				b8 disableWidgetsBeacuseOfSelection = false;
				if (*Settings.General.DisableTempoWindowWidgetsIfHasSelection && isAnyItemOtherThanNotesSelected)
					disableWidgetsBeacuseOfSelection = true;

				const Beat cursorBeat = FloorBeatToGrid(context.GetCursorBeat(), GetGridBeatSnap(timeline.CurrentGridBarDivision));
				// NOTE: Specifically to prevent ugly "flashing" between add/remove labels during playback
				const b8 disallowRemoveButton = (cursorBeat < Beat::Zero()) || context.GetIsPlayback();
				const b8 disableEditingAtPlayCursor = disableWidgetsBeacuseOfSelection || (cursorBeat < Beat::Zero());

				using Kind = TJA::ParsedChartCommandType;
				const bool split = course.BranchAt(cursorBeat) != nullptr;
				const auto& lane = context.ActiveLane();
				auto local = [&](Kind kind, auto set)
				{
					if (!split) return false;
					TJA::ParsedChartCommand command { kind };
					set(command.Param);
					context.EditBranchCommand(cursorBeat, std::move(command), false);
					return true;
				};

				const TempoChange* tempoChangeAtCursor = lane.TempoMap.Tempo.TryFindLastAtBeat(cursorBeat);
				const Tempo tempoAtCursor = (tempoChangeAtCursor != nullptr) ? tempoChangeAtCursor->Tempo : FallbackEvent<TempoChange>.Tempo;
				auto insertOrUpdateCursorTempoChange = [&](Tempo newTempo)
				{
					if (local(Kind::ChangeTempo, [&](auto& p) { p.ChangeTempo.Value = newTempo; })) return;
					if (!course.TempoMap.Tempo.TryFindExactAtBeat(cursorBeat))
						context.Undo.Execute<Commands::AddTempoChange>(&course, &course.TempoMap, TempoChange(cursorBeat, newTempo));
					else
						context.Undo.Execute<Commands::UpdateTempoChange>(&course, &course.TempoMap, TempoChange(cursorBeat, newTempo));
				};

				Gui::Property::Property([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					if (Tempo v = tempoAtCursor; GuiDragLabel(UI_Str("EVENT_TEMPO"), &v.BPM, 1.0f, MinBPM, MaxBPM, ImGuiSliderFlags_AlwaysClamp))
						insertOrUpdateCursorTempoChange(v);
					Gui::EndDisabled();
				});
				Gui::Property::Value([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					if (Tempo v = tempoAtCursor; Gui::SpinFloat("##TempoAtCursor", &v.BPM, 1.0f, 10.0f, "%g BPM", ImGuiInputTextFlags_None))
						insertOrUpdateCursorTempoChange(Tempo(Clamp(v.BPM, MinBPM, MaxBPM)));

					Gui::PushID(&course.TempoMap.Tempo);
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::ChangeTempo) : course.TempoMap.Tempo.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::ChangeTempo }, true);
							else context.Undo.Execute<Commands::RemoveTempoChange>(&course, &course.TempoMap, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorTempoChange(tempoAtCursor);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::TempoChanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::TempoChanges>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_TIME_SIGNATURE"), [&]
				{
					const TimeSignatureChange* signatureChangeAtCursor = lane.TempoMap.Signature.TryFindLastAtBeat(cursorBeat);
					const TimeSignature signatureAtCursor = (signatureChangeAtCursor != nullptr) ? signatureChangeAtCursor->Signature : FallbackEvent<TimeSignatureChange>.Signature;
					const b8 hasRangeSelection = context.RangeSelection.IsActiveAndHasEnd();
					auto insertOrUpdateCursorSignatureChange = [&](TimeSignature newSignature)
					{
						if (!IsTimeSignatureSupported(newSignature)) return;
						if (local(Kind::ChangeTimeSignature, [&](auto& p) { p.ChangeTimeSignature.Value = newSignature; })) return;
						if (!course.TempoMap.Signature.TryFindExactAtBeat(cursorBeat))
							context.Undo.Execute<Commands::AddTimeSignatureChange>(&course, &course.TempoMap, TimeSignatureChange(cursorBeat, newSignature));
						else
							context.Undo.Execute<Commands::UpdateTimeSignatureChange>(&course, &course.TempoMap, TimeSignatureChange(cursorBeat, newSignature));
					};

					Gui::BeginDisabled(disableEditingAtPlayCursor);
					// Gui::SetNextItemWidth(-1.0f); // Ignored by GuiInputFraction
					if (ivec2 v = { signatureAtCursor.Numerator, signatureAtCursor.Denominator };
						GuiInputFraction("##SignatureAtCursor", &v, ivec2(MinTimeSignatureValue, MaxTimeSignatureValue), 1, 4,
							!IsTimeSignatureSupported(signatureAtCursor) ? &InputTextWarningTextColor : nullptr, " / ", 1)
						) {
						insertOrUpdateCursorSignatureChange(TimeSignature(v[0], v[1]));
					}

					Gui::PushID(&course.TempoMap.Signature);
					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!hasRangeSelection);
					if (SpriteButton(UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
					{
						insertOrUpdateCursorSignatureChange(SignatureFromDuration(context.RangeSelection.GetDuration()).GetSimplified(4));
					}
					Gui::EndDisabled();
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::ChangeTimeSignature) : course.TempoMap.Signature.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::ChangeTimeSignature }, true);
							else context.Undo.Execute<Commands::RemoveTimeSignatureChange>(&course, &course.TempoMap, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorSignatureChange(signatureAtCursor);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::SignatureChanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::SignatureChanges>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				const ScrollChange* scrollChangeChangeAtCursor = lane.ScrollChanges.TryFindLastAtBeat(cursorBeat);
				const Complex scrollSpeedAtCursor = (scrollChangeChangeAtCursor != nullptr) ? scrollChangeChangeAtCursor->ScrollSpeed : FallbackEvent<ScrollChange>.ScrollSpeed;
				auto insertOrUpdateCursorScrollSpeedChange = [&](Complex newScrollSpeed)
				{
					if (local(Kind::ChangeScrollSpeed, [&](auto& p) { p.ChangeScrollSpeed.Value = newScrollSpeed; })) return;
					if (!course.ScrollChanges.TryFindExactAtBeat(cursorBeat))
						context.Undo.Execute<Commands::AddScrollChange>(&course, &course.ScrollChanges, ScrollChange { cursorBeat, newScrollSpeed });
					else
						context.Undo.Execute<Commands::UpdateScrollChange>(&course, &course.ScrollChanges, ScrollChange { cursorBeat, newScrollSpeed });
				};

				static EScrollUnit unit = EScrollUnit::Scroll;
				Gui::Property::Property([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					if (f32 v = scrollSpeedAtCursor.GetRealPart(); DragLabelInUnit(UI_Str("EVENT_SCROLL_SPEED"), &v, unit, tempoAtCursor))
						insertOrUpdateCursorScrollSpeedChange(Complex(v, scrollSpeedAtCursor.GetImaginaryPart()));
					Gui::EndDisabled();
				});
				Gui::Property::Value([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f); Gui::SameLineMultiWidget(3, [&](const Gui::MultiWidgetIt& i)
					{
						if (i.Index == 0)
						{
							if (f32 v = scrollSpeedAtCursor.GetRealPart(); SpinInUnit("##ScrollSpeedAtCursor", &v, unit, "%g", tempoAtCursor))
								insertOrUpdateCursorScrollSpeedChange(Complex(v, scrollSpeedAtCursor.GetImaginaryPart()));
						}
						else if (i.Index == 1)
						{
							if (f32 v = scrollSpeedAtCursor.GetImaginaryPart(); SpinInUnit("##ScrollSpeedAtCursorImag", &v, unit, "%gi", tempoAtCursor))
								insertOrUpdateCursorScrollSpeedChange(Complex(scrollSpeedAtCursor.GetRealPart(), v));
						}
						else if (i.Index == 2)
						{
							Gui::ComboEnum("##ScrollSpeedUnit", &unit, scrollUnitNames);
						}
						return false;
					});

					Gui::PushID(&course.ScrollChanges);
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::ChangeScrollSpeed) : course.ScrollChanges.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::ChangeScrollSpeed }, true);
							else context.Undo.Execute<Commands::RemoveScrollChange>(&course, &course.ScrollChanges, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorScrollSpeedChange(scrollSpeedAtCursor);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::ScrollChanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::ScrollChanges>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_BAR_LINE_VISIBILITY"), [&]
				{
					const BarLineChange* barLineChangeAtCursor = lane.BarLineChanges.TryFindLastAtBeat(cursorBeat);
					auto insertOrUpdateCursorBarLineChange = [&](i8 newVisibility)
					{
						if (local(Kind::ChangeBarLine, [&](auto& p) { p.ChangeBarLine.Visible = newVisibility == 0; })) return;
						if (!course.BarLineChanges.TryFindExactAtBeat(cursorBeat))
							context.Undo.Execute<Commands::AddBarLineChange>(&course, &course.BarLineChanges, BarLineChange { cursorBeat, newVisibility == 0 });
						else
							context.Undo.Execute<Commands::UpdateBarLineChange>(&course, &course.BarLineChanges, BarLineChange { cursorBeat, newVisibility == 0 });
					};

					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					b8 isVisible = (barLineChangeAtCursor != nullptr) ? barLineChangeAtCursor->IsVisible : FallbackEvent<BarLineChange>.IsVisible;
					if (i8 v = isVisible ? 0 : 1; GuiEnumLikeButtons("##OnOffBarLineAtCursor", &v, UI_Str("BAR_LINE_VISIBILITY_VISIBLE"), UI_Str("BAR_LINE_VISIBILITY_HIDDEN")))
						insertOrUpdateCursorBarLineChange(v);

					Gui::PushID(&course.BarLineChanges);
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::ChangeBarLine) : course.BarLineChanges.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::ChangeBarLine }, true);
							else context.Undo.Execute<Commands::RemoveBarLineChange>(&course, &course.BarLineChanges, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorBarLineChange(isVisible);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::BarLineChanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::BarLineChanges>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_GAME_TYPE"), [&]
				{
					auto& changes = course.GameTypeChanges;
					const bool atCursor = split ? context.HasBranchCommand(cursorBeat, Kind::ChangeGameType) : changes.TryFindExactAtBeat(cursorBeat) != nullptr;
					auto type = lane.GameTypeAt(cursorBeat);
					Gui::PushID(&changes);
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					const bool changed = GuiEnumLikeButtons("##GameType", &type, "Taiko", "Bongo");
					const bool remove = atCursor && !disallowRemoveButton;
					const bool clicked = Gui::Button(remove ? UI_WindowName("ACT_EVENT_REMOVE") : UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f });
					if (split && (changed || clicked))
					{
						TJA::ParsedChartCommand command { Kind::ChangeGameType };
						command.Param.ChangeGameType.Value = type;
						context.EditBranchCommand(cursorBeat, command, clicked && remove);
					}
					else if (clicked && remove)
						context.Undo.Execute<Commands::RemoveGameType>(&course, &changes, cursorBeat);
					else if (changed || clicked)
					{
						if (atCursor)
							context.Undo.Execute<Commands::UpdateGameType>(&course, &changes, GameTypeChange{ cursorBeat, type });
						else
							context.Undo.Execute<Commands::AddGameType>(&course, &changes, GameTypeChange{ cursorBeat, type });
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::GameTypeChanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::GameTypeChanges>(context);
					Gui::EndDisabled();
					Gui::PopID();
				});

				Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_SCROLL_TYPE"), [&]
				{
						const ScrollType* ScrollTypeAtCursor = lane.ScrollTypes.TryFindLastAtBeat(cursorBeat);
						auto insertOrUpdateCursorScrollType = [&](ScrollMethod newMethod)
						{
							if (split)
							{
								const auto kind = newMethod == ScrollMethod::NMSCROLL ? Kind::NMScroll : newMethod == ScrollMethod::HBSCROLL ? Kind::HBScroll : Kind::BMScroll;
								context.EditBranchCommand(cursorBeat, { kind }, false);
								return;
							}
							if (!course.ScrollTypes.TryFindExactAtBeat(cursorBeat))
								context.Undo.Execute<Commands::AddScrollType>(&course, &course.ScrollTypes, ScrollType{ cursorBeat, newMethod });
							else
								context.Undo.Execute<Commands::UpdateScrollType>(&course, &course.ScrollTypes, ScrollType{ cursorBeat, newMethod });
						};

						Gui::BeginDisabled(disableEditingAtPlayCursor);
						Gui::SetNextItemWidth(-1.0f);
						if (ScrollMethod v = (ScrollTypeAtCursor != nullptr) ? ScrollTypeAtCursor->Method : FallbackEvent<ScrollType>.Method; GuiEnumLikeButtons("##ScrollTypeAtCursor", &v, UI_Str("SCROLL_TYPE_NMSCROLL"), UI_Str("SCROLL_TYPE_HBSCROLL"), UI_Str("SCROLL_TYPE_BMSCROLL")))
							insertOrUpdateCursorScrollType(v);

						Gui::PushID(&course.ScrollTypes);
						if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::NMScroll) : course.ScrollTypes.TryFindExactAtBeat(cursorBeat) != nullptr))
						{
							if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
							{
								if (split) context.EditBranchCommand(cursorBeat, { Kind::NMScroll }, true);
								else context.Undo.Execute<Commands::RemoveScrollType>(&course, &course.ScrollTypes, cursorBeat);
							}
						}
						else
						{
							if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
								insertOrUpdateCursorScrollType((ScrollTypeAtCursor != nullptr) ? ScrollTypeAtCursor->Method : FallbackEvent<ScrollType>.Method);
						}
						Gui::EndDisabled();

						Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
						Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::ScrollType)]);
						if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
							timeline.ExecuteConvertSelectionToEvents<GenericList::ScrollType>(context);
						Gui::EndDisabled();

						Gui::PopID();
				});

				const HiSpeedChange* hiSpeedChangeChangeAtCursor = lane.TempoMap.HiSpeed.TryFindLastAtBeat(cursorBeat);
				const Complex hiSpeedAtCursor = (hiSpeedChangeChangeAtCursor != nullptr) ? hiSpeedChangeChangeAtCursor->HiSpeed : FallbackEvent<HiSpeedChange>.HiSpeed;
				auto insertOrUpdateCursorHiSpeedChange = [&](Complex newHiSpeed)
				{
					if (local(Kind::ChangeHiSpeed, [&](auto& p) { p.ChangeHiSpeed.Value = newHiSpeed; })) return;
					if (!course.TempoMap.HiSpeed.TryFindExactAtBeat(cursorBeat))
						context.Undo.Execute<Commands::AddHiSpeedChange>(&course, &course.TempoMap, HiSpeedChange{ cursorBeat, newHiSpeed });
					else
						context.Undo.Execute<Commands::UpdateHiSpeedChange>(&course, &course.TempoMap, HiSpeedChange{ cursorBeat, newHiSpeed });
				};

				Gui::Property::Property([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					if (f32 v = hiSpeedAtCursor.GetRealPart(); DragLabelInUnit(UI_Str("EVENT_HISPEED"), &v, unit, tempoAtCursor))
						insertOrUpdateCursorHiSpeedChange(Complex(v, hiSpeedAtCursor.GetImaginaryPart()));
					Gui::EndDisabled();
				});
				Gui::Property::Value([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f); Gui::SameLineMultiWidget(3, [&](const Gui::MultiWidgetIt& i)
					{
						if (i.Index == 0)
						{
							if (f32 v = hiSpeedAtCursor.GetRealPart(); SpinInUnit("##HiSpeedAtCursor", &v, unit, "%g", tempoAtCursor))
								insertOrUpdateCursorHiSpeedChange(Complex(v, hiSpeedAtCursor.GetImaginaryPart()));
						}
						else if (i.Index == 1)
						{
							if (f32 v = hiSpeedAtCursor.GetImaginaryPart(); SpinInUnit("##HiSpeedAtCursorImag", &v, unit, "%gi", tempoAtCursor))
								insertOrUpdateCursorHiSpeedChange(Complex(hiSpeedAtCursor.GetRealPart(), v));
						}
						else if (i.Index == 2)
						{
							Gui::ComboEnum("##HiSpeedUnit", &unit, scrollUnitNames); // unit shared with scroll speed
						}
						return false;
					});

					Gui::PushID(&course.TempoMap.HiSpeed);
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::ChangeHiSpeed) : course.TempoMap.HiSpeed.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::ChangeHiSpeed }, true);
							else context.Undo.Execute<Commands::RemoveHiSpeedChange>(&course, &course.TempoMap, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorHiSpeedChange(hiSpeedAtCursor);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::HiSpeedChanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::HiSpeedChanges>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				const JPOSScrollChange* JPOSScrollChangeAtCursor = lane.JPOSScrollChanges.TryFindLastAtBeat(cursorBeat);
				const Complex JPOSScrollMoveAtCursor = (JPOSScrollChangeAtCursor != nullptr) ? JPOSScrollChangeAtCursor->Move : FallbackEvent<JPOSScrollChange>.Move;
				const f32 JPOSScrollDurationAtCursor = (JPOSScrollChangeAtCursor != nullptr) ? JPOSScrollChangeAtCursor->Duration : FallbackEvent<JPOSScrollChange>.Duration;
				auto insertOrUpdateCursorJPOSScrollChange = [&](Complex newMove, f32 newDuration)
				{
					if (local(Kind::SetJPOSScroll, [&](auto& p) { p.ChangeJPOSScroll = { Time::FromSec(newDuration), newMove }; })) return;
					if (!course.JPOSScrollChanges.TryFindExactAtBeat(cursorBeat))
						context.Undo.Execute<Commands::AddJPOSScroll>(&course, &course.JPOSScrollChanges, JPOSScrollChange{ cursorBeat, newMove, newDuration });
					else
						context.Undo.Execute<Commands::UpdateJPOSScroll>(&course, &course.JPOSScrollChanges, JPOSScrollChange{ cursorBeat, newMove, newDuration });
				};

				Gui::Property::Property([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					if (Complex v = JPOSScrollMoveAtCursor;
						GuiDragLabel(UI_Str("EVENT_JPOS_SCROLL"), &reinterpret_cast<f32*>(&(v.cpx))[0], 0.5f, MinJPOSScrollMove, MaxJPOSScrollMove, ImGuiSliderFlags_AlwaysClamp))
						insertOrUpdateCursorJPOSScrollChange(v, JPOSScrollDurationAtCursor);
					Gui::EndDisabled();
				});
				Gui::Property::Value([&]
				{
					const b8 hasRangeSelection = context.RangeSelection.IsActiveAndHasEnd();

					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f); Gui::SameLineMultiWidget(2, [&](const Gui::MultiWidgetIt& i)
						{
							if (i.Index == 0)
							{
								if (Complex v = JPOSScrollMoveAtCursor;
									Gui::SpinFloat("##JPOSScrollMoveAtCursor", &reinterpret_cast<f32*>(&(v.cpx))[0], 1.f, 5.f, "%gpx"))
									insertOrUpdateCursorJPOSScrollChange(
										Complex(Clamp(v.GetRealPart(), MinJPOSScrollMove, MaxJPOSScrollMove), Clamp(v.GetImaginaryPart(), MinJPOSScrollMove, MaxJPOSScrollMove)),
										JPOSScrollDurationAtCursor);
							}
							else
							{
								if (Complex v = JPOSScrollMoveAtCursor;
									Gui::SpinFloat("##JPOSScrollMoveCursorImag", &reinterpret_cast<f32*>(&(v.cpx))[1], 1.f, 5.f, "%gipx"))
									insertOrUpdateCursorJPOSScrollChange(
										Complex(Clamp(v.GetRealPart(), MinJPOSScrollMove, MaxJPOSScrollMove), Clamp(v.GetImaginaryPart(), MinJPOSScrollMove, MaxJPOSScrollMove)),
										JPOSScrollDurationAtCursor);
							}
							return false;
						});

					Gui::SetNextItemWidth(getInsertButtonWidth());
					if (f32 v = JPOSScrollDurationAtCursor;
						Gui::SpinFloat("##JPOSScrollDurationAtCursor", &v, .1f, .5f, "%gs"))
						insertOrUpdateCursorJPOSScrollChange(
							JPOSScrollMoveAtCursor, Clamp(v, MinJPOSScrollDuration, MaxJPOSScrollDuration)
						);

					Gui::PushID(&course.JPOSScrollChanges);
					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!hasRangeSelection);
					if (SpriteButton(UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
					{
						insertOrUpdateCursorJPOSScrollChange(
							JPOSScrollMoveAtCursor, Clamp(context.GetRangeSelectionDuration().ToSec_F32(), MinJPOSScrollDuration, MaxJPOSScrollDuration)
						);
					}
					Gui::EndDisabled();
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::SetJPOSScroll) : course.JPOSScrollChanges.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::SetJPOSScroll }, true);
							else context.Undo.Execute<Commands::RemoveJPOSScroll>(&course, &course.JPOSScrollChanges, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorJPOSScrollChange(
								JPOSScrollMoveAtCursor,
								JPOSScrollDurationAtCursor);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::JPOSScroll)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::JPOSScroll>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				const SuddenChange* SuddenChangeAtCursor = lane.SuddenChanges.TryFindLastAtBeat(cursorBeat);
				const Time SuddenAppearanceOffsetAtCursor = (SuddenChangeAtCursor != nullptr) ? SuddenChangeAtCursor->AppearanceOffset : FallbackEvent<SuddenChange>.AppearanceOffset;
				const Time SuddenMovementOffsetAtCursor = (SuddenChangeAtCursor != nullptr) ? SuddenChangeAtCursor->MovementOffset : FallbackEvent<SuddenChange>.MovementOffset;
				const b8 SuddenHideRollAtCursor = (SuddenChangeAtCursor != nullptr) ? SuddenChangeAtCursor->HideRoll : FallbackEvent<SuddenChange>.HideRoll;
				auto insertOrUpdateCursorSudden = [&](Time newAppearanceOffset, Time newMovementOffset, b8 newHideRoll)
				{
					if (local(Kind::SetSudden, [&](auto& p) { p.SetSudden = { newAppearanceOffset, newMovementOffset, newHideRoll }; })) return;
					if (!course.SuddenChanges.TryFindExactAtBeat(cursorBeat))
						context.Undo.Execute<Commands::AddSudden>(&course, &course.SuddenChanges, SuddenChange{ cursorBeat, newAppearanceOffset, newMovementOffset, newHideRoll });
					else
						context.Undo.Execute<Commands::UpdateSudden>(&course, &course.SuddenChanges, SuddenChange{ cursorBeat, newAppearanceOffset, newMovementOffset, newHideRoll });
				};

				Gui::Property::Property([&]
				{
					Gui::BeginDisabled(disableEditingAtPlayCursor);
					Gui::SetNextItemWidth(-1.0f);
					if (f32 v = SuddenAppearanceOffsetAtCursor.ToSec_F32(); GuiDragLabel(UI_Str("EVENT_SUDDEN"), &v, 0.005f, ImGuiSliderFlags_None))
						insertOrUpdateCursorSudden(Time::FromSec(v), SuddenMovementOffsetAtCursor, SuddenHideRollAtCursor);
					Gui::EndDisabled();
				});
				Gui::Property::Value([&]
				{
					const b8 hasRangeSelection = context.RangeSelection.IsActiveAndHasEnd();

					Gui::BeginDisabled(disableEditingAtPlayCursor);

					Gui::SetNextItemWidth(getInsertButtonWidth(2));
					if (Time v = SuddenAppearanceOffsetAtCursor; Gui::SpinDouble("##SuddenAppearanceOffsetAtCursor", &v.Seconds, .1, .5, "%gs (show)"))
						insertOrUpdateCursorSudden(v, SuddenMovementOffsetAtCursor, SuddenHideRollAtCursor);
					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					if (Gui::Button(u8"∞##SuddenAppearanceOffsetAtCursorInfinity", { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						insertOrUpdateCursorSudden(Time::FromSec(std::numeric_limits<f64>::infinity()), SuddenMovementOffsetAtCursor, SuddenHideRollAtCursor);

					Gui::PushID(&course.SuddenChanges);
					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!hasRangeSelection);
					if (SpriteButton((UI_Str("ACT_EVENT_SET_FROM_RANGE_SELECTION") + std::string("##SuddenAppearanceOffsetSetFromRange")).c_str(),
						context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() })
						) {
						insertOrUpdateCursorSudden(context.GetRangeSelectionDuration(), SuddenMovementOffsetAtCursor, SuddenHideRollAtCursor);
					}
					Gui::EndDisabled();
					Gui::PopID();

					Gui::SetNextItemWidth(getInsertButtonWidth(2));
					if (Time v = SuddenMovementOffsetAtCursor; Gui::SpinDouble("##SuddenMovementOffsetAtCursor", &v.Seconds, .1, .5, "%gs (move)"))
						insertOrUpdateCursorSudden(SuddenAppearanceOffsetAtCursor, v, SuddenHideRollAtCursor);
					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					if (Gui::Button(u8"∞##SuddenMovementOffsetAtCursorInfinity", { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						insertOrUpdateCursorSudden(SuddenAppearanceOffsetAtCursor, Time::FromSec(std::numeric_limits<f64>::infinity()), SuddenHideRollAtCursor);

					Gui::PushID(&course.SuddenChanges);
					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!hasRangeSelection);
					if (SpriteButton((UI_Str("ACT_EVENT_SET_FROM_RANGE_SELECTION") + std::string("##SuddenMovementOffsetSetFromRange")).c_str(),
						context, SprID::Timeline_Icon_SetFromRangeSelection, { Gui::GetFrameHeight(), Gui::GetFrameHeight() })
						) {
						insertOrUpdateCursorSudden(SuddenAppearanceOffsetAtCursor, context.GetRangeSelectionDuration(), SuddenHideRollAtCursor);
					}
					Gui::EndDisabled();
					Gui::PopID();

					if (b8 v = SuddenHideRollAtCursor; Gui::Checkbox(UI_Str("EVENT_SUDDEN_HIDE_ROLL"), &v))
						insertOrUpdateCursorSudden(SuddenAppearanceOffsetAtCursor, SuddenMovementOffsetAtCursor, v);
					Gui::SetItemTooltip(UI_Str("EVENT_PROP_SUDDEN_HIDE_ROLL_TOOLTIPS"));

					Gui::PushID(&course.SuddenChanges);
					if (!disallowRemoveButton && (split ? context.HasBranchCommand(cursorBeat, Kind::SetSudden) : course.SuddenChanges.TryFindExactAtBeat(cursorBeat) != nullptr))
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), { getInsertButtonWidth(), 0.0f }))
						{
							if (split) context.EditBranchCommand(cursorBeat, { Kind::SetSudden }, true);
							else context.Undo.Execute<Commands::RemoveSudden>(&course, &course.SuddenChanges, cursorBeat);
						}
					}
					else
					{
						if (Gui::Button(UI_WindowName("ACT_EVENT_ADD"), { getInsertButtonWidth(), 0.0f }))
							insertOrUpdateCursorSudden(SuddenAppearanceOffsetAtCursor, SuddenMovementOffsetAtCursor, SuddenHideRollAtCursor);
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::Sudden)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::Sudden>(context);
					Gui::EndDisabled();

					Gui::PopID();
				});

				Gui::Property::PropertyTextValueFunc(UI_Str("EVENT_GO_GO_TIME"), [&]
				{
					const GoGoRange* gogoRangeAtCursor = lane.GoGoRanges.TryFindOverlappingBeat(cursorBeat, cursorBeat, false, true, true);
					const b8 hasRangeSelection = context.RangeSelection.IsActiveAndHasEnd();

					Gui::PushID(&course.GoGoRanges);
					Gui::BeginDisabled(!hasRangeSelection);
					if (Gui::Button(UI_WindowName("ACT_EVENT_SET_FROM_RANGE_SELECTION"), { getInsertButtonWidth(), 0.0f }))
					{
						const Beat rangeSelectionMin = context.RangeSelection.GetMin();
						const Beat rangeSelectionMax = context.RangeSelection.GetMax();
						if (course.BranchAt(rangeSelectionMin))
						{
							context.EditBranchGoGo(rangeSelectionMin, rangeSelectionMax, false);
							Gui::EndDisabled();
							Gui::PopID();
							return;
						}
						auto gogoIntersectsSelection = [&](const GoGoRange& gogo) { return (gogo.GetStart() < rangeSelectionMax) && (gogo.GetEnd() > rangeSelectionMin); };

						// TODO: Try to shorten/move intersecting gogo ranges instead of removing them outright
						SortedGoGoRangesList newGoGoRanges = course.GoGoRanges;
						erase_remove_if(newGoGoRanges.Sorted, gogoIntersectsSelection);
						newGoGoRanges.InsertOrUpdate(GoGoRange { rangeSelectionMin, (rangeSelectionMax - rangeSelectionMin) });

						context.Undo.Execute<Commands::AddGoGoRange>(&course, &course.GoGoRanges, std::move(newGoGoRanges));
					}
					Gui::EndDisabled();

					Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
					Gui::BeginDisabled(!isAnyItemNotInListSelected[EnumToIndex(GenericList::GoGoRanges)]);
					if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
						timeline.ExecuteConvertSelectionToEvents<GenericList::GoGoRanges>(context);
					Gui::EndDisabled();

					Gui::BeginDisabled(gogoRangeAtCursor == nullptr);
					if (Gui::Button(UI_WindowName("ACT_EVENT_REMOVE"), vec2(-1.0f, 0.0f)))
					{
						if (gogoRangeAtCursor && course.BranchAt(gogoRangeAtCursor->BeatTime))
							context.EditBranchGoGo(gogoRangeAtCursor->BeatTime, gogoRangeAtCursor->GetEnd(), true);
						else if (gogoRangeAtCursor != nullptr)
							context.Undo.Execute<Commands::RemoveGoGoRange>(&course, &course.GoGoRanges, gogoRangeAtCursor->BeatTime);
					}
					Gui::EndDisabled();

					Gui::PopID();
				});

				Gui::Property::EndTable();
			}
		}

		DrawBranchEvents(context, timeline);
	}

	static void ConvertAllLyricsToString(TimeSpace timeSpace, Time songOffset, const SortedTempoMap& tempoMap, const SortedLyricsList& in, std::string& out)
	{
		// TODO: Maybe format as some existing subtitle format and visually show syntax errors somehow (?)
		for (const auto& lyricChange : in.Sorted)
		{
			out += ConvertTimeSpace(tempoMap.BeatToTime(lyricChange.BeatTime), TimeSpace::Chart, timeSpace, songOffset).ToString();
			out += " > ";
			ConvertToEscapeSequences(lyricChange.Lyric, out, EscapeSequenceFlags::NewLines);
			out += "\n";
		}
	};

	static void ConvertAllLyricsFromString(TimeSpace timeSpace, Time songOffset, const SortedTempoMap& tempoMap, std::string_view in, SortedLyricsList& out)
	{
		Beat lastParsedBeat = Beat::Zero();
		ASCII::ForEachLineInMultiLineString(in, false, [&](std::string_view line)
		{
			const size_t timeLyricSplitIndex = in.find_first_of('>');
			if (timeLyricSplitIndex == std::string_view::npos || timeLyricSplitIndex + 1 >= line.size())
				return;

			const std::string_view timeSubStr = ASCII::Trim(line.substr(0, timeLyricSplitIndex));
			const std::string_view lyricSubStr = ASCII::TrimSuffix(ASCII::Trim(line.substr(timeLyricSplitIndex + 1)), "\n");

			// BUG: Time round-trip conversion not lossless
			const Time parsedTime = ConvertTimeSpace(Time::FromString(std::string{ timeSubStr }.c_str()), timeSpace, TimeSpace::Chart, songOffset);
			const Beat parsedBeat = std::isfinite(parsedTime.Seconds) ? tempoMap.TimeToBeat(parsedTime) : lastParsedBeat;

			b8 isOnlyWhitespace = true;
			for (const char c : lyricSubStr)
				isOnlyWhitespace &= ASCII::IsWhitespace(c);

			// TODO: Handle inside the tja format code instead (?)
			std::string parsedLyrc;
			if (!isOnlyWhitespace)
				ResolveEscapeSequences(lyricSubStr, parsedLyrc, EscapeSequenceFlags::NewLines);

			out.InsertOrUpdate(LyricChange { parsedBeat, std::move(parsedLyrc) });
		});
	};

	void ChartLyricsWindow::DrawGui(ChartContext& context, ChartTimeline& timeline)
	{
		Gui::UpdateSmoothScrollWindow();

		assert(context.ChartSelectedCourse != nullptr);
		auto& chart = context.Chart;
		auto& course = *context.ChartSelectedCourse;
		const TimeSpace timeSpace = *Settings.General.DisplayTimeInSongSpace ? TimeSpace::Song : TimeSpace::Chart;

		if (Gui::CollapsingHeader(UI_Str("DETAILS_LYRICS_OVERVIEW"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (!IsAllLyricsInputActiveThisFrame)
			{
				AllLyricsBuffer.clear();
				ConvertAllLyricsToString(timeSpace, chart.SongOffset, context.ActiveLane().TempoMap, context.ActiveLane().Lyrics, AllLyricsBuffer);
			}

			// BUG: Made ImGuiInputTextFlags_ReadOnly for now to avoid round-trip time conversion error
			Gui::SetNextItemWidth(-1.0f);
			if (Gui::InputTextMultilineWithHint("##AllLyrics", UI_Str("INFO_LYRICS_NO_LYRICS"), &AllLyricsBuffer, { -1.0f, Gui::GetContentRegionAvail().y * 0.65f }, ImGuiInputTextFlags_ReadOnly))
			{
				SortedLyricsList newLyrics;
				ConvertAllLyricsFromString(timeSpace, chart.SongOffset, context.ChartSelectedCourse->TempoMap, AllLyricsBuffer, newLyrics);
				// HACK: Full conversion every time a letter is typed, not great but seeing as lyrics is relatively rare and typically small in size this might be fine
				context.Undo.Execute<Commands::ReplaceAllLyricChanges>(&course, &context.ChartSelectedCourse->Lyrics, std::move(newLyrics));
			}

			IsAllLyricsInputActiveLastFrame = IsAllLyricsInputActiveThisFrame;
			IsAllLyricsInputActiveThisFrame = Gui::IsItemActive();

			if (IsAllLyricsInputActiveThisFrame) context.Undo.ResetMergeTimeThresholdStopwatch();
			if (!IsAllLyricsInputActiveThisFrame && IsAllLyricsInputActiveLastFrame) context.Undo.DisallowMergeForLastCommand();
			if (IsAllLyricsInputActiveThisFrame && !IsAllLyricsInputActiveLastFrame) AllLyricsCopyOnMadeActive = AllLyricsBuffer;
		}

		if (Gui::CollapsingHeader(UI_Str("DETAILS_LYRICS_EDIT_LINE"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			b8 isAnyItemOtherThanLyricsSelected = false;
			ForEachSelectedChartItem(course, [&](const ForEachChartItemData& it)
			{
				if (it.List != GenericList::Lyrics) isAnyItemOtherThanLyricsSelected = true;
			});

			const Beat cursorBeat = FloorBeatToGrid(context.GetCursorBeat(), GetGridBeatSnap(timeline.CurrentGridBarDivision));
			const LyricChange* lyricChangeAtCursor = context.ActiveLane().Lyrics.TryFindLastAtBeat(cursorBeat);
			auto editLine = [&](std::string text, bool remove)
			{
				if (course.BranchAt(cursorBeat) && !course.Lyrics.TryFindExactAtBeat(cursorBeat))
				{
					TJA::ParsedChartCommand cmd { TJA::ParsedChartCommandType::SetLyricLine };
					cmd.Param.SetLyricLine.Value = std::move(text);
					context.EditBranchCommand(cursorBeat, std::move(cmd), remove);
				}
				else if (remove)
				{
					if (course.Lyrics.TryFindExactAtBeat(cursorBeat))
						context.Undo.Execute<Commands::RemoveLyricChange>(&course, &course.Lyrics, cursorBeat);
				}
				else if (course.Lyrics.TryFindExactAtBeat(cursorBeat))
					context.Undo.Execute<Commands::UpdateLyricChange>(&course, &course.Lyrics, LyricChange { cursorBeat, std::move(text) });
				else
					context.Undo.Execute<Commands::AddLyricChange>(&course, &course.Lyrics, LyricChange { cursorBeat, std::move(text) });
			};
			Gui::BeginDisabled(cursorBeat < Beat::Zero());

			static constexpr auto guiDoubleButton = [](cstr labelA, cstr labelB) -> i32
			{
				return Gui::SameLineMultiWidget(2, [&](const Gui::MultiWidgetIt& i) { return Gui::Button((i.Index == 0) ? labelA : labelB, { Gui::CalcItemWidth(), 0.0f }); }).ChangedIndex;
			};

			if (!IsLyricInputActiveThisFrame)
			{
				// TODO: Handle inside the tja format code instead (?)
				LyricInputBuffer.clear();
				if (lyricChangeAtCursor != nullptr)
					ResolveEscapeSequences(lyricChangeAtCursor->Lyric, LyricInputBuffer, EscapeSequenceFlags::NewLines);
			}

			const f32 textInputHeight = ClampBot(Gui::GetContentRegionAvail().y - Gui::GetFrameHeightWithSpacing(), Gui::GetFrameHeightWithSpacing());
			Gui::SetNextItemWidth(-1.0f);
			if (Gui::InputTextMultilineWithHint("##LyricAtCursor", "n/a", &LyricInputBuffer, { -1.0f, textInputHeight }, ImGuiInputTextFlags_AutoSelectAll))
			{
				std::string newLyricLine;
				ConvertToEscapeSequences(LyricInputBuffer, newLyricLine, EscapeSequenceFlags::NewLines);
				editLine(std::move(newLyricLine), false);
			}

			// HACK: Workaround for ImGuiInputTextFlags_AutoSelectAll being ignored for multiline text inputs
			if (auto* inputTextState = Gui::IsItemActivated() ? Gui::GetInputTextState(Gui::GetActiveID()) : nullptr; inputTextState != nullptr)
				inputTextState->SelectAll();

			IsLyricInputActiveLastFrame = IsLyricInputActiveThisFrame;
			IsLyricInputActiveThisFrame = Gui::IsItemActive();

			if (IsLyricInputActiveThisFrame) context.Undo.ResetMergeTimeThresholdStopwatch();
			if (!IsLyricInputActiveThisFrame && IsLyricInputActiveLastFrame) context.Undo.DisallowMergeForLastCommand();

			Gui::PushID(&course.Lyrics);
			Gui::SetNextItemWidth(getInsertButtonWidth());
			if (i32 clicked = guiDoubleButton(UI_Str("ACT_EVENT_CLEAR"), UI_Str("ACT_EVENT_REMOVE")); clicked > -1)
				editLine({}, clicked == 1);
			Gui::EndDisabled();

			Gui::SetNextItemWidth(-1.0f);
			Gui::SameLine(0, Gui::GetStyle().ItemInnerSpacing.x);
			Gui::BeginDisabled(!isAnyItemOtherThanLyricsSelected);
			if (SpriteButton(UI_WindowName("ACT_EVENT_INSERT_AT_SELECTED_ITEMS"), context, SprID::Timeline_Icon_InsertAtSelectedItems, { Gui::GetFrameHeight(), Gui::GetFrameHeight() }))
				timeline.ExecuteConvertSelectionToEvents<GenericList::Lyrics>(context);
			Gui::EndDisabled();

			Gui::PopID();
		}
	}
}
