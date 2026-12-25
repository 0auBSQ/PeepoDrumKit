#pragma once
#include "core_types.h"
#include "core_io.h"
#include "core_string.h"
#include "core_beat.h"
#include <vector>
#include <cstdarg>
#include <map>

// NOTE: "Token" -> smallest atomic piece of data.
//		 A list of tokens basically losslessly represents a TJA file and exists to make parsing easier.
//
//		 "Parsing" a list of tokens results in plain metadata structs with all of the property keys resolved
//		 as well as a list of chart commands per difficulty course. (comments however are not stored)
//		 Parsed data can represent any well formatted TJA (given that it doesn't contain unknown commands, metadata or ill formatted parameters)
//		 even if it contains bad chart commands such as improper branches.
//
//		 "Converting" a parsed TJA then results in an easy to access / modify chart data representation
//		 which has beat timings converted to fixed point units, empty notes removed and tempo changes etc. are no longer interleaved.
namespace TJA
{
	static constexpr std::string_view Extension = ".tja";
	static constexpr std::string_view PreimageExtensions = ".jpg;.jpeg;.png";
	static constexpr std::string_view FilterName = "TJA Taiko Chart";
	static constexpr std::string_view FilterSpec = "*.tja";

	enum class Encoding : u8 { Unknown, UTF8, ShiftJIS };

	enum class TokenType : u8
	{
		Unknown,

		// NOTE: ...
		EmptyLine,
		// NOTE: // comment
		Comment,
		// NOTE: KEY:VALUE
		KeyColonValue,
		// NOTE: #COMMAND
		HashChartCommand,
		// NOTE: 10101010,
		ChartData,

		Count
	};

	enum class Key : u8
	{
		Unknown,

		// NOTE: Once per file
		Main_Invalid,
		Main_TITLE,
		Main_TITLE_localized,
		Main_SUBTITLE,
		Main_SUBTITLE_localized,
		Main_BPM,
		Main_WAVE,
		Main_PREIMAGE,
		Main_OFFSET,
		Main_DEMOSTART,
		Main_GENRE,
		Main_SCOREMODE,
		Main_MAKER,
		Main_LYRICS,
		Main_SONGVOL,
		Main_SEVOL,
		Main_GAME,
		Main_HEADSCROLL,
		Main_BGIMAGE,
		Main_BGMOVIE,
		Main_MOVIEOFFSET,
		Main_Unknown,

		// NOTE: Once per difficulty course
		Course_Invalid,
		Course_COURSE,
		Course_LEVEL,
		Course_BALLOON,
		Course_SCOREINIT,
		Course_SCOREDIFF,
		Course_BALLOONNOR,
		Course_BALLOONEXP,
		Course_BALLOONMAS,
		Course_STYLE,
		Course_EXPLICIT,
		Course_NOTESDESIGNERs,
		Course_EXAMs,
		Course_GAUGEINCR,
		Course_TOTAL,
		Course_HIDDENBRANCH,
		Course_LIFE,
		Course_SIDE,
		Course_Unknown,

		// NOTE: Chart song notation
		Chart_Invalid,
		Chart_START,
		Chart_END,
		Chart_MEASURE,
		Chart_BPMCHANGE,
		Chart_DELAY,
		Chart_SCROLL,
		Chart_GOGOSTART,
		Chart_GOGOEND,
		Chart_BARLINEOFF,
		Chart_BARLINEON,
		Chart_BRANCHSTART,
		Chart_N,
		Chart_E,
		Chart_M,
		Chart_BRANCHEND,
		Chart_SECTION,
		Chart_LYRIC,
		Chart_LEVELHOLD,
		Chart_BMSCROLL,
		Chart_HBSCROLL,
		Chart_NMSCROLL,
		Chart_BARLINE,
		Chart_GAMETYPE,
		Chart_SENOTECHANGE,
		Chart_NEXTSONG,
		Chart_DIRECTION,
		Chart_SUDDEN,
		Chart_JPOSSCROLL,
		Chart_HISPEED,
		Chart_Unknown,
		Count,

		Main_First = Main_Invalid,
		Main_Last = Main_Unknown,
		Course_First = Course_Invalid,
		Course_Last = Course_Unknown,
		Chart_First = Chart_Invalid,
		Chart_Last = Chart_Unknown,

