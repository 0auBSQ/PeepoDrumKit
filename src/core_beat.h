#pragma once
#include "core_types.h"
#include <vector>
#include <algorithm>
#include <functional>
#include <numeric>

// Musical units are quarter notes. The all-zero representation is 0/1 so the
// editor's zero-initialized event unions can continue to copy Beat by value.
struct Beat
{
	static constexpr i32 LegacyTicksPerBeat = 10080;
	Beat() = default;
	static constexpr Beat Zero() { return { 0, 0 }; }
	static constexpr Beat FromBeats(i64 beats) { return { beats, 0 }; }
	static constexpr Beat FromBars(i32 bars, i32 beatsPerBar = 4) { return FromBeats(i64(bars) * beatsPerBar); }
	static Beat FromFraction(i64 numerator, i64 denominator);
	static Beat FromTicks(i32 ticks) { return FromFraction(ticks, LegacyTicksPerBeat); }
	static Beat FromBeatsFraction(f64 value);
	static constexpr Beat OpenEnd() { return { 1, -1 }; }
	constexpr bool IsOpenEnd() const { return DenMinusOne == -1; }
	constexpr bool IsLarge() const { return DenMinusOne == -2; }
	f64 BeatsFraction() const;
	std::string ToString(b8 withWholePart = false, b8 withFractionValue = false) const;
	static bool TryParse(std::string_view text, Beat& out, i32 legacyTicksPerBeat = LegacyTicksPerBeat);
	// The normalized components are available directly for small fractions only.
	constexpr i64 Numerator() const { assert(DenMinusOne >= 0); return Num; }
	constexpr i64 Denominator() const { assert(DenMinusOne >= 0); return DenMinusOne + 1; }

	constexpr bool operator==(Beat other) const { return Num == other.Num && DenMinusOne == other.DenMinusOne; }
	constexpr bool operator!=(Beat other) const { return !(*this == other); }
	bool operator<(Beat other) const;
	bool operator>(Beat other) const { return other < *this; }
	bool operator<=(Beat other) const { return !(other < *this); }
	bool operator>=(Beat other) const { return !(*this < other); }
	Beat operator+(Beat other) const;
	Beat operator-(Beat other) const;

	Beat operator*(i64 factor) const;
	Beat operator/(i64 divisor) const;
	// ensure the integer version is called
	template <typename I, typename = std::enable_if_t<std::is_integral_v<I> && !expect_type_v<I, i64>>>
	Beat operator*(I factor) const { return *this * i64{ factor }; }
	template <typename I, typename = std::enable_if_t<std::is_integral_v<I> && !expect_type_v<I, i64>>>
	Beat operator/(I divisor) const { return *this / i64{ divisor }; }
	// can lost precision; prevent being implicitly called
	Beat operator*(f64 factor) const = delete;
	Beat operator/(f64 divisor) const = delete;

	Beat RatioTo(Beat other) const;
	i32 operator/(Beat other) const;
	Beat operator%(Beat other) const;
	Beat& operator+=(Beat other) { return *this = *this + other; }
	Beat& operator-=(Beat other) { return *this = *this - other; }
	Beat& operator*=(i64 factor) { return *this = *this * factor; }
	Beat& operator/=(i64 divisor) { return *this = *this / divisor; }
	Beat& operator%=(Beat other) { return *this = *this % other; }
	Beat operator+() const { return *this; }
	Beat operator-() const;
private:
	constexpr Beat(i64 n, i64 dMinusOne) : Num(n), DenMinusOne(dMinusOne) {}
	i64 Num, DenMinusOne;
	friend struct LargeBeat;
};
static_assert(std::is_trivially_copyable_v<Beat>);

inline Beat abs(Beat beat) { return beat < Beat::Zero() ? -beat : beat; }
inline Beat operator*(i64 v, Beat beat) { return beat * v; }
// Least common multiple of reduced subdivision denominators. On string size overflow, return zero and the exact count.
size_t MinSubdivisions(const std::vector<Beat>& positions, std::string& exact);

std::tuple<Beat, i64> FloorBeatToGridWithIdx(Beat beat, Beat grid);
std::tuple<Beat, i64> RoundBeatToGridWithIdx(Beat beat, Beat grid);
std::tuple<Beat, i64> CeilBeatToGridWithIdx(Beat beat, Beat grid);

inline Beat IdxGridToBeat(i64 idxGrid, Beat grid) { return idxGrid * grid; }
inline Beat FloorBeatToGrid(Beat beat, Beat grid) { return std::get<Beat>(FloorBeatToGridWithIdx(beat, grid)); }
inline Beat RoundBeatToGrid(Beat beat, Beat grid) { return std::get<Beat>(RoundBeatToGridWithIdx(beat, grid)); }
inline Beat CeilBeatToGrid(Beat beat, Beat grid) { return std::get<Beat>(CeilBeatToGridWithIdx(beat, grid)); }

