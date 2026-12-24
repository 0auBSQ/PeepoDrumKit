#pragma once
#include "core_types.h"
#include "core_beat.h"
#include "core_string.h"
#include "imgui/imgui_include.h"

namespace PeepoDrumKit
{
	constexpr std::string_view PeepoDrumKitApplicationTitle = PEEPO_DEBUG ? "Peepo Drum Kit (Debug)" : "Peepo Drum Kit";

	struct RecentFilesList
	{
		// NOTE: Default 9 to match the keyboard number row key count
		size_t MaxCount = 9;
		// NOTE: Newest items are stored first and in normalized form
		std::vector<std::string> SortedPaths;

		// NOTE: Either add new item or move existing item to top
		void Add(std::string newFilePath, b8 addToEnd = false);
		void Remove(std::string filePathToRemove);
	};

	struct CustomSelectionPattern
	{
		char Data[32];
		inline b8 operator==(const CustomSelectionPattern& o) const { return FixedBufferStringView(Data) == FixedBufferStringView(o.Data); }
		inline b8 operator!=(const CustomSelectionPattern& o) const { return !(*this == o); }
	};
	struct CustomSelectionPatternList
	{
		std::vector<CustomSelectionPattern> V;
		inline b8 operator==(const CustomSelectionPatternList& o) const { if (V.size() != o.V.size()) return false; for (size_t i = 0; i < o.V.size(); i++) { if (V[i] != o.V[i]) return false; } return true; }
		inline b8 operator!=(const CustomSelectionPatternList& o) const { return !(*this == o); }
	};

	struct CustomScaleRatio
	{
		ivec2 TimeRatio;
		CustomScaleRatio() = default;
		CustomScaleRatio(const ivec2& timeRatio) : TimeRatio(timeRatio) { }
		b8 operator==(const CustomScaleRatio& o) const { return (TimeRatio == o.TimeRatio); }
		b8 operator!=(const CustomScaleRatio& o) const { return !(*this == o); }
	};
	using CustomScaleRatioList = std::vector<CustomScaleRatio>;

	enum class BoolOrDefault : u8 { Default = 0, True = 1, False = 2 };
	struct Optional_B8
	{
		BoolOrDefault Value;
		constexpr void Reset() { Value = BoolOrDefault::Default; }
		constexpr void SetValue(b8 value) { Value = value ? BoolOrDefault::True : BoolOrDefault::False; }
		constexpr b8 IsTrue() const { return (Value == BoolOrDefault::True); }
		constexpr b8 IsFalse() const { return (Value == BoolOrDefault::False); }
		constexpr b8 HasValue() const { return (Value == BoolOrDefault::Default); }
		constexpr b8 ValueOrDefault(b8 defaultValue) const { return (Value == BoolOrDefault::Default) ? defaultValue : (Value == BoolOrDefault::True); }
	};

	static_assert(sizeof(BoolOrDefault) == sizeof(b8));
	static_assert(sizeof(Optional_B8) == sizeof(b8));

	template <typename T>
	struct WithDefault
	{
		using UnderlyingType = T;

		// NOTE: Default is initialized once and then shouldn't really change afterwards
		T Default;
		// NOTE: Value is either a *valid* copy of Default or user defined (to avoid always having to check HasValue first)
		T Value;
		b8 HasValue;

		template<typename... Args>
		constexpr WithDefault(Args&&... args) : Default(std::forward<Args>(args)...), Value(Default), HasValue(false) {}
		inline void ResetToDefault() { Value = Default; HasValue = false; }
		inline void SetHasValueIfNotDefault() { HasValue = (Value != Default); }

		constexpr T& operator*() { return Value; }
		constexpr T* operator->() { return &Value; }
		constexpr const T& operator*() const { return Value; }
		constexpr const T* operator->() const { return &Value; }
	};

	struct PersistentAppData
	{
		inline void ResetDefault() { *this = PersistentAppData {}; }

		struct LastSessionData
		{
			f32 GuiScale = 1.0f;
			std::string GuiLanguage = "";

			i32 OSWindow_SwapInterval = 1;
			Rect OSWindow_Region = {};
			Rect OSWindow_RegionRestore = {};
			b8 OSWindow_IsFullscreen = false;
			b8 OSWindow_IsMaximized = false;