		KeyColonValue_First = Main_First,
		KeyColonValue_Last = Course_Last,
		HashCommand_First = Chart_First,
		HashCommand_Last = Chart_Last,
	};

	Key GetKeyColonValueTokenKey(std::string_view str);
	Key GetHashCommandTokenKey(std::string_view str);

	b8 IsUnknownKeyColonValue(std::string_view str);
	b8 IsUnknownHashCommand(std::string_view str);

	struct Token
	{
		TokenType Type;
		Key Key;
		i32 LineIndex;
		std::string_view Line;
		std::string_view KeyString;
		std::string_view ValueString;
	};

	constexpr Tempo DefaultTempo = Tempo(120.0f);

	constexpr TimeSignature DefaultTimeSignature = TimeSignature(4, 4);

	enum class DifficultyType : u8
	{
		Easy,
		Normal,
		Hard,
		Oni,
		OniUra,
		Tower,
		Dan,
		Count
	};

	enum class NoteType : u8
	{
		// NOTE: 休符
		None,

		// NOTE: ドン
		Don,
		// NOTE: カツ
		Ka,
		// NOTE: ドン（大）
		DonBig,
		// NOTE: カツ（大）
		KaBig,

		// NOTE: 連打開始
		Start_Drumroll,
		// NOTE: 連打（大）開始
		Start_DrumrollBig,
		// NOTE: ゲキ連打開始
		Start_Balloon,
		// NOTE: 連打終了
		End_BalloonOrDrumroll,
		// NOTE: イモ連打開始
		Start_BaloonSpecial,

		// NOTE: Multiplayer
		DonBigBoth,
		KaBigBoth,
		Hidden,

		// NOTE: OpenTaiko specific notes
		Bomb,
		KaDon,
		Fuse,
		Start_RollClap,
		Start_RollPa,

		Count
	};

	constexpr b8 IsBigNote(NoteType note)
	{
		return
			(note == NoteType::DonBig) || (note == NoteType::KaBig) ||
			(note == NoteType::Start_DrumrollBig) || (note == NoteType::Start_RollClap) || (note == NoteType::Start_BaloonSpecial) ||
			(note == NoteType::DonBigBoth) || (note == NoteType::KaBigBoth);
	}

	enum class ScrollDirection : u8
	{
		FromRight,
		FromAbove,
		FromBelow,
		FromTopRight,
		FromBottomRight,
		FromLeft,
		FromTopLeft,
		FromBottomLeft,
		Count
	};

	enum class BranchCondition : u8
	{
		Roll,
		Precise,
		Score,
		Count
	};

	constexpr char BranchConditionToChar(const BranchCondition& bc) {
		switch (bc) {
			case BranchCondition::Roll:
				return 'r';
			case BranchCondition::Precise:
				return 'p';
			case BranchCondition::Score:
				return 's';
		}
		return 'c'; // For "Copium"
	}

	enum class StyleMode : u8
	{
		Single,
		Double,
		Count
	};

	enum class GaugeIncrementMethod : u8
	{
		Normal,
		Floor,
		Round,
		NotFix,
		Ceiling,
		Count
	};

	enum class ScoreMode : u8
	{
		// NOTE: ドンだフル配点（AC7以前）
		AC2_To_AC7_Oni,
		// NOTE: 旧配点（AC14以前）
		AC1_To_AC14,
		// NOTE: 新配点
		AC15,
		Count
	};

	enum class SongSelectSide : u8
	{
		Normal,
		Ex,
		Both,
		Count
	};

	enum class GameType : u8
	{
		Taiko,
		Konga,
		Count
	};

	constexpr cstr GameTypeName(GameType type) { return type == GameType::Konga ? "Bongo" : "Taiko"; }

	struct ParsedMainMetadata
	{
		std::string TITLE;
		std::map<std::string, std::string> TITLE_localized;
		std::string SUBTITLE;
		std::map<std::string, std::string> SUBTITLE_localized;
		std::string WAVE;
		std::string PREIMAGE;
		// std::string BGIMAGE;
		// std::string BGMOVIE;
		// std::string LYRICS;
		std::string MAKER;
		Tempo BPM = DefaultTempo;
		// f32 HEADSCROLL = 1.0f;
		Time OFFSET = Time::Zero();
		// Time MOVIEOFFSET = Time::Zero();
		Time DEMOSTART = Time::Zero();
		f32 SONGVOL = 1.0f;
		f32 SEVOL = 1.0f;
		// ScoreMode SCOREMODE = ScoreMode::AC1_To_AC14;
		// std::string GENRE;
		// GameType GAME = GameType::Taiko;
		std::map<std::string, std::string> Others;