// This is a UI limit, independent of the precision of imported or edited beats.
constexpr i32 MaxGridBarDivision = 40320;
constexpr b8 IsValidGridBarDivision(i32 division) { return division >= 1 && division <= MaxGridBarDivision; }
inline Beat GetGridBeatSnap(i32 gridBarDivision) { return Beat::FromFraction(4, std::clamp(gridBarDivision, 1, MaxGridBarDivision)); }

constexpr i64 GetBarDivision(i64 gridBarNumerator, i64 gridBarDenorminator)
{
	if (gridBarDenorminator < 0)
		gridBarDenorminator = -gridBarDenorminator;
	const auto gcd = std::gcd(gridBarNumerator, gridBarDenorminator);
	return gcd ? gridBarDenorminator / gcd : gridBarDenorminator;
}

constexpr b8 IsWholeBarDivision(i64 gridBarDivision) { return (gridBarDivision == 1); }
constexpr b8 IsWholeBarDivision(i64 gridBarNumerator, i64 gridBarDenorminator) { return GetBarDivision(gridBarNumerator, gridBarDenorminator) == 1; }
b8 IsWholeBarDivision(Beat beat);

template <i64 N>
constexpr b8 IsTupletBarDivision(i64 gridBarDivision) { return (gridBarDivision % N == 0); }
template <i64 N>
constexpr b8 IsTupletBarDivision(i64 gridBarNumerator, i64 gridBarDenorminator) { return GetBarDivision(gridBarNumerator, gridBarDenorminator) % N == 0; }
b8 IsTupletBarDivision(Beat beat, i64 n);
template <i64 N>
constexpr b8 IsTupletBarDivision(Beat beat) { return IsTupletBarDivision(beat, N); }

struct Tempo
{
	f32 BPM = 0.0f;

	constexpr Tempo() = default;
	constexpr explicit Tempo(f32 bpm) : BPM(bpm) {}
};

constexpr f32 MinAbsSafeBPM = 60.0f / I32Max;
constexpr Tempo SafetyCheckTempo(Tempo v) { return (v.BPM < 0) ? Tempo(ClampTop(v.BPM, -MinAbsSafeBPM)) : Tempo(ClampBot(v.BPM, MinAbsSafeBPM)); }

struct TimeSignature
{
	i32 Numerator = 4;
	i32 Denominator = 4;

	constexpr TimeSignature() = default;
	constexpr TimeSignature(i32 numerator, i32 denominator) : Numerator(numerator), Denominator(denominator) {}
	static TimeSignature FromDuration(Beat beats, i32 sign = 1);

	constexpr i32 GetBeatsPerBar() const { return Numerator; }
	Beat GetDurationPerBeat() const { return Beat::FromFraction(4, Denominator); }
	Beat GetDurationPerBar() const { return Beat::FromFraction(4LL * Numerator, Denominator); }

	constexpr size_t size() const { return 2; }
	constexpr i32* data() { return &Numerator; }
	constexpr const i32* data() const { return &Numerator; }
	constexpr b8 operator==(const TimeSignature& other) const { return (Numerator == other.Numerator) && (Denominator == other.Denominator); }
	constexpr b8 operator!=(const TimeSignature& other) const { return (Numerator != other.Numerator) || (Denominator != other.Denominator); }
	constexpr i32 operator[](size_t index) const { return (&Numerator)[index]; }
	constexpr i32& operator[](size_t index) { return (&Numerator)[index]; }

	friend constexpr i32 Sign(const TimeSignature& value) { return ::Sign(value.Numerator) * ((value.Denominator < 0) ? -1 : 1); }

	constexpr i32 Compare(const TimeSignature& other) const
	{
		if (*this == other)
			return 0;
		if (Sign(*this) != Sign(other))
			return Sign(*this) - Sign(other);

		const i64 left = i64(Numerator) * other.Denominator;
		const i64 right = i64(other.Numerator) * Denominator;
		const i32 order = (left > right) - (left < right);
		return (Denominator < 0) != (other.Denominator < 0) ? -order : order;
	}
	constexpr b8 operator<=(const TimeSignature& other) const { return Compare(other) <= 0; }
	constexpr b8 operator>=(const TimeSignature& other) const { return Compare(other) >= 0; }
	constexpr b8 operator<(const TimeSignature& other) const { return Compare(other) < 0; }
	constexpr b8 operator>(const TimeSignature& other) const { return Compare(other) > 0; }