			b8 ShowWindow_TestMenu = false;
			b8 ShowWindow_Help = true;
			b8 ShowWindow_UpdateNotes = true;
			b8 ShowWindow_ChartStats = true;
			b8 ShowWindow_Settings = true;
			b8 ShowWindow_AudioTest = false;
			b8 ShowWindow_TJAImportTest = false;
			b8 ShowWindow_TJAExportTest = false;
			b8 ShowWindow_ImGuiDemo = false;
			b8 ShowWindow_ImGuiStyleEditor = false;
		} LastSession = {};

		RecentFilesList RecentFiles;
	};

	struct UserSettingsData
	{
		inline void ResetDefault() { *this = UserSettingsData {}; }

		// NOTE: Defer save ini settings file on application exit
		b8 IsDirty = false;

		struct GeneralData
		{
			WithDefault<std::string> DefaultCreatorName = {};
			WithDefault<i32> DrumrollAutoHitBarDivision = 16;
			WithDefault<b8> DisplayTimeInSongSpace = false;
			WithDefault<b8> TimelineScrollInvertMouseWheel = false;
			WithDefault<f32> TimelineScrollDistancePerMouseWheelTick = 100.0f;
			WithDefault<f32> TimelineScrollDistancePerMouseWheelTickFast = 250.0f;
			WithDefault<f32> TimelineZoomFactorPerMouseWheelTick = 1.2f;
			WithDefault<b8> TimelineScrubAutoScrollEnableClamp = true;
			WithDefault<f32> TimelineScrubAutoScrollPixelThreshold = 36.0f;
			WithDefault<f32> TimelineScrubAutoScrollSpeedMin = 2500.0f;
			WithDefault<f32> TimelineScrubAutoScrollSpeedMax = 3500.0f;
			WithDefault<f32> PlaybackSpeedStepPercent = 10.0f;
			WithDefault<f32> PlaybackSpeedStepRoughPercent = 25.0f;
			WithDefault<f32> PlaybackSpeedStepPrecisePercent = 5.0f;
			WithDefault<b8> TimelineSkipOddGridDivisions = false;
			WithDefault<std::vector<i32>> GridBarDivisions = std::vector{ 1, 2, 4, 8, 12, 16, 24, 32, 48, 64, 96, 192 };
			WithDefault<std::vector<i32>> GridBarDivisionsRough = std::vector{ 1, 2, 4, 8, 16, 32, 64, 192 };
			WithDefault<std::vector<i32>> GridBarDivisionsPrecise = std::vector{ 1, 2, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 24, 28, 32, 36, 40, 48, 64, 96, 192 };
			WithDefault<b8> DisableTempoWindowWidgetsIfHasSelection = true;
			WithDefault<b8> ConvertSelectionToScrollChanges_UnselectOld = false;
			WithDefault<b8> ConvertSelectionToScrollChanges_SelectNew = true;
			WithDefault<CustomSelectionPatternList> CustomSelectionPatterns = {};
			WithDefault<CustomScaleRatioList> CustomScaleRatios = {};
			WithDefault<b8> TransformScale_ByTempo = false;
			WithDefault<b8> TransformScale_KeepTimePosition = false;
			WithDefault<b8> TransformScale_KeepItemDuration = false;
			WithDefault<b8> TransformScale_KeepEventValue = false;
			WithDefault<b8> TransformScale_QuantizeToGrid = false;
			// TODO: ...
			static inline WithDefault<vec2> GameViewportAspectRatioMin = vec2(0.0f, 0.0f);
			static inline WithDefault<vec2> GameViewportAspectRatioMax = vec2(0.0f, 0.0f);
		} General;

		struct AudioData
		{
			WithDefault<b8> OpenDeviceOnStartup = true;
			WithDefault<b8> CloseDeviceOnIdleFocusLoss = false;
			WithDefault<b8> RequestExclusiveDeviceAccess = false;
			WithDefault<i32> BufferFrameSize = 0;
		} Audio;