		struct Other { // stored as other metadata
			std::string BGIMAGE;
			std::string BGMOVIE;
			std::string LYRICS;
			f32 HEADSCROLL = 1.0f;
			Time MOVIEOFFSET = Time::Zero();
			ScoreMode SCOREMODE = ScoreMode::AC1_To_AC14;
			std::string GENRE;
			GameType GAME = GameType::Taiko;
		};
	};

	struct ParsedCourseMetadata
	{
		DifficultyType COURSE = DifficultyType::Oni;
		u8 LEVEL_DECIMALPLACES = 0;
		f64 LEVEL = 1;
		i32 STYLE = 1;
		i32 START_PLAYERSIDE = 0;
		std::vector<i32> BALLOON;
		// std::vector<i32> BALLOON_Normal;
		// std::vector<i32> BALLOON_Expert;
		// std::vector<i32> BALLOON_Master;
		// i32 SCOREINIT = 0;
		// i32 SCOREDIFF = 0;
		// i32 EXPLICIT = 0;
		i32 LIFE = 5;
		SongSelectSide SIDE = SongSelectSide::Both;
		std::string NOTESDESIGNER;
		// std::map<i32, std::string> EXAMs; // 0: EXAMGAUGE
		// GaugeIncrementMethod GAUGEINCR = GaugeIncrementMethod::Normal;
		// i32 TOTAL = 0;
		// i32 HIDDENBRANCH = 0;
		std::map<std::string, std::string> Others;

		struct Other { // stored as other metadata
			std::vector<i32> BALLOON_Normal;
			std::vector<i32> BALLOON_Expert;
			std::vector<i32> BALLOON_Master;
			i32 SCOREINIT = 0;
			i32 SCOREDIFF = 0;
			i32 EXPLICIT = 0;
			std::map<i32, std::string> EXAMs; // 0: EXAMGAUGE
			GaugeIncrementMethod GAUGEINCR = GaugeIncrementMethod::Normal;
			i32 TOTAL = 0;
			i32 HIDDENBRANCH = 0;
		};
	};

	enum class ParsedChartCommandType : u8
	{
		Unknown,

		MeasureNotes,
		MeasureEnd,

		ChangeTimeSignature,
		ChangeTempo,
		ChangeDelay,
		ChangeScrollSpeed,
		ChangeBarLine,

		GoGoStart,
		GoGoEnd,

		BranchStart,
		BranchNormal,
		BranchExpert,
		BranchMaster,
		BranchEnd,
		BranchLevelHold,

		ResetAccuracyValues,
		SetLyricLine,

		BMScroll,
		HBScroll,
		NMScroll,
		SENoteChange,
		SetNextSong,
		ChangeDirection,

		SetSudden,
		SetJPOSScroll,
		ChangeHiSpeed,
		ChangeGameType,

		Count
	};

	struct ParsedChartCommand
	{
		// TODO: Maybe store notes as index + count into single vector (?)
		ParsedChartCommandType Type;
		struct ParamData
		{
			std::string RawLine; // in `#COMMAND value`
			b8 ImplicitEnd = false;
			struct { std::vector<NoteType> Notes; } MeasureNotes;
			struct { TimeSignature Value; } ChangeTimeSignature;
			struct { Tempo Value; } ChangeTempo;
			struct { Time Value; } ChangeDelay;
			struct { Complex Value; } ChangeScrollSpeed;
			struct { i8 Method;  } ChangeScrollType;
			struct { Time Duration; Complex Move; } ChangeJPOSScroll;
			struct { b8 Visible; } ChangeBarLine;
			struct { BranchCondition Condition; i32 RequirementExpert; i32 RequirementMaster; } BranchStart;
			struct { std::string Value; } SetLyricLine;
			struct { i32 Type; } SENoteChange;
			struct { std::string CommaSeparatedList; } SetNextSong;
			struct { ScrollDirection Direction; } ChangeDirection;
			struct { Time AppearanceOffset, MovementOffset; b8 HideRoll; } SetSudden;
			struct { Time Duration; f32 MovementDistance; ScrollDirection Direction; } SetScrollTransition;
			struct { Complex Value; } ChangeHiSpeed;
			struct { GameType Value; } ChangeGameType;
		} Param;
	};