	constexpr TimeSignature GetSimplified(i32 denomTarget = 0) const& { return TimeSignature(*this).GetSimplified(denomTarget); }
	constexpr TimeSignature GetSimplified(i32 denomTarget = 0) && { Simplify(denomTarget); return *this; }
	constexpr void Simplify(i32 denomTarget = 0)
	{
		if (Denominator == 0)
			return;
		auto gcd = std::gcd(Numerator, Denominator);
		Numerator /= gcd;
		Denominator /= gcd;
		if (Numerator == 0 && denomTarget != 0) { // just use target denominator
			Denominator = denomTarget;
		} else if ((denomTarget != 0) && (denomTarget % Denominator == 0) && (abs(denomTarget / Denominator) < abs(I32Max / Numerator))) { // scale to target denominator if possible
			Numerator *= denomTarget / Denominator;
			Denominator = denomTarget;
		} else if ((Denominator < 0) != (denomTarget < 0)) { // scale to non-negative denominator
			Numerator *= -1;
			Denominator *= -1;
		}
	}

	constexpr TimeSignature operator+(const TimeSignature& other) const
	{
		auto thisSim = GetSimplified(), otherSim = other.GetSimplified();
		i32 denom = std::lcm(thisSim.Denominator, otherSim.Denominator);
		i32 factorThis = denom / thisSim.Denominator;
		i32 factorOther = denom / otherSim.Denominator;
		return TimeSignature(factorThis * thisSim.Numerator + factorOther * otherSim.Numerator, denom)
			.GetSimplified(std::min(abs(Denominator), abs(other.Denominator)));
	}
	constexpr TimeSignature operator-(const TimeSignature& other) const { return *this + -other; }

	constexpr TimeSignature operator*(const TimeSignature& other) const
	{
		auto thisSim = GetSimplified(), otherSim = other.GetSimplified();
		return TimeSignature(thisSim.Numerator * otherSim.Numerator, thisSim.Denominator * otherSim.Denominator)
			.GetSimplified(std::min(abs(Denominator), abs(other.Denominator)));
	}
	constexpr TimeSignature operator/(const TimeSignature& other) const { return *this * TimeSignature(other.Denominator, other.Numerator); }
	constexpr TimeSignature operator*(const i32 rate) const { return *this * TimeSignature(rate, 1); }
	constexpr TimeSignature operator/(const i32 rate) const { return *this * TimeSignature(1, rate); }

	constexpr TimeSignature operator+() const { return *this; }
	constexpr TimeSignature operator-() const { return { -Numerator, Denominator }; }

	std::string ToString() const { return std::to_string(Numerator) + '/' + std::to_string(Denominator); }
};

template <typename T, std::enable_if_t<!expect_type_v<T, TimeSignature>, bool> = true>
constexpr auto operator*(T&& v, TimeSignature signature) { return signature * v; }
constexpr b8 IsTimeSignatureSupported(TimeSignature v) { return v.Numerator != 0 && v.Numerator != I32Min && v.Denominator != 0 && v.Denominator != I32Min; }
constexpr TimeSignature MinAbsSafeTimeSignature = { 1, MaxGridBarDivision };
constexpr TimeSignature SafetyCheckTimeSignature(TimeSignature v) { return (Sign(v) < 0) ? TimeSignature(ClampTop(v, -MinAbsSafeTimeSignature)) : TimeSignature(ClampBot(v, MinAbsSafeTimeSignature)); }

constexpr b8 IsWholeBarDivision(TimeSignature gridBarSignature) { return gridBarSignature.GetSimplified().Denominator == 1; }
template <i32 N>
constexpr b8 IsTupletBarDivision(TimeSignature gridBarSignature) { return gridBarSignature.GetSimplified().Denominator % N == 0; }

// NOTE: Defined within PeepoDrumKit for making the Get/SetBeat() and other access functions accessible
namespace PeepoDrumKit {
	struct TempoChange
	{
		constexpr TempoChange() = default;
		constexpr TempoChange(Beat beat, Tempo tempo) : Beat(beat), Tempo(tempo) {}

		Beat Beat = {};
		Tempo Tempo = {};
		b8 IsSelected = false;
	};

	struct HiSpeedChange
	{
		constexpr HiSpeedChange() = default;
		constexpr HiSpeedChange(Beat beat, Complex hiSpeed) : Beat(beat), HiSpeed(hiSpeed) {}

		Beat Beat = {};
		Complex HiSpeed = {};
		b8 IsSelected = false;
	};

	struct TimeSignatureChange
	{
		TimeSignatureChange() = default;
		TimeSignatureChange(Beat beat, TimeSignature signature, std::string strSignature = "")
			: Beat(beat), Signature(signature), StrSignature(strSignature)
		{ }

