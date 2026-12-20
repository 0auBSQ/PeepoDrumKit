#pragma once
#include "core_types.h"
#include <vector>
#include <algorithm>
#include <functional>
#include <numeric>

struct Beat
{
	// NOTE: Meaning a 4/4 bar can be meaningfully subdivided into 192 parts, as is a common convention for rhythm games
	static constexpr i32 TicksPerBeat = (40320 / 4); //(20160 / 4); //(192 / 4);

	i32 Ticks;

	Beat() = default;
	constexpr explicit Beat(i32 ticks) : Ticks(ticks) {}

	constexpr f64 BeatsFraction() const { return static_cast<f64>(Ticks) / static_cast<f64>(TicksPerBeat); }

	static constexpr Beat Zero() { return Beat(0); }
	static constexpr Beat FromTicks(i32 ticks) { return Beat(ticks); }
	static constexpr Beat FromBeats(i32 beats) { return Beat(TicksPerBeat * beats); }
	static constexpr Beat FromBars(i32 bars, i32 beatsPerBar = 4) { return FromBeats(bars * beatsPerBar); }
	static constexpr Beat FromBeatsFraction(f64 fraction) { return FromTicks(static_cast<i32>(Round(fraction * static_cast<f64>(TicksPerBeat)))); }

	constexpr b8 operator==(const Beat& other) const { return Ticks == other.Ticks; }
	constexpr b8 operator!=(const Beat& other) const { return Ticks != other.Ticks; }
	constexpr b8 operator<=(const Beat& other) const { return Ticks <= other.Ticks; }
	constexpr b8 operator>=(const Beat& other) const { return Ticks >= other.Ticks; }
	constexpr b8 operator<(const Beat& other) const { return Ticks < other.Ticks; }
	constexpr b8 operator>(const Beat& other) const { return Ticks > other.Ticks; }

	constexpr Beat operator+(const Beat& other) const { return Beat(Ticks + other.Ticks); }
	constexpr Beat operator-(const Beat& other) const { return Beat(Ticks - other.Ticks); }
	constexpr Beat operator*(const i32 ticks) const { return Beat(Ticks * ticks); }
	constexpr Beat operator/(const i32 ticks) const { return Beat(Ticks / ticks); }
	constexpr Beat operator%(const Beat& other) const { return Beat(Ticks % other.Ticks); }
	constexpr i32 operator/(const Beat& other) const { return Ticks / other.Ticks; }

	constexpr Beat& operator+=(const Beat& other) { (Ticks += other.Ticks); return *this; }
	constexpr Beat& operator-=(const Beat& other) { (Ticks -= other.Ticks); return *this; }
	constexpr Beat& operator*=(const i32 ticks) { (Ticks *= ticks); return *this; }
	constexpr Beat& operator/=(const i32 ticks) { (Ticks *= ticks); return *this; }
	constexpr Beat& operator%=(const Beat& other) { (Ticks %= other.Ticks); return *this; }

	constexpr Beat operator+() const { return Beat(+Ticks); }
	constexpr Beat operator-() const { return Beat(-Ticks); }
};