	using SuddenParams = decltype(ParsedChartCommand::ParamData::SetSudden);

	struct SuddenActiveState { b8 ShowActive, MoveActive, MoveDelayVisible, CanHideRollActive, HideRollActive; };
	template <class T>
	constexpr SuddenActiveState GetSuddenActiveState(const T& param) {
		b8 isShowActive = !(isinf(param.AppearanceOffset.Seconds) && param.AppearanceOffset.Seconds > 0);
		b8 isMoveActive = !(isinf(param.MovementOffset.Seconds) && param.MovementOffset.Seconds > 0);
		b8 isMoveDelayVisible = (param.MovementOffset < param.AppearanceOffset);
		b8 canHideRollActive = (isShowActive && !isMoveActive);
		b8 isHideRollActive = (canHideRollActive && param.HideRoll);
		return { isShowActive, isMoveActive, isMoveDelayVisible, canHideRollActive, isHideRollActive };
	}

	constexpr SuddenParams ToLogicalTime(const SuddenParams& param) {
		constexpr auto toLogicalSuddenDuration = [](auto time)
		{
			return ((int)(time * 1000) == 0) ? std::numeric_limits<decltype(time)>::infinity() : time;
		};
		return {
			Time::FromSec(toLogicalSuddenDuration(param.AppearanceOffset.Seconds)),
			Time::FromSec(toLogicalSuddenDuration(param.MovementOffset.Seconds)),
			((int)(param.AppearanceOffset.Seconds * 1000) != 0 && (int)(1000 * param.MovementOffset.Seconds) == 0),
		};
	}

	constexpr SuddenParams ToTJATime(const SuddenParams& param) {
		constexpr auto toTJASuddenDuration = [](const Time& time)
		{
			return (isinf(time.Seconds) && time.Seconds > 0) ? Time::Zero()
				: abs(time.Seconds) < 0.001 ? Time::FromSec(0.001) // minimum value not treat as 0 by TJAP2PC & TJAP3
				: time;
		};
		auto state = GetSuddenActiveState(param);
		return {
			toTJASuddenDuration(param.AppearanceOffset),
			(state.CanHideRollActive && !state.HideRollActive) ? param.MovementOffset /* inf */ : toTJASuddenDuration(param.MovementOffset),
		};
	}

	struct ParsedCourse
	{
		ParsedCourseMetadata Metadata;
		std::vector<ParsedChartCommand> ChartCommands;
		size_t BeforeStart = 0;
		b8 HasChart;
	};

	struct ParsedTJA
	{
		ParsedMainMetadata Metadata;
		std::vector<ParsedCourse> Courses;

		// NOTE: Only for internal use within PeepoDrumKit. TJAs that have been exported with this special comment marker
		//		 are assumed to only make use of known and supported features that can be safely converted without having to worry about potential data loss
		b8 HasPeepoDrumKitComment = false;
		Date PeepoDrumKitCommentDate = {};
	};

	std::vector<std::string_view> SplitLines(std::string_view fileContent);

	// NOTE: Designed to never fail, invalid input data just means a different arrangements of (unknown / bad) tokens
	std::vector<Token> TokenizeLines(const std::vector<std::string_view>& lines);

	struct ErrorList
	{
		// TODO: Have error enum type instead + std::string_view of the offending data (?)
		struct ErrorLine { i32 LineIndex; std::string Description; };
		std::vector<ErrorLine> Errors;

		inline void Push(i32 lineIndex, cstr fmt, ...)
		{
			char buffer[0xFF];
			va_list args;
			va_start(args, fmt);
			Errors.push_back(ErrorLine { lineIndex, std::string(buffer, vsprintf_s(buffer, fmt, args)) });
			va_end(args);
		}
		inline void Clear() { Errors.clear(); }
	};

	ParsedTJA ParseTokens(const std::vector<Token>& tokens, ErrorList& outErrors);

	void ConvertParsedToText(const ParsedTJA& inContent, std::string& out, Encoding encoding);

	struct ConvertedNote
	{
		Beat TimeWithinMeasure;
		NoteType Type;
		// TODO: Also need to store balloon pop counts
		// i16 BalloonPopCount;
	};