		Beat Beat = {};
		TimeSignature Signature = {};
		std::string StrSignature = {};
		b8 IsSelected = false;
	};
}

template <b8 FindTouch = true, b8 Find0LensTouch = true, b8 Find0LenTouchStart = false, b8 Find0LenTouchEnd = false>
bool CheckNoOverlappingBeat(Beat lastStart, Beat lastEnd, Beat nextStart, Beat nextEnd);

static auto GetCheckNoOverlappingBeat(b8 findTouch = true, b8 find0LensTouch = true, b8 find0LenTouchStart = false, b8 find0LenTouchEnd = false) -> bool(*)(Beat lastStart, Beat lastEnd, Beat nextStart, Beat nextEnd);

// NOTICE: use the template version if no arguments
static inline bool CheckNoOverlappingBeat(Beat lastStart, Beat lastEnd, Beat nextStart, Beat nextEnd, b8 findTouch, b8 find0LensTouch = true, b8 find0LenTouchStart = false, b8 find0LenTouchEnd = false)
{
	return GetCheckNoOverlappingBeat(findTouch, find0LensTouch, find0LenTouchStart, find0LenTouchEnd)(lastStart, lastEnd, nextStart, nextEnd);
}

using PeepoDrumKit::TempoChange;
using PeepoDrumKit::HiSpeedChange;
using PeepoDrumKit::TimeSignatureChange;

template <typename T>
struct BeatSortedList
{
	using value_type = T;

	std::vector<T> Sorted;

public:
	using const_iterator = typename std::vector<T>::const_iterator;
	using HeadAtAfterType = std::tuple<const_iterator, const_iterator, const_iterator>;
	HeadAtAfterType GetHeadAtAfter(Beat beat, std::optional<const_iterator> start = std::nullopt, std::optional<const_iterator> end = std::nullopt) const;

	template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest = false> T* TryFindNearestFromBeat(Beat beat, std::optional<const_iterator> start = std::nullopt, std::optional<const_iterator> end = std::nullopt)
	{
		return const_cast<T*>(static_cast<const BeatSortedList<T>*>(this)->TryFindNearestFromBeat<UseBefore, UseExact, UseAfter, PreferLatest>(beat, start, end));
	}
	template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest = false> const T* TryFindNearestFromBeat(Beat beat, std::optional<const_iterator> start = std::nullopt, std::optional<const_iterator> end = std::nullopt) const;

	template <b8 Inclusive = true, b8 PreferLatest = true>
	T* TryFindLastAtBeat(Beat beat) { return TryFindNearestFromBeat<true, Inclusive, false, PreferLatest>(beat); }
	template <b8 Inclusive = true, b8 PreferLatest = false>
	T* TryFindNextAtBeat(Beat beat) { return TryFindNearestFromBeat<false, Inclusive, true, PreferLatest>(beat); }
	template <b8 PreferLatest = false>
	T* TryFindExactAtBeat(Beat beat) { return TryFindNearestFromBeat<false, true, false, PreferLatest>(beat); }

	template <b8 Inclusive = true, b8 PreferLatest = true>
	const T* TryFindLastAtBeat(Beat beat) const { return TryFindNearestFromBeat<true, Inclusive, false, PreferLatest>(beat); }
	template <b8 Inclusive = true, b8 PreferLatest = false>
	const T* TryFindNextAtBeat(Beat beat) const { return TryFindNearestFromBeat<false, Inclusive, true, PreferLatest>(beat); }
	template <b8 PreferLatest = false>
	const T* TryFindExactAtBeat(Beat beat) const { return TryFindNearestFromBeat<false, true, false, PreferLatest>(beat); }

	// NOTE: Inclusive check to be used for long notes (which must have spacing after the tail piece) and single point intersection tests (such as with a cursor)
	T* TryFindOverlappingBeat(Beat beatStart, Beat beatEnd, b8 findTouch = true, b8 find0LensTouch = true, b8 find0LenTouchStart = false, b8 find0LenTouchEnd = false);
	const T* TryFindOverlappingBeat(Beat beatStart, Beat beatEnd, b8 findTouch = true, b8 find0LensTouch = true, b8 find0LenTouchStart = false, b8 find0LenTouchEnd = false) const;
	// bypass sanity check, for untrusted inputs
	T* TryFindOverlappingBeatUntrusted(Beat beatStart, Beat beatEnd, b8 findTouch = true, b8 find0LensTouch = true, b8 find0LenTouchStart = false, b8 find0LenTouchEnd = false);
	const T* TryFindOverlappingBeatUntrusted(Beat beatStart, Beat beatEnd, b8 findTouch = true, b8 find0LensTouch = true, b8 find0LenTouchStart = false, b8 find0LenTouchEnd = false) const;