constexpr Beat abs(Beat beat) { return Beat(abs(beat.Ticks)); }
template <typename T, std::enable_if_t<!expect_type_v<T, Beat>, bool> = true>
constexpr auto operator*(T&& v, Beat beat) { return beat * v; }
inline Beat FloorBeatToGrid(Beat beat, Beat grid) { return Beat::FromTicks(static_cast<i32>(Floor(static_cast<f64>(beat.Ticks) / static_cast<f64>(grid.Ticks))) * grid.Ticks); }
inline Beat RoundBeatToGrid(Beat beat, Beat grid) { return Beat::FromTicks(static_cast<i32>(Round(static_cast<f64>(beat.Ticks) / static_cast<f64>(grid.Ticks))) * grid.Ticks); }
inline Beat CeilBeatToGrid(Beat beat, Beat grid) { return Beat::FromTicks(static_cast<i32>(Ceil(static_cast<f64>(beat.Ticks) / static_cast<f64>(grid.Ticks))) * grid.Ticks); }
constexpr i32 MaxGridBarDivision = Beat::FromBars(1).Ticks;
constexpr b8 IsValidGridBarDivision(i32 division) { return division >= 1 && division <= MaxGridBarDivision; }
// Drawing and range fill both require a strictly positive step, even for malformed settings.
constexpr Beat GetGridBeatSnap(i32 gridBarDivision) { return Beat::FromBars(1) / std::clamp(gridBarDivision, 1, MaxGridBarDivision); }
constexpr b8 IsTupletBarDivision(i32 gridBarDivision) { return (gridBarDivision % 3 == 0); }
constexpr b8 IsQuintupletBarDivision(i32 gridBarDivision) { return (gridBarDivision % 5 == 0); }
constexpr b8 IsSeptupletBarDivision(i32 gridBarDivision) { return (gridBarDivision % 7 == 0); }
constexpr b8 IsNonupletBarDivision(i32 gridBarDivision) { return (gridBarDivision % 9 == 0); }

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

	constexpr i32 GetBeatsPerBar() const { return Numerator; }
	constexpr Beat GetDurationPerBeat() const { return Beat::FromBars(1) / Denominator; }
	constexpr Beat GetDurationPerBar() const { const auto sim = GetSimplified(); return Beat::FromBars(1) * sim.Numerator / sim.Denominator; }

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

		const auto simpThis = GetSimplified(), simpOther = other.GetSimplified();
		if ((simpThis.Numerator < simpOther.Numerator) && (simpThis.Denominator >= simpOther.Denominator))
			return -1;
		if ((simpThis.Numerator > simpOther.Numerator) && (simpThis.Denominator <= simpOther.Denominator))
			return 1;
		return simpThis.Numerator * simpOther.Denominator - simpOther.Numerator * simpThis.Denominator;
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
constexpr b8 IsTimeSignatureSupported(TimeSignature v) { return (v.Numerator != 0 && v.Denominator > 0) && (Beat::FromBars(1).Ticks % v.Denominator) == 0; }
constexpr TimeSignature MinAbsSafeTimeSignature = { 1, 4 * Beat::TicksPerBeat };
constexpr TimeSignature SafetyCheckTimeSignature(TimeSignature v) { return (Sign(v) < 0) ? TimeSignature(ClampTop(v, -MinAbsSafeTimeSignature)) : TimeSignature(ClampBot(v, MinAbsSafeTimeSignature)); }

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
		constexpr TimeSignatureChange() = default;
		constexpr TimeSignatureChange(Beat beat, TimeSignature signature) : Beat(beat), Signature(signature) {}

		Beat Beat = {};
		TimeSignature Signature = {};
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
struct BeatSortedForwardIterator
{
	size_t LastIndex = 0;

	const T* Next(const std::vector<T>& sortedList, Beat nextBeat);
	inline T* Next(std::vector<T>& sortedList, Beat nextBeat) { return const_cast<T*>(Next(std::as_const(sortedList), nextBeat)); }
};

template <typename T>
struct BeatSortedList
{
	using value_type = T;

	std::vector<T> Sorted;

public:
	using HeadAtAfterType = std::tuple<typename std::vector<T>::const_iterator, typename std::vector<T>::const_iterator, typename std::vector<T>::const_iterator>;
	HeadAtAfterType GetHeadAtAfter(Beat beat) const;

	template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest = false> T* TryFindNearestFromBeat(Beat beat);
	template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest = false> const T* TryFindNearestFromBeat(Beat beat) const;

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

struct TempoMapAccelerationStructure
{
	// NOTE: Pre calculated beat times up to the last tempo change
	std::vector<Time> BeatTickToTimes;
	std::vector<Complex> BeatTickToHBScrollBeatTicks;
	std::vector<size_t> IdxBeatTickDurationSignChanges;
	Time MinTime = Time::Zero(), MaxTime = Time::Zero();
	f64 FirstTempoBPM = 0.0, LastTempoBPM = 0.0;
	Complex FirstHiSpeed = { 0, 0 }, LastHiSpeed = { 0, 0 };
	TimeSignature FirstSignature = { 0, 0 }, LastSignature = { 0, 0 };

	Time ConvertBeatToTimeUsingLookupTableIndexing(Beat beat) const;
	Beat ConvertTimeToBeatUsingLookupTableBinarySearch(Time time) const;
	Beat ConvertTimeToBeatUsingLookupTableBinarySearch(Time time, bool truncTo0) const;
	Complex ConvertBeatAndTimeToHBScrollBeatTickUsingLookupTableIndexing(Beat beat, Time time) const;

	Time GetLastCalculatedTime() const;
	Complex GetLastCalculatedHBScrollBeatTick() const;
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
	// NOTE: These must always remain sorted and only have changes with (Beat.Ticks >= 0)
	SortedTempoChangesList Tempo;
	SortedHiSpeedChangesList HiSpeed;
	SortedSignatureChangesList Signature;
	TempoMapAccelerationStructure AccelerationStructure;

public:
	inline SortedTempoMap() { RebuildAccelerationStructure(); }