	struct ConvertedTempoChange
	{
		Beat TimeWithinMeasure;
		Tempo Tempo;
	};

	struct ConvertedHiSpeedChange
	{
		Beat TimeWithinMeasure;
		Complex HiSpeed;
	};

	struct ConvertedDelayChange
	{
		Beat TimeWithinMeasure;
		Time Delay;
	};

	struct ConvertedScrollChange
	{
		Beat TimeWithinMeasure;
		Complex ScrollSpeed;
	};

	struct ConvertedBarLineChange
	{
		Beat TimeWithinMeasure;
		b8 Visibile;
	};

	struct ConvertedLyricChange
	{
		Beat TimeWithinMeasure;
		std::string Lyric;
	};

	struct ConvertedGoGoChange
	{
		Beat TimeWithinMeasure;
		b8 IsGogo;
	};

	struct ConvertedGameTypeChange
	{
		Beat TimeWithinMeasure;
		GameType Type;
	};

	struct ConvertedScrollType
	{
		Beat TimeWithinMeasure;
		i8 Method;
	};

	struct ConvertedSudden
	{
		Beat TimeWithinMeasure;
		Time AppearanceOffset;
		Time MovementOffset;
		b8 HideRoll;
	};

	struct ConvertedJPOSScroll
	{
		Beat TimeWithinMeasure;
		Complex Move;
		f32 Duration;
	};

	// Preserve the source measure subdivision and the order of commands sharing a beat.
	struct MeasureLayout
	{
		Beat Start, Duration;
		size_t Subdivs = 0;
		std::vector<std::pair<Beat, ParsedChartCommandType>> Order;
		struct Meter { Beat Offset; TimeSignature Value; std::string Text; }; // actual beat is Start + Offset; Text is `N/D`
		std::vector<Meter> Meters;
	};

	struct ConvertedMeasure
	{
		Beat StartTime;
		TimeSignature TimeSignature; // internal effective #MEASURE; all actual #MEASUREs are in Layout.Meters
		std::vector<ConvertedNote> Notes;
		std::vector<ConvertedTempoChange> TempoChanges;
		std::vector<ConvertedHiSpeedChange> HiSpeedChanges;
		std::vector<ConvertedDelayChange> DelayChanges;
		std::vector<ConvertedScrollChange> ScrollChanges;
		std::vector<ConvertedScrollType> ScrollTypes;
		std::vector<ConvertedGameTypeChange> GameTypeChanges;
		std::vector<ConvertedSudden> SuddenChanges;
		std::vector<ConvertedJPOSScroll> JPOSScrollChanges;
		// BUG: Can't actually change inbetween measures..?
		std::vector<ConvertedBarLineChange> BarLineChanges;
		std::vector<ConvertedLyricChange> LyricChanges;
		std::vector<ConvertedGoGoChange> GoGoChanges;
		std::vector<std::pair<Beat, ParsedChartCommand>> ExtraCommands;
		MeasureLayout Layout;
		bool EndOnly = false;
	};

	struct ConvertedGoGoRange
	{
		Beat StartTime;
		Beat EndTime;
		b8 ImplicitEnd = false;
	};

	// TODO: Handle multi player tracks and branches ?!
	// TODO: Should probably also rewrite SortedTempoMap for taiko to not be combined but instead have separate TempoMap, TimeSignatureChanges, ScrollSpeedChanges, etc.
	// TODO: Have one TempoMap per branch then for each note have a flag for which branches it applies to (?)
	struct ConvertedCourse
	{
		// TODO: Restructure this to not duplicate main metadata for each course
		ParsedMainMetadata MainMetadata;
		ParsedCourseMetadata CourseMetadata;

		std::vector<ConvertedMeasure> Measures; // stores first measure start and all measure ends
		std::vector<ConvertedGoGoRange> GoGoRanges;
	};

	struct ErrorBeat {
		std::string Message;
		Beat Beat = Beat::OpenEnd();
	};

	bool ConvertConvertedMeasuresToParsedCommands(const std::vector<TJA::ConvertedMeasure>& inMeasures, std::vector<TJA::ParsedChartCommand>& outCommands, ErrorBeat* error = nullptr, std::vector<ErrorBeat>* warnings = nullptr);

	ConvertedCourse ConvertParsedToConvertedCourse(const ParsedTJA& inContent, const ParsedCourse& inCourse);
}