	// return the to-insert index
	template <typename Func> size_t InsertOrFunc(const T& valueToInsert, Func funcExist);
	// return { the to-insert index, is inserted }
	std::pair<size_t, b8> InsertOrIgnore(const T& valueToInsert);
	// return the insertion or update index
	size_t InsertOrUpdate(const T& valueToInsertOrUpdate);

	void RemoveAtBeat(Beat beatToFindAndRemove);
	void RemoveAtIndex(size_t indexToRemove);

	int CountIf(std::function<bool(const T&)> predicate) const { return std::count_if(Sorted.begin(), Sorted.end(), predicate); }
	std::vector<T> Filter(std::function<bool(const T&)> predicate) const {
		std::vector<T> result;
		std::copy_if(Sorted.begin(), Sorted.end(), std::back_inserter(result), predicate);
		return result;
	}

	inline b8 empty() const { return Sorted.empty(); }
	inline auto begin() { return Sorted.begin(); }
	inline auto end() { return Sorted.end(); }
	inline auto begin() const { return Sorted.begin(); }
	inline auto end() const { return Sorted.end(); }
	inline T* data() { return Sorted.data(); }
	inline const T* data() const { return Sorted.data(); }
	inline size_t size() const { return Sorted.size(); }
	inline T& operator[](size_t index) { return Sorted[index]; }
	inline const T& operator[](size_t index) const { return Sorted[index]; }
};

template <typename T>
struct BeatSortedForwardIterator
{
	size_t LastIndex = 0;

	const T* Next(const BeatSortedList<T>& sortedList, Beat nextBeat);
	inline T* Next(BeatSortedList<T>& sortedList, Beat nextBeat) { return const_cast<T*>(Next(std::as_const(sortedList), nextBeat)); }
};

struct TempoMapAccessor
{
	// One anchor per distinct change beat. The last segment is open-ended.
	struct Segment
	{
		Beat Start;
		Time StartTime;
		ComplexF64 StartHBScrollBeat;
		Time TimePerBeat;
		ComplexF64 HBScrollBeatPerSec;

		Time BeatToTime(Beat beat) const;
		Beat TimeToBeat(Time time) const;
		ComplexF64 ToHBScrollBeat(Beat beat, Time time) const;
	};
	std::vector<Segment> Segments;
	std::vector<size_t> TimeDirectionStarts;
	std::tuple<const Segment&, const Segment*> SegmentAtAndAfter(Beat beat) const; // returns { first, nullptr } before first
	const Segment& SegmentAt(Beat beat) const { return std::get<0>(SegmentAtAndAfter(beat)); }
	Time BeatToTime(Beat beat) const;
	Beat TimeToBeat(Time time, bool truncTo0 = false) const;
	ComplexF64 ToHBScrollBeat(Beat beat, Time time) const;

	void Rebuild(const TempoChange* tempoChanges, size_t tempoCount, const HiSpeedChange* hiSpeedChanges, size_t hiSpeedCount, const TimeSignatureChange* signatureChanges, size_t signatureCount);
};

// NOTE: Used when no other tempo / time signature change is defined (empty list or pre-first beat)
constexpr Tempo FallbackTempo = Tempo(120.0f);
constexpr Complex FallbackHiSpeed = Complex(1, 0);
constexpr TimeSignature FallbackTimeSignature = TimeSignature(4, 4);

using SortedTempoChangesList = BeatSortedList<TempoChange>;
using SortedHiSpeedChangesList = BeatSortedList<HiSpeedChange>;
using SortedSignatureChangesList = BeatSortedList<TimeSignatureChange>;

struct SortedTempoMap
{
	// NOTE: These must always remain sorted and only have changes with (Beat >= 0)
	SortedTempoChangesList Tempo;
	SortedHiSpeedChangesList HiSpeed;
	SortedSignatureChangesList Signature;
	TempoMapAccessor Accessor;

public:
	inline SortedTempoMap() { RebuildAccessor(); }

	// NOTE: Must manually be called every time a TempoChange has been edited otherwise Beat <-> Time conversions will be incorrect
	inline void RebuildAccessor() { Accessor.Rebuild(Tempo.data(), Tempo.size(), HiSpeed.data(), HiSpeed.size(), Signature.data(), Signature.size()); }
	inline Time BeatToTime(Beat beat) const { return Accessor.BeatToTime(beat); }
	inline Beat TimeToBeat(Time time) const { return TimeToBeat(time, false); }
	inline Beat TimeToBeat(Time time, bool truncTo0) const { return Accessor.TimeToBeat(time, truncTo0); }
	inline ComplexF64 ToHBScrollBeat(Beat beat, Time time) const { return Accessor.ToHBScrollBeat(beat, time); }