	// NOTE: Must manually be called every time a TempoChange has been edited otherwise Beat <-> Time conversions will be incorrect
	inline void RebuildAccelerationStructure() { AccelerationStructure.Rebuild(Tempo.data(), Tempo.size(), HiSpeed.data(), HiSpeed.size(), Signature.data(), Signature.size()); }
	inline Time BeatToTime(Beat beat) const { return AccelerationStructure.ConvertBeatToTimeUsingLookupTableIndexing(beat); }
	inline Beat TimeToBeat(Time time) const { return TimeToBeat(time, false); }
	inline Beat TimeToBeat(Time time, bool truncTo0) const { return AccelerationStructure.ConvertTimeToBeatUsingLookupTableBinarySearch(time, truncTo0); }
	inline Complex BeatAndTimeToHBScrollBeatTick(Beat beat, Time time) const { return AccelerationStructure.ConvertBeatAndTimeToHBScrollBeatTickUsingLookupTableIndexing(beat, time); }

	struct ForEachBeatBarData { TimeSignature Signature; Beat Beat; i32 BarIndex; b8 IsBar; };
	template <typename Func>
	inline void ForEachBeatBar(Func perBeatBarFunc) const
	{
		BeatSortedForwardIterator<TimeSignatureChange> signatureChangeIt {};
		Beat beatIt = {};

		for (i32 barIndex = 0; /*barIndex < MAX_BAR_COUNT*/; barIndex++)
		{
			const TimeSignatureChange* thisChange = signatureChangeIt.Next(Signature.Sorted, beatIt);
			TimeSignature thisSignature = (thisChange == nullptr) ? FallbackTimeSignature : thisChange->Signature;
			b8 isSignatureNegative = (thisSignature.Numerator < 0) != (thisSignature.Denominator < 0);
			thisSignature.Numerator = (isSignatureNegative ? -1 : 1) * ClampBot(abs(thisSignature.Numerator), 1);
			thisSignature.Denominator = ClampBot(abs(thisSignature.Denominator), 1);

			const Beat durationPerBar = std::max(abs(thisSignature.GetDurationPerBar()), Beat::FromTicks(1));
			if (auto flow = perBeatBarFunc(ForEachBeatBarData{ thisSignature, beatIt, barIndex, true }); flow == ControlFlow::Break) {
				return;
			} else if (flow == ControlFlow::Continue) {
				beatIt += durationPerBar;
				continue;
			}

			const i32 beatsPerBar = abs(thisSignature.GetBeatsPerBar());
			const Beat durationPerBeat = abs(thisSignature.GetDurationPerBeat());
			Beat beatWithinBar = beatIt;
			for (i32 beatIndexWithinBar = 1; beatIndexWithinBar < beatsPerBar; beatIndexWithinBar++)
			{
				beatWithinBar += durationPerBeat;
				if (perBeatBarFunc(ForEachBeatBarData { thisSignature, beatWithinBar, barIndex, false }) == ControlFlow::Break)
					return;
			}
			beatIt += durationPerBar;
		}
	}
};

template <typename T>
inline const T* BeatSortedForwardIterator<T>::Next(const std::vector<T>& sortedList, Beat nextBeat)
{
	const T* next = nullptr;
	for (size_t i = LastIndex; i < sortedList.size(); i++)
	{
		if (Beat beat = GetBeat(sortedList[i]); beat <= nextBeat)
			next = &sortedList[i];
		else if (beat > nextBeat)
			break;
	}
	if (next != nullptr)
		LastIndex = ArrayItToIndex(next, &sortedList[0]);
	return next;
}

template <typename T>
typename BeatSortedList<T>::HeadAtAfterType BeatSortedList<T>::GetHeadAtAfter(Beat beat) const
{
	// binary search
	auto head = std::begin(Sorted);
	if (head == Sorted.end()) // empty
		return { head, head, head };
	T target = *head; // copy to ensure a valid value
	SetBeat(beat, target);
	auto [atOrAfter, after] = std::equal_range(head, std::end(Sorted), target, [](const T& lhs, const T& rhs) { return GetBeat(lhs) < GetBeat(rhs); });
	return { head, atOrAfter, after };
}

template <typename T> template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest>
T* BeatSortedList<T>::TryFindNearestFromBeat(Beat beat)
{
	return const_cast<T*>(static_cast<const BeatSortedList<T>*>(this)->TryFindNearestFromBeat<UseBefore, UseExact, UseAfter, PreferLatest>(beat));
}

template <typename T> template <b8 UseBefore, b8 UseExact, b8 UseAfter, b8 PreferLatest>
const T* BeatSortedList<T>::TryFindNearestFromBeat(Beat beat) const
{
	// binary search
	auto [head, atOrAfter, after] = GetHeadAtAfter(beat);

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
			} else { // first at the beat of before-element
				auto [headBefore, atOrAfterBefore, afterBefore] = GetHeadAtAfter(GetBeat(*(atOrAfter - 1)));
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
				auto [headAfter, atOrAfterAfter, afterAfter] = GetHeadAtAfter(GetBeat(after));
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
	assert(GetBeat(valueToInsert).Ticks >= 0);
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