		struct AnimationData
		{
			WithDefault<b8> EnableGuiScaleAnimation = true;
			WithDefault<f32> TimelineSmoothScrollSpeed = 20.0f;
			WithDefault<f32> TimelineWaveformFadeSpeed = 20.0f;
			WithDefault<f32> TimelineJacketFadeSpeed = 20.0f;
			WithDefault<f32> TimelineRangeSelectionExpansionSpeed = 20.0f;
			WithDefault<f32> TimelineWorldSpaceCursorXSpeed = 35.0f;
			WithDefault<f32> TimelineGridSnapLineSpeed = 10.0f;
			WithDefault<f32> TimelineGoGoRangeExpansionSpeed = 20.0f;
		} Animation;

		struct InputData
		{
			WithDefault<MultiInputBinding> Dialog_YesOrOk = { KeyBinding(ImGuiKey_Enter), KeyBinding(ImGuiKey_KeypadEnter) };
			WithDefault<MultiInputBinding> Dialog_No = { KeyBinding(ImGuiKey_Backspace) };
			WithDefault<MultiInputBinding> Dialog_Cancel = { KeyBinding(ImGuiKey_Escape) };
			WithDefault<MultiInputBinding> Dialog_SelectNextTab = { KeyBinding(ImGuiKey_Tab, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Dialog_SelectPreviousTab = { KeyBinding(ImGuiKey_Tab, ImGuiMod_CtrlShift) };

			WithDefault<MultiInputBinding> Editor_ToggleFullscreen = { KeyBinding(ImGuiKey_F11), KeyBinding(ImGuiKey_Enter, ImGuiMod_Alt), KeyBinding(ImGuiKey_KeypadEnter, ImGuiMod_Alt) };
			WithDefault<MultiInputBinding> Editor_ToggleVSync = {};
			WithDefault<MultiInputBinding> Editor_IncreaseGuiScale = { KeyBinding(ImGuiKey_Equal, ImGuiMod_Ctrl), KeyBinding(ImGuiKey_KeypadAdd, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_DecreaseGuiScale = { KeyBinding(ImGuiKey_Minus, ImGuiMod_Ctrl), KeyBinding(ImGuiKey_KeypadSubtract, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_ResetGuiScale = { KeyBinding(ImGuiKey_0, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_Undo = { KeyBinding(ImGuiKey_Z, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_Redo = { KeyBinding(ImGuiKey_Y, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_OpenHelp = { KeyBinding(ImGuiKey_F1) };
			WithDefault<MultiInputBinding> Editor_OpenUpdateNotes = { KeyBinding(ImGuiKey_F2) };
			WithDefault<MultiInputBinding> Editor_OpenChartStats = { KeyBinding(ImGuiKey_F3) };
			WithDefault<MultiInputBinding> Editor_OpenSettings = { KeyBinding(ImGuiKey_Comma, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_ChartNew = { KeyBinding(ImGuiKey_N, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_ChartOpen = { KeyBinding(ImGuiKey_O, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_ChartOpenDirectory = { KeyBinding(ImGuiKey_O, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Editor_ChartSave = { KeyBinding(ImGuiKey_S, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Editor_ChartSaveAs = { KeyBinding(ImGuiKey_S, ImGuiMod_CtrlShift) };

			WithDefault<MultiInputBinding> Timeline_PlaceNoteDon = { KeyBinding(ImGuiKey_F), KeyBinding(ImGuiKey_J) };
			WithDefault<MultiInputBinding> Timeline_PlaceNoteKa = { KeyBinding(ImGuiKey_D), KeyBinding(ImGuiKey_K) };
			WithDefault<MultiInputBinding> Timeline_PlaceNoteBalloon = { KeyBinding(ImGuiKey_E), KeyBinding(ImGuiKey_I) };
			WithDefault<MultiInputBinding> Timeline_PlaceNoteDrumroll = { KeyBinding(ImGuiKey_R), KeyBinding(ImGuiKey_U) };
			WithDefault<MultiInputBinding> Timeline_PlaceNoteRollPa = { KeyBinding(ImGuiKey_T) };
			WithDefault<MultiInputBinding> Timeline_PlaceNoteRollClap = { KeyBinding(ImGuiKey_Y) };
			WithDefault<MultiInputBinding> Timeline_Cut = { KeyBinding(ImGuiKey_X, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Timeline_Copy = { KeyBinding(ImGuiKey_C, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Timeline_Paste = { KeyBinding(ImGuiKey_V, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Timeline_DeleteSelection = { KeyBinding(ImGuiKey_Delete) };
			WithDefault<MultiInputBinding> Timeline_StartEndRangeSelection = { KeyBinding(ImGuiKey_Tab) };
			WithDefault<MultiInputBinding> Timeline_SelectAll = { KeyBinding(ImGuiKey_A, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Timeline_ClearSelection = {};
			WithDefault<MultiInputBinding> Timeline_InvertSelection = {};
			WithDefault<MultiInputBinding> Timeline_SelectToChartEnd = {};
			WithDefault<MultiInputBinding> Timeline_SelectAllWithinRangeSelection = {};
			WithDefault<MultiInputBinding> Timeline_ShiftSelectionLeft = { KeyBinding(ImGuiKey_LeftArrow, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Timeline_ShiftSelectionRight = { KeyBinding(ImGuiKey_RightArrow, ImGuiMod_Ctrl) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_xo = { KeyBinding(ImGuiKey_2, ImGuiMod_Shift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_xoo = { KeyBinding(ImGuiKey_3, ImGuiMod_Shift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_xooo = { KeyBinding(ImGuiKey_4, ImGuiMod_Shift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_xxoo = { KeyBinding(ImGuiKey_5, ImGuiMod_Shift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_CustomA = { KeyBinding(ImGuiKey_1, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_CustomB = { KeyBinding(ImGuiKey_2, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_CustomC = { KeyBinding(ImGuiKey_3, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_CustomD = { KeyBinding(ImGuiKey_4, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_CustomE = { KeyBinding(ImGuiKey_5, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Timeline_SelectItemPattern_CustomF = { KeyBinding(ImGuiKey_6, ImGuiMod_CtrlShift) };
			WithDefault<MultiInputBinding> Timeline_ConvertSelectionToScrollChanges = { KeyBinding(ImGuiKey_GraveAccent, ImGuiMod_Shift) };
			WithDefault<MultiInputBinding> Timeline_FlipNoteType = { KeyBinding(ImGuiKey_W) };
			WithDefault<MultiInputBinding> Timeline_ToggleNoteSize = { KeyBinding(ImGuiKey_Q) };
			WithDefault<MultiInputBinding> Timeline_ExpandItemTime_2To1 = {};
			WithDefault<MultiInputBinding> Timeline_ExpandItemTime_3To2 = {};
			WithDefault<MultiInputBinding> Timeline_ExpandItemTime_4To3 = {};
			WithDefault<MultiInputBinding> Timeline_CompressItemTime_1To2 = {};
			WithDefault<MultiInputBinding> Timeline_CompressItemTime_2To3 = {};
			WithDefault<MultiInputBinding> Timeline_CompressItemTime_3To4 = {};
			WithDefault<MultiInputBinding> Timeline_CompressItemTime_0To1 = {};
			WithDefault<MultiInputBinding> Timeline_QuantizeItemTime_1To1 = {};
			WithDefault<MultiInputBinding> Timeline_ReverseItemTime_N1To1 = {};
			WithDefault<MultiInputBinding> Timeline_ScaleItemTime_CustomA = {};
			WithDefault<MultiInputBinding> Timeline_ScaleItemTime_CustomB = {};
			WithDefault<MultiInputBinding> Timeline_ScaleItemTime_CustomC = {};
			WithDefault<MultiInputBinding> Timeline_ScaleItemTime_CustomD = {};
			WithDefault<MultiInputBinding> Timeline_ScaleItemTime_CustomE = {};
			WithDefault<MultiInputBinding> Timeline_ScaleItemTime_CustomF = {};
			WithDefault<MultiInputBinding> Timeline_StepCursorLeft = { KeyBinding(ImGuiKey_LeftArrow) };
			WithDefault<MultiInputBinding> Timeline_StepCursorRight = { KeyBinding(ImGuiKey_RightArrow) };
			WithDefault<MultiInputBinding> Timeline_JumpToTimelineStart = { KeyBinding(ImGuiKey_Home) };
			WithDefault<MultiInputBinding> Timeline_JumpToTimelineEnd = { KeyBinding(ImGuiKey_End) };
			WithDefault<MultiInputBinding> Timeline_IncreaseGridDivision = { KeyBinding(ImGuiKey_UpArrow) };
			WithDefault<MultiInputBinding> Timeline_DecreaseGridDivision = { KeyBinding(ImGuiKey_DownArrow) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_4 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_5 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_6 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_7 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_8 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_9 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_10 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_12 = { KeyBinding(ImGuiKey_1) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_14 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_16 = { KeyBinding(ImGuiKey_2) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_18 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_20 = { KeyBinding(ImGuiKey_5) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_24 = { KeyBinding(ImGuiKey_3) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_28 = { KeyBinding(ImGuiKey_6) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_32 = { KeyBinding(ImGuiKey_4) };
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_36 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_40 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_48 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_64 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_96 = {};
			WithDefault<MultiInputBinding> Timeline_SetGridDivision_1_192 = {};
			WithDefault<MultiInputBinding> Timeline_IncreasePlaybackSpeed = { KeyBinding(ImGuiKey_C) };
			WithDefault<MultiInputBinding> Timeline_DecreasePlaybackSpeed = { KeyBinding(ImGuiKey_Z) };
			WithDefault<MultiInputBinding> Timeline_SetPlaybackSpeed_100 = { KeyBinding(ImGuiKey_7) };
			WithDefault<MultiInputBinding> Timeline_SetPlaybackSpeed_75 = { KeyBinding(ImGuiKey_8) };
			WithDefault<MultiInputBinding> Timeline_SetPlaybackSpeed_50 = { KeyBinding(ImGuiKey_9) };
			WithDefault<MultiInputBinding> Timeline_SetPlaybackSpeed_25 = { KeyBinding(ImGuiKey_0) };
			WithDefault<MultiInputBinding> Timeline_TogglePlayback = { KeyBinding(ImGuiKey_Space) };
			WithDefault<MultiInputBinding> Timeline_ToggleMetronome = { KeyBinding(ImGuiKey_M) };

			WithDefault<MultiInputBinding> TempoCalculator_Tap = { KeyBinding(ImGuiKey_Space) };
			WithDefault<MultiInputBinding> TempoCalculator_Reset = { KeyBinding(ImGuiKey_Escape) };
		} Input;

#if 0  // TODO: (Should probably partially be inside TJA namespace)
		struct TJAWriteData
		{
			enum class TJATextEncoding { UTF8WithBom, ShiftJIS };
			enum class StringOrInt { String, Int };
			TJATextEncoding Encoding;
			StringOrInt DifficultyTypeFormat;
		} TJAWrite;
#endif
	};

	// TODO: Implement loading and saving...

	// NOTE: Load and save on every application startup and exit
	constexpr cstr PersistentAppIniFileName = "settings_app.ini";
	inline PersistentAppData PersistentApp = {};

	// NOTE: Load on application startup but only saved after making changes
	constexpr cstr SettingsIniFileName = "settings_user.ini";
	// NOTE: Separate const global reference to (hopefully) not accidentally forget setting the IsDirty flag after making changes
	inline UserSettingsData Settings_Mutable = {};
	inline const UserSettingsData& Settings = Settings_Mutable;

	struct SettingsParseResult { b8 HasError; i32 ErrorLineIndex; std::string ErrorMessage; };

	SettingsParseResult ParseSettingsIni(std::string_view fileContent, PersistentAppData& out);
	void SettingsToIni(const PersistentAppData& in, std::string& out);

	SettingsParseResult ParseSettingsIni(std::string_view fileContent, UserSettingsData& out);
	void SettingsToIni(const UserSettingsData& in, std::string& out);

	struct IniMemberVoidPtr { void* Address; size_t ByteSize; };
	struct IniMemberParseResult { b8 HasError; cstr ErrorMessage; };
	using IniVoidPtrTypeFromStringFunc = IniMemberParseResult(*)(std::string_view stringToParse, IniMemberVoidPtr out);
	using IniVoidPtrTypeToStringFunc = void(*)(IniMemberVoidPtr in, std::string& stringToAppendTo);

	struct SettingsReflectionMember
	{
		u16 ByteSizeValue;
		u16 ByteOffsetDefault;
		u16 ByteOffsetValue;
		u16 ByteOffsetHasValueB8;
		cstr SourceCodeName;
		cstr SerializedSection;
		cstr SerializedName;
		IniVoidPtrTypeFromStringFunc FromStringFunc;
		IniVoidPtrTypeToStringFunc ToStringFunc;
	};
	struct SettingsReflectionMap { SettingsReflectionMember MemberSlots[192]; size_t MemberCount; };

	SettingsReflectionMap StaticallyInitializeAppSettingsReflectionMap();
	inline const SettingsReflectionMap AppSettingsReflectionMap = StaticallyInitializeAppSettingsReflectionMap();


	namespace Ini
	{
		struct IniParser
		{
			SettingsParseResult Result = {};
			i32 LineIndex = 0;
			std::string_view CurrentSection = "";

			struct SectionIt { std::string_view Line, Section; };
			struct KeyValueIt { std::string_view Line, Key, Value, ValueUntrimmed; };

			inline void Error(cstr errorMessage) { Result.HasError = true; Result.ErrorLineIndex = LineIndex; Result.ErrorMessage = errorMessage; }
			inline void Error_InvalidInt() { return Error("Invalid int"); }
			inline void Error_InvalidFloat() { return Error("Invalid float"); }
			inline void Error_InvalidRect() { return Error("Invalid rect"); }
			inline void Error_InvalidBool() { return Error("Invalid bool"); }


			// Both `ControlFlow::Fallthrough` & `ControlFlow::ContinueFromNext` go to the next line
			template <typename SectionFunc, typename KeyValueFunc>
			inline ControlFlow ForEachIniKeyValueLine(std::string_view fileContent, SectionFunc sectionFunc, KeyValueFunc keyValueFunc)
			{
				return ASCII::ForEachLineInMultiLineString(fileContent, false, [&](std::string_view line)
					{
						defer{ LineIndex++; };
						if (Result.HasError)
							return ControlFlow::Return;

						line = ASCII::TrimLeft(line);
						if (ASCII::IsAllWhitespace(line) || line[0] == ';' || line[0] == '#')
							return ControlFlow::Fallthrough;

						const size_t commentIndex = line.find_first_of(';');
						if (commentIndex != std::string_view::npos)
							line = line.substr(0, commentIndex);

						if (line[0] == '[')
						{
							line = ASCII::TrimRight(line);
							const size_t closingIndex = line.find_first_of(']');
							if (closingIndex == std::string_view::npos)
								return Error("Missing closing ']' for section"), ControlFlow::Return;

							if (closingIndex != line.size() - 1)
								return Error("Unexpected trailing data"), ControlFlow::Return;

							const std::string_view section = ASCII::Trim(line.substr(sizeof('['), line.size() - (sizeof('[') + sizeof(']'))));

							CurrentSection = section;
							auto flow = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(sectionFunc, SectionIt{ line, section });
							if (flow >= ControlFlow::Break)
								return (flow == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Break;
						}
						else
						{
							const size_t separatorIndex = line.find_first_of('=');
							if (separatorIndex == std::string_view::npos)
								return Error("Missing '=' separator"), ControlFlow::Return;

							const std::string_view keyUntrimmed = line.substr(0, separatorIndex);
							const std::string_view key = ASCII::TrimRight(keyUntrimmed);
							const std::string_view valueUntrimmed = ASCII::TrimPrefix(
								line.substr(separatorIndex + 1),
								keyUntrimmed.substr(key.length())); // Remove balanced spaces around `=`
							const std::string_view value = ASCII::Trim(valueUntrimmed);

							if (key.empty())
								return Error("Empty key"), ControlFlow::Return;

							auto flow = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(keyValueFunc, KeyValueIt{ line, key, value, valueUntrimmed });
							if (flow >= ControlFlow::Break)
								return (flow == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Break;
						}
						return ControlFlow::Fallthrough;
					});
			}
		};
	}
}