	struct ForEachBeatBarData { TimeSignature Signature; Beat Beat; i32 BarIndex; b8 IsBar; };

	// `ControlFlow::ContinueFromNext` goes to the next bar
	template <typename Func>
	inline ControlFlow ForEachBeatBar(Func perBeatBarFunc) const
	{
		BeatSortedForwardIterator<TimeSignatureChange> signatureChangeIt {};
		Beat beatIt = {};

		for (i32 barIndex = 0; /*barIndex < MAX_BAR_COUNT*/; barIndex++)
		{
			const TimeSignatureChange* thisChange = signatureChangeIt.Next(Signature, beatIt);
			TimeSignature thisSignature = (thisChange == nullptr) ? FallbackTimeSignature : thisChange->Signature;
			if (!IsTimeSignatureSupported(thisSignature)) thisSignature = FallbackTimeSignature;

			const Beat durationPerBar = abs(thisSignature.GetDurationPerBar());
			if (auto flow = perBeatBarFunc(ForEachBeatBarData{ thisSignature, beatIt, barIndex, true }); flow == ControlFlow::Return) {
				return ControlFlow::Return;
			} else if (flow == ControlFlow::Break) {
				break;
			} else if (flow == ControlFlow::ContinueFromNext) {
				beatIt += durationPerBar;
				continue;
			}

			const i32 beatsPerBar = abs(thisSignature.GetBeatsPerBar());
			const Beat durationPerBeat = abs(thisSignature.GetDurationPerBeat());
			Beat beatWithinBar = beatIt;
			for (i32 beatIndexWithinBar = 1; beatIndexWithinBar < beatsPerBar; beatIndexWithinBar++)
			{
				beatWithinBar += durationPerBeat;
				if (auto flow = perBeatBarFunc(ForEachBeatBarData{ thisSignature, beatWithinBar, barIndex, false }); flow == ControlFlow::Return)
					return ControlFlow::Return;
				else if (flow == ControlFlow::ContinueFromNext)
					break;
				else if (flow == ControlFlow::Break)
					return ControlFlow::Fallthrough;
			}
			beatIt += durationPerBar;
		}
		return ControlFlow::Fallthrough;
	}
};

template <typename T>
typename BeatSortedList<T>::HeadAtAfterType BeatSortedList<T>::GetHeadAtAfter(Beat beat, std::optional<typename std::vector<T>::const_iterator> start, std::optional<typename std::vector<T>::const_iterator> end) const
{
	// binary search
	if (!start.has_value())
		start = std::begin(Sorted);
	if (!end.has_value())
		end = std::end(Sorted);
	auto head = start.value();
	if (head == end.value()) // empty
		return { head, head, head };
	T target = *head; // copy to ensure a valid value
	SetBeat(beat, target);
	auto [atOrAfter, after] = std::equal_range(head, end.value(), target, [](const T& lhs, const T& rhs) { return GetBeat(lhs) < GetBeat(rhs); });
	return { head, atOrAfter, after };
}

template <typename T> template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest>
const T* BeatSortedList<T>::TryFindNearestFromBeat(Beat beat, std::optional<typename std::vector<T>::const_iterator> start, std::optional<typename std::vector<T>::const_iterator> end) const
{
	// binary search
	auto [head, atOrAfter, after] = GetHeadAtAfter(beat, start, end);

	if constexpr (UseExact) {
		if (atOrAfter != after) { // found exact
			if constexpr (PreferLatest)
				return std::addressof(*(after - 1));
			else
				return std::addressof(*atOrAfter);
		}
	}
	if constexpr (!(UseBefore || UseAfter))
		return nullptr;

	const T* ptrBefore = nullptr;
	if constexpr (UseBefore) {
		if (atOrAfter != head) { // before-element exists
			if constexpr (PreferLatest) {
				ptrBefore = std::addressof(*(atOrAfter - 1));
			}
			else { // first at the beat of before-element
				auto [headBefore, atOrAfterBefore, afterBefore] = GetHeadAtAfter(GetBeat(*(atOrAfter - 1)), start, end);
				ptrBefore = std::addressof(*atOrAfterBefore);
			}
		}
	}
	if constexpr (!UseAfter)
		return ptrBefore;

	const T* ptrAfter = nullptr;
	if constexpr (UseAfter) {
		if (after != std::cend(Sorted)) { // after-element exists
			if constexpr (PreferLatest) { // last at the beat of after-element
				auto [headAfter, atOrAfterAfter, afterAfter] = GetHeadAtAfter(GetBeat(after), start, end);
				ptrAfter = std::addressof(*(afterAfter - 1));
			} else {
				ptrAfter = std::addressof(*after);
			}
		}
	}
	if constexpr (!UseBefore)
		return ptrAfter;

	// use existing
	if (!(ptrBefore && ptrAfter))
		return ptrBefore ? ptrBefore : ptrAfter;

	// use nearest
	Beat distanceBefore = beat - GetBeat(*ptrBefore);
	Beat distanceAfter = GetBeat(*ptrAfter) - beat;
	if (distanceBefore != distanceAfter)
		return (distanceBefore < distanceAfter) ? ptrBefore : ptrAfter;

	// use preferred
	if constexpr (PreferLatest)
		return ptrAfter;
	else
		return ptrBefore;
}

template <typename T>
inline const T* BeatSortedForwardIterator<T>::Next(const BeatSortedList<T>& sortedList, Beat nextBeat)
{
	const T* next = nullptr;
	size_t tries = sortedList.size(); // ensure O(log(n)) steps
	for (size_t i = LastIndex; i < sortedList.size() && (tries >>= 1); i++)
	{
		if (Beat beat = GetBeat(sortedList[i]); beat <= nextBeat)
			next = &sortedList[i];
		else if (beat > nextBeat)
			break;
	}
	if (!tries)
		next = sortedList.TryFindNearestFromBeat<true, true, false, true>(nextBeat, std::begin(sortedList.Sorted) + LastIndex);

	if (next != nullptr)
		LastIndex = ArrayItToIndex(next, &sortedList[0]);
	return next;
}

// overlapping contacting edge:
// * FindTouch: [a][b], |[b], [a]|, ||
// * Find0LensTouch: ||
// * Find0LenTouchStart: |[b], ||
// * Find0LenTouchEnd: [a]|, ||
template <b8 FindTouch, b8 Find0LensTouch, b8 Find0LenTouchStart, b8 Find0LenTouchEnd>
bool CheckNoOverlappingBeat(Beat lastStart, Beat lastEnd, Beat nextStart, Beat nextEnd)
{
	if constexpr (!Find0LensTouch && (Find0LenTouchStart || Find0LenTouchEnd)) // Find0LenTouchStart/End includes Find0LensTouch
		return CheckNoOverlappingBeat<FindTouch, true, Find0LenTouchStart, Find0LenTouchEnd>(lastStart, lastEnd, nextStart, nextEnd);

	if constexpr (FindTouch)
		return lastEnd < nextStart;
	if (!(lastEnd <= nextStart)) // check inner overlapping
		return false;

	if constexpr (!Find0LensTouch)
		return true;

	b8 resStart = true;
	if constexpr (Find0LenTouchStart || !Find0LenTouchEnd)
		resStart = (lastStart < nextStart); // rejects |[b], ||
	b8 resEnd = true;
	if constexpr (!Find0LenTouchStart || Find0LenTouchEnd)
		resEnd = (lastEnd < nextEnd); // rejects [a]|, ||

	if constexpr (Find0LenTouchStart || Find0LenTouchEnd)
		return resStart && resEnd;
	return resStart || resEnd; // accepts |[b], [a]|
}

static inline auto GetCheckNoOverlappingBeat(b8 findTouch, b8 find0LensTouch, b8 find0LenTouchStart, b8 find0LenTouchEnd) -> bool(*)(Beat lastStart, Beat lastEnd, Beat nextStart, Beat nextEnd)
{
	using F = bool(*)(Beat lastStart, Beat lastEnd, Beat nextStart, Beat nextEnd);
	return findTouch ? F{ CheckNoOverlappingBeat<> }
		: (find0LenTouchStart && find0LenTouchEnd) ? F{ CheckNoOverlappingBeat<false, true, true, true> }
		: find0LenTouchStart ? F{ CheckNoOverlappingBeat<false, true, true, false> }
		: find0LenTouchEnd ? F{ CheckNoOverlappingBeat<false, true, false, true> }
		: find0LensTouch ? F{ CheckNoOverlappingBeat<false, true> }
		: F{ CheckNoOverlappingBeat<false, false> };
}

template <typename T>
T* BeatSortedList<T>::TryFindOverlappingBeat(Beat beatStart, Beat beatEnd, b8 findTouch, b8 find0LensTouch, b8 find0LenTouchStart, b8 find0LenTouchEnd)
{
	return const_cast<T*>(static_cast<const BeatSortedList<T>*>(this)->TryFindOverlappingBeat(beatStart, beatEnd, findTouch, find0LensTouch, find0LenTouchStart, find0LenTouchEnd));
}

template <typename T>
const T* BeatSortedList<T>::TryFindOverlappingBeat(Beat beatStart, Beat beatEnd, b8 findTouch, b8 find0LensTouch, b8 find0LenTouchStart, b8 find0LenTouchEnd) const
{
	assert(beatEnd >= beatStart && "Don't accidentally mix up BeatEnd with BeatDuration");
	return this->TryFindOverlappingBeatUntrusted(beatStart, beatEnd, findTouch, find0LensTouch, find0LenTouchStart, find0LenTouchEnd);
}

template <typename T>
T* BeatSortedList<T>::TryFindOverlappingBeatUntrusted(Beat beatStart, Beat beatEnd, b8 findTouch, b8 find0LensTouch, b8 find0LenTouchStart, b8 find0LenTouchEnd)
{
	return const_cast<T*>(static_cast<const BeatSortedList<T>*>(this)->TryFindOverlappingBeatUntrusted(beatStart, beatEnd, findTouch, find0LensTouch, find0LenTouchStart, find0LenTouchEnd));
}

template <typename T>
const T* BeatSortedList<T>::TryFindOverlappingBeatUntrusted(Beat beatStart, Beat beatEnd, b8 findTouch, b8 find0LensTouch, b8 find0LenTouchStart, b8 find0LenTouchEnd) const
{
	auto check = GetCheckNoOverlappingBeat(findTouch, find0LensTouch, find0LenTouchStart, find0LenTouchEnd);
	auto beatMax = std::max(beatStart, beatEnd);

	// TODO: Optimize using binary search
	const T* found = nullptr;
	for (const T& v : Sorted)
	{
		// NOTE: Only break after a large beat has been found to correctly handle long notes with other notes "inside"
		//		 (even if they should't be placable in the first place)
		auto beatStartV = GetBeat(v);
		auto beatMaxV = GetBeat(v) + std::max(Beat::Zero(), GetBeatDuration(v));
		// ensure last to be at-or-before next
		b8 isOverlapFree = (std::tuple{ beatStartV, beatMaxV } > std::tuple{ beatStart, beatMax }) ?
			check(beatStart, beatMax, beatStartV, beatMaxV)
			: check(beatStartV, beatMaxV, beatStart, beatMax);
		if (!isOverlapFree)
			found = &v;
		else if (beatStartV > beatMax)
			break;
	}
	return found;
}

template <typename T>
inline size_t LinearlySearchForInsertionIndex(const BeatSortedList<T>& sortedList, Beat beat)
{
	// binary search
	auto [head, atOrAfter, after] = sortedList.GetHeadAtAfter(beat);
	return atOrAfter - head;
}

template <typename T>
inline b8 ValidateIsSortedByBeat(const BeatSortedList<T>& sortedList)
{
	return std::is_sorted(sortedList.begin(), sortedList.end(), [](const T& a, const T& b) { return GetBeat(a) < GetBeat(b); });
}

template <typename T> template <typename Func>
size_t BeatSortedList<T>::InsertOrFunc(const T& valueToInsert, Func funcExist)
{
	const size_t insertionIndex = LinearlySearchForInsertionIndex(*this, GetBeat(valueToInsert));
	if (InBounds(insertionIndex, Sorted))
	{
		if (T& existing = Sorted[insertionIndex]; GetBeat(existing) == GetBeat(valueToInsert))
			funcExist(existing, valueToInsert);
		else
			Sorted.insert(Sorted.begin() + insertionIndex, valueToInsert);
	}
	else
	{
		Sorted.push_back(valueToInsert);
	}

#if PEEPO_DEBUG
	assert(GetBeat(valueToInsert) >= Beat::Zero());
	assert(ValidateIsSortedByBeat(*this));
#endif

	return insertionIndex;
}

template <typename T>
std::pair<size_t, b8> BeatSortedList<T>::InsertOrIgnore(const T& valueToInsert)
{
	b8 isInserted = true;
	return { InsertOrFunc(valueToInsert, [&](...) { isInserted = false; }), isInserted };
}

template <typename T>
size_t BeatSortedList<T>::InsertOrUpdate(const T& valueToInsertOrUpdate)
{
	return InsertOrFunc(valueToInsertOrUpdate, [&](T& existing, ...) { existing = valueToInsertOrUpdate; });
}

template <typename T>
void BeatSortedList<T>::RemoveAtBeat(Beat beatToFindAndRemove)
{
	if (const T* foundAtBeat = TryFindExactAtBeat(beatToFindAndRemove); foundAtBeat != nullptr)
		RemoveAtIndex(ArrayItToIndex(foundAtBeat, &Sorted[0]));
}

template <typename T>
void BeatSortedList<T>::RemoveAtIndex(size_t indexToRemove)
{
	if (InBounds(indexToRemove, Sorted))
		Sorted.erase(Sorted.begin() + indexToRemove);
}
