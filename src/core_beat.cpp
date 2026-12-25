#include "core_beat.h"
#include <charconv>
#include <mutex>
#include <set>
#if defined(_MSC_VER) && !defined(__clang__)
#include <__msvc_int128.hpp>
using Wide = std::_Signed128;
#else
using Wide = __int128;
#endif

namespace
{
	// Unsigned magnitude used only when a reduced fraction no longer fits
	// into two signed 64-bit components. Digits are least significant first.
	struct Natural
	{
		static constexpr u64 Base = 1000000000;
		std::vector<u32> Digits;

		Natural(u64 value = 0)
		{
			for (; value; value /= Base)
				Digits.push_back(static_cast<u32>(value % Base));
		}
		bool ZeroAndEmpty() const { return Digits.empty(); }
		void TrimLeadingZeros() { while (!ZeroAndEmpty() && !Digits.back()) Digits.pop_back(); }
		bool operator<(const Natural& rhs) const
		{
			if (Digits.size() != rhs.Digits.size()) return Digits.size() < rhs.Digits.size();
			return std::lexicographical_compare(Digits.rbegin(), Digits.rend(), rhs.Digits.rbegin(), rhs.Digits.rend());
		}
		Natural operator+(const Natural& rhs) const
		{
			Natural out = *this;
			out.Digits.resize(std::max(Digits.size(), rhs.Digits.size()));
			u32 carry = 0;
			for (size_t i = 0; i < out.Digits.size(); ++i)
			{
				const u32 sum = out.Digits[i] + carry + (i < rhs.Digits.size() ? rhs.Digits[i] : 0);
				out.Digits[i] = static_cast<u32>(sum % Base);
				carry = sum >= Base;
			}
			if (carry) out.Digits.push_back(carry);
			return out;
		}
		Natural operator-(const Natural& rhs) const
		{
			assert(!(*this < rhs));
			Natural out = *this;
			u32 borrow = 0;
			for (size_t i = 0; i < Digits.size(); ++i)
			{
				const u32 sub = borrow + (i < rhs.Digits.size() ? rhs.Digits[i] : 0);
				borrow = Digits[i] < sub;
				out.Digits[i] = static_cast<u32>(Digits[i] + Base * borrow - sub);
			}
			out.TrimLeadingZeros();
			return out;
		}
		Natural operator*(const Natural& rhs) const
		{
			Natural out;
			out.Digits.resize(Digits.size() + rhs.Digits.size());
			for (size_t i = 0; i < Digits.size(); ++i)
			{
				u64 carry = 0;
				for (size_t j = 0; j < rhs.Digits.size(); ++j)
				{
					const u64 product = u64(Digits[i]) * rhs.Digits[j] + out.Digits[i + j] + carry;
					out.Digits[i + j] = static_cast<u32>(product % Base);
					carry = product / Base;
				}
				out.Digits[i + rhs.Digits.size()] = static_cast<u32>(carry);
			}
			out.TrimLeadingZeros();
			return out;
		}
		Natural Divide(const Natural& divisor, Natural& remainder) const
		{
			assert(!divisor.ZeroAndEmpty());
			Natural quotient;
			quotient.Digits.resize(Digits.size());
			remainder = {};
			for (size_t i = Digits.size(); i-- > 0;)
			{
				remainder.Digits.insert(remainder.Digits.begin(), Digits[i]);
				remainder.TrimLeadingZeros();
				if (remainder < divisor) continue;
				u32 lo = 1, hi = static_cast<u32>(Base);
				while (lo + 1 < hi)
				{
					u32 mid = (lo + hi) / 2;
					if (remainder < divisor * mid) hi = mid;
					else lo = mid;
				}
				remainder = remainder - divisor * lo;
				quotient.Digits[i] = lo;
			}
			quotient.TrimLeadingZeros();
			return quotient;
		}
		static Natural GCD(Natural a, Natural b)
		{
			while (!b.ZeroAndEmpty())
			{
				Natural r;
				a.Divide(b, r);
				a = std::move(b);
				b = std::move(r);
			}
			return a;
		}
		u64 Small() const
		{
			u64 value = 0;
			for (auto i = Digits.rbegin(); i != Digits.rend(); ++i)
			{
				if (value > (INT64_MAX - *i) / Base) return UINT64_MAX;
				value = value * Base + *i;
			}
			return value;
		}
		std::string ToString() const
		{
			if (ZeroAndEmpty()) return "0";
			std::string text = std::to_string(Digits.back());
			for (size_t i = Digits.size() - 1; i-- > 0;)
				text += std::to_string(Base + Digits[i]).substr(1);
			return text;
		}
		f64 Leading() const
		{
			f64 value = 0, scale = 1;
			for (size_t i = Digits.size(); i && scale >= 1e-18; scale /= Base)
				value += scale * Digits[--i];
			return value;
		}
	};
	u64 Magnitude(i64 n) { return n < 0 ? 0 - static_cast<u64>(n) : static_cast<u64>(n); }
}

template <typename BeatT, expect_type_t<BeatT, Beat, LargeBeat> = true>
std::string GetSimplifiedAddSubFractionValue(b8 isNegative, BeatT beatAbs)
{
	auto strValue = (isNegative ? "-" : "+") + std::to_string(beatAbs.BeatsFraction()); // always signed
	if (strValue.size() > 3 /* +0. / -0. */ && strValue.substr(1, 2) == "0." && strValue.find('e') == strValue.npos)
		strValue.erase(0, 2 /* +0 / -0 */);
	return strValue;
}

// Large values are rare (e.g. a long succession of coprime meters). Intern
// canonical values for the process lifetime so undo snapshots and raw event
// unions can safely share an immutable value, including across import threads.
struct LargeBeat
{
	bool Negative;
	Natural N, D;
	static LargeBeat Get(Beat value)
	{
		if (value.IsLarge()) return *reinterpret_cast<const LargeBeat*>(value.Num);
		return { value.Num < 0, Magnitude(value.Num), static_cast<u64>(value.Denominator()) };
	}
	bool operator<(const LargeBeat& other) const
	{
		if (Negative != other.Negative) return Negative;
		return Negative ? other.N * D < N * other.D : N * other.D < other.N * D;
	}
	Beat Store()
	{
		assert(!D.ZeroAndEmpty());
		if (N.ZeroAndEmpty()) return Beat::Zero();
		Simplify();
		if (N.Small() <= INT64_MAX && D.Small() <= INT64_MAX)
			return { (Negative ? -1 : 1) * static_cast<i64>(N.Small()), static_cast<i64>(D.Small()) - 1 };
		static std::set<LargeBeat> values;
		static std::mutex mutex;
		std::lock_guard<std::mutex> lock(mutex);
		return { reinterpret_cast<i64>(&*values.insert(*this).first), -2 };
	}
	static Beat Combine(Beat lhs, Beat rhs, char op)
	{
		auto a = Get(lhs), b = Get(rhs);
		if (op == '/') std::swap(b.N, b.D);
		if (op == '/' || op == '*')
			return LargeBeat{ a.Negative != b.Negative, a.N * b.N, a.D * b.D }.Store();
		auto left = a.N * b.D, right = b.N * a.D;
		if (a.Negative == b.Negative) return LargeBeat{ a.Negative, left + right, a.D * b.D }.Store();
		if (left < right) return LargeBeat{ b.Negative, right - left, a.D * b.D }.Store();
		return LargeBeat{ a.Negative, left - right, a.D * b.D }.Store();
	}

	f64 BeatsFraction() const
	{
		if (N.ZeroAndEmpty())
			return 0;
		const auto power = static_cast<f64>(N.Digits.size()) - static_cast<f64>(D.Digits.size());
		return (Negative ? -1 : 1) * N.Leading() / D.Leading() * std::pow(f64(Natural::Base), power);
	}

	std::string ToString(b8 withWholePart = false, b8 withFractionValue = false) const
	{
		const auto sign = (Negative ? "-" : "");
		if (withWholePart) {
			const auto whole = WholePart();
			const auto frac = FractionPart(whole);
			if (withFractionValue) {
				return sign + whole.N.ToString()
					+ GetSimplifiedAddSubFractionValue(Negative, frac) + " (" + frac.N.ToString() + "/" + frac.D.ToString() + ')';
			}
			return sign + whole.N.ToString()
				+ (Negative ? '-' : '+') + frac.N.ToString() + "/" + frac.D.ToString();
		}
		if (withFractionValue)
			return sign + std::to_string(BeatsFraction()) + " (" + N.ToString() + "/" + D.ToString() + ')';
		return sign + N.ToString() + "/" + D.ToString();
	}

	LargeBeat WholePart() const
	{
		Natural r;
		const auto q = N.Divide(D, r);
		return { Negative, q, 1 };
	}

	LargeBeat FractionPart(const LargeBeat& wholePart) const
	{
		return { Negative, N - wholePart.N * D, D };
	}
	LargeBeat FractionPart() const { return FractionPart(WholePart()); }

	// manual simplification methods
	void Simplify()
	{
		if (D.ZeroAndEmpty() || N.ZeroAndEmpty())
			return;
		Natural gcd = Natural::GCD(N, D), unused;
		if (gcd.Small() != 1)
		{
			N = N.Divide(gcd, unused);
			D = D.Divide(gcd, unused);
		}
	}
};

Beat Beat::FromFraction(i64 n, i64 d)
{
	assert(d != 0);
	if (!n || !d) return Zero();
	if (n == INT64_MIN || d == INT64_MIN)
		return LargeBeat{ (n < 0) != (d < 0), Magnitude(n), Magnitude(d) }.Store();
	if (d < 0) { n = -n; d = -d; }
	const i64 g = std::gcd(n, d);
	return { n / g, d / g - 1 };
}

static i64 WholePart(Beat value)
{
	if (value.IsOpenEnd()) return INT64_MAX;
	if (!value.IsLarge()) return value.Numerator() / value.Denominator();
	auto v = LargeBeat::Get(value).WholePart();
	return (v.Negative ? -1 : 1) * static_cast<i64>(std::min<u64>(INT64_MAX, v.N.Small()));
}

static Beat FractionPart(Beat value, i64 wholePart)
{
	if (value.IsOpenEnd()) return value;
	return value - Beat::FromBeats(wholePart);
}

static Beat FractionPart(Beat value)
{
	return FractionPart(value, WholePart(value));
}

std::string Beat::ToString(b8 withWholePart, b8 withFractionValue) const
{
	if (IsOpenEnd()) return "open";
	if (!IsLarge()) {
		if (withWholePart) {
			const auto sign = (Num < 0 ? "-" : "");
			const auto whole = WholePart(*this);
			const auto wholeAbs = abs(whole);
			const auto fracAbs = abs(FractionPart(*this, whole));
			if (withFractionValue) {
				return sign + std::to_string(wholeAbs)
					+ GetSimplifiedAddSubFractionValue(Num < 0, fracAbs) + " (" + std::to_string(fracAbs.Num) + "/" + std::to_string(fracAbs.Denominator()) + ')';
			}
			return sign + std::to_string(wholeAbs)
				+ (Num < 0 ? '-' : '+') + std::to_string(fracAbs.Num) + "/" + std::to_string(fracAbs.Denominator());
		}
		if (withFractionValue) {
			return std::to_string(BeatsFraction()) + " (" + std::to_string(Num) + "/" + std::to_string(Denominator()) + ')';
		}
		return std::to_string(Num) + "/" + std::to_string(Denominator());
	}
	return LargeBeat::Get(*this).ToString(withWholePart, withFractionValue);
}

bool Beat::TryParse(std::string_view text, Beat& out, i32 legacyTicksPerBeat)
{
	const auto slash = text.find('/');
	if (slash == text.npos)
	{
		i32 ticks;
		auto parsed = std::from_chars(text.data(), text.data() + text.size(), ticks);
		if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || legacyTicksPerBeat <= 0) return false;
		out = FromFraction(ticks, legacyTicksPerBeat);
		return true;
	}
	auto parse = [](std::string_view s, Natural& value)
	{
		if (s.empty() || s.size() > 4096) return false;
		for (char ch : s)
		{
			if (ch < '0' || ch > '9') return false;
			value = value * 10 + (ch - '0');
		}
		return true;
	};
	LargeBeat value{ text.front() == '-' };
	b8 hasSign = (text.front() == '+' || text.front() == '-');
	if (slash <= size_t(hasSign) || !parse(text.substr(hasSign, slash - hasSign), value.N) ||
		!parse(text.substr(slash + 1), value.D) || value.D.ZeroAndEmpty()) return false;
	out = value.Store();
	return true;
}

f64 Beat::BeatsFraction() const
{
	if (IsOpenEnd()) return std::numeric_limits<f64>::infinity();
	if (!IsLarge()) return static_cast<f64>(Num) / static_cast<f64>(Denominator());
	return LargeBeat::Get(*this).BeatsFraction();
}

static constexpr i64 CursorDenominatorLimit = 1000000000;

// Only used for the time -> cursor boundary. Recover simple rationals within
// floating point error, e.g. a click exactly on the eleventh grid line.
Beat Beat::FromBeatsFraction(f64 value)
{
	if (!std::isfinite(value)) return Zero();
	const f64 target = std::min(std::abs(value), 1.0e12);
	const f64 tolerance = 8.0 * std::numeric_limits<f64>::epsilon() * std::max(1.0, target);
	i64 p = 1, q = 0, prevP = 0, prevQ = 1;
	f64 x = target;
	for (int i = 0; i < 48; ++i)
	{
		if (x > 1e12 || (q && x > (CursorDenominatorLimit - prevQ) / q + 1.0)) break;
		const i64 a = static_cast<i64>(x);
		if (p && a > (INT64_MAX - prevP) / p) break;
		const i64 nextP = a * p + prevP, nextQ = a * q + prevQ;
		prevP = p; prevQ = q; p = nextP; q = nextQ;
		if (std::abs(static_cast<f64>(p) / q - target) <= tolerance || x == a) break;
		x = 1.0 / (x - a);
	}
	return FromFraction(value < 0 ? -p : p, q);
}

bool Beat::operator<(Beat b) const
{
	if (DenMinusOne == b.DenMinusOne && !IsLarge()) return Num < b.Num;
	if (IsOpenEnd() || b.IsOpenEnd()) return b.IsOpenEnd();
	if (IsLarge() || b.IsLarge()) return LargeBeat::Get(*this) < LargeBeat::Get(b);
	return Wide(Num) * b.Denominator() < Wide(b.Num) * Denominator();
}

Beat Beat::operator-() const
{
	if (IsOpenEnd()) return *this;
	if (IsLarge() || Num == INT64_MIN)
	{
		auto v = LargeBeat::Get(*this);
		v.Negative = !v.Negative;
		return v.Store();
	}
	return { -Num, DenMinusOne };
}

Beat Beat::operator+(Beat b) const
{
	if (IsOpenEnd() || b.IsOpenEnd()) return OpenEnd();
	if (b == Zero()) return *this;
	if (*this == Zero()) return b;
	if (!IsLarge() && !b.IsLarge())
	{
		const i64 d = Denominator(), e = b.Denominator();
		const i64 g = d == e ? d : std::gcd(d, e);
		const Wide n = Wide(Num) * (e / g) + Wide(b.Num) * (d / g);
		const Wide den = Wide(d / g) * e;
		if (n >= -INT64_MAX && n <= INT64_MAX && den <= INT64_MAX)
			return FromFraction(static_cast<i64>(n), static_cast<i64>(den));
	}
	return LargeBeat::Combine(*this, b, '+');
}

Beat Beat::operator-(Beat b) const { return *this + -b; }

Beat Beat::operator*(i64 factor) const
{
	if (!factor || *this == Zero()) return Zero();
	if (IsOpenEnd()) return *this;
	if (!IsLarge() && factor != INT64_MIN)
	{
		const i64 g = std::gcd(Denominator(), factor);
		const Wide n = Wide(Num) * (factor / g);
		if (n >= -INT64_MAX && n <= INT64_MAX) return { static_cast<i64>(n), Denominator() / g - 1 };
	}
	return LargeBeat::Combine(*this, FromBeats(factor), '*');
}

Beat Beat::RatioTo(Beat b) const
{
	assert(b != Zero());
	if (b == Zero() || IsOpenEnd()) return OpenEnd();
	if (b.IsOpenEnd() || *this == Zero()) return Zero();
	if (!IsLarge() && !b.IsLarge() && Num != INT64_MIN && b.Num != INT64_MIN)
	{
		const i64 g = std::gcd(Num, b.Num);
		const i64 h = std::gcd(Denominator(), b.Denominator());
		const Wide n = Wide(Num / g) * (b.Denominator() / h);
		const Wide d = Wide(b.Num / g) * (Denominator() / h);
		if (n >= -INT64_MAX && n <= INT64_MAX && d >= -INT64_MAX && d <= INT64_MAX)
			return FromFraction(static_cast<i64>(n), static_cast<i64>(d));
	}
	return LargeBeat::Combine(*this, b, '/');
}

Beat Beat::operator/(i64 divisor) const { return RatioTo(FromBeats(divisor)); }

i32 Beat::operator/(Beat other) const
{
	return static_cast<i32>(std::clamp<i64>(WholePart(RatioTo(other)), I32Min, I32Max));
}

Beat Beat::operator%(Beat other) const { return *this - other * WholePart(RatioTo(other)); }

size_t MinSubdivisions(const std::vector<Beat>& positions, std::string& exact)
{
	const size_t capacity = std::string{}.max_size();
	size_t count = 1;
	Natural large;
	for (Beat position : positions)
	{
		if (!position.IsLarge() && large.ZeroAndEmpty())
		{
			const auto d = static_cast<size_t>(position.Denominator());
			const size_t factor = d / std::gcd(count, d);
			if (factor <= capacity / count)
			{
				count *= factor;
				continue;
			}
		}
		if (large.ZeroAndEmpty()) large = count;
		const auto d = LargeBeat::Get(position).D;
		Natural r;
		large = large * d.Divide(Natural::GCD(large, d), r);
	}
	if (large.ZeroAndEmpty()) return count;
	exact = large.ToString();
	return 0;
}

std::tuple<Beat, i64> FloorBeatToGridWithIdx(Beat beat, Beat grid)
{
	const i64 idx = WholePart(beat.RatioTo(grid));
	const Beat base = grid * idx;
	return beat < base ? std::tuple{ base - grid, idx - 1 } : std::tuple{ base, idx };
}

std::tuple<Beat, i64> CeilBeatToGridWithIdx(Beat beat, Beat grid)
{
	const i64 idx = WholePart(beat.RatioTo(grid));
	const Beat base = grid * idx;
	return beat > base ? std::tuple{ base + grid, idx + 1 } : std::tuple{ base, idx };
}

std::tuple<Beat, i64> RoundBeatToGridWithIdx(Beat beat, Beat grid)
{
	const i64 idx = WholePart(beat.RatioTo(grid));
	const Beat base = grid * idx;
	if (abs(beat - base) * 2 < grid) return { base, idx };
	return beat < base ? std::tuple{ base - grid, idx - 1 } : std::tuple{ base + grid, idx + 1 };
}

TimeSignature TimeSignature::FromDuration(Beat beats, i32 sign)
{
	const Beat bars = beats / 4;
	if (bars.IsOpenEnd() || bars.IsLarge() || bars.Denominator() > I32Max || Magnitude(bars.Numerator()) > I32Max)
		return { 0, 0 };
	return { sign * static_cast<i32>(bars.Numerator()), static_cast<i32>(bars.Denominator()) };
}

static Natural GetBarDivision(LargeBeat lb)
{
	lb.N = lb.N * 4;
	lb.Simplify();
	return lb.D;
}

static b8 IsWholeBarDivision(LargeBeat beat) { return GetBarDivision(beat).Digits == Natural(1).Digits; }
b8 IsWholeBarDivision(Beat beat)
{
	return beat.IsLarge() ? IsWholeBarDivision(LargeBeat::Get(beat))
		: GetBarDivision(beat.Numerator(), beat.Denominator()) == 1;
}

static b8 IsTupletBarDivision(LargeBeat beat, i64 n)
{
	auto div = GetBarDivision(beat);
	if (div.Digits.size() == 1)
		return div.Digits[0] % n == 0;
	Natural remainder;
	div.Divide(n, remainder);
	return remainder.ZeroAndEmpty();
}
b8 IsTupletBarDivision(Beat beat, i64 n)
{
	return beat.IsLarge() ? IsTupletBarDivision(LargeBeat::Get(beat), n)
		: GetBarDivision(beat.Numerator(), beat.Denominator()) % n == 0;
}

Time TempoMapAccessor::Segment::BeatToTime(Beat beat) const
{
	// TaikoJiro behavior: time direction before chart start is non-negative
	const Time timePerBeat = beat < Beat::Zero() ? abs(TimePerBeat) : TimePerBeat;
	return StartTime + ((beat - Start).BeatsFraction() * timePerBeat);
}

Beat TempoMapAccessor::Segment::TimeToBeat(Time time) const
{
	return Start + Beat::FromBeatsFraction((time - StartTime) / TimePerBeat);
}

ComplexF64 TempoMapAccessor::Segment::ToHBScrollBeat(Beat beat, Time time) const
{
	return StartHBScrollBeat + HBScrollBeatPerSec * (time - StartTime).Seconds;
}

// for interpolating between segments, to tolerate rounding errors when building the segments
auto TempoMapAccessor::SegmentAtAndAfter(Beat beat) const -> std::tuple<const Segment&, const Segment*>
{
	if (Segments.size() == 1)
		return { Segments.front(), nullptr };
	auto after = std::upper_bound(Segments.begin(), Segments.end(), beat,
		[](Beat b, const Segment& s) { return b < s.Start; });
	if (after == Segments.begin())
		return { *after, nullptr }; // no other points to interpolate
	return { *std::prev(after), (after == Segments.end()) ? nullptr : &*after};
}

Time TempoMapAccessor::BeatToTime(Beat beat) const
{
	const auto [at, pAfter] = SegmentAtAndAfter(beat);
	return at.BeatToTime(beat);
}

Beat TempoMapAccessor::TimeToBeat(Time time, bool truncTo0) const
{
	if (!std::isfinite(time.Seconds)) return Beat::Zero();
	// When time runs backwards, the latest chart segment crossing this time wins.
	for (size_t run = TimeDirectionStarts.size(); run-- > 0;)
	{
		const auto first = Segments.begin() + TimeDirectionStarts[run];
		const auto end = run + 1 == TimeDirectionStarts.size() ? Segments.end() : Segments.begin() + TimeDirectionStarts[run + 1];
		const bool forward = first->TimePerBeat > Time::Zero();
		auto before = forward ? +[](Time a, Time b) { return a < b; } : +[](Time a, Time b) { return a > b; };
		// inclusive check (end taken by the last loop)
		if (before(time, first->StartTime) || (end != Segments.end() && before(end->StartTime, time)))
			continue;

		auto next = std::upper_bound(first, end, time, [&](Time t, const Segment& s) { return before(t, s.StartTime); });
		const auto& s = *std::prev(next);
		if (time == s.StartTime)
			return s.Start;
		Beat beat = s.TimeToBeat(time);
		if (truncTo0 && next != Segments.end() && beat >= next->Start && before(time, next->StartTime))
		{
			// A time immediately before a change could be rounded to the change itself.
			// truncTo0 prevents the cursor from reaching the incoming segment.
			return Max(s.Start, Min(next->TimeToBeat(time), next->Start - Beat::FromFraction(1, CursorDenominatorLimit)));
		}
		return beat;
	}
	if (time < Time::Zero()) return Beat::FromBeatsFraction(time / abs(Segments.front().TimePerBeat));
	return -Beat::FromBeats(1);
}

ComplexF64 TempoMapAccessor::ToHBScrollBeat(Beat beat, Time time) const
{
	const auto [at, pAfter] = SegmentAtAndAfter(beat);
	return at.ToHBScrollBeat(beat, time);
}

void TempoMapAccessor::Rebuild(const TempoChange* tempos, size_t tempoCount, const HiSpeedChange* speeds, size_t speedCount, const TimeSignatureChange* meters, size_t meterCount)
{
	Segments.clear();
	TimeDirectionStarts.clear();
	size_t t = 0, h = 0, m = 0;
	Tempo tempo = FallbackTempo;
	Complex hiSpeed = FallbackHiSpeed;
	TimeSignature meter = FallbackTimeSignature;
	Beat start = Beat::Zero();
	Time time = Time::Zero();
	ComplexF64 hbscrollBeat = { 0, 0 };
	for (;;)
	{
		while (t < tempoCount && tempos[t].Beat <= start) tempo = tempos[t++].Tempo;
		while (h < speedCount && speeds[h].Beat <= start) hiSpeed = speeds[h++].HiSpeed;
		while (m < meterCount && meters[m].Beat <= start) meter = meters[m++].Signature;

		const i32 meterDirection = Sign(meter) < 0 ? -1 : 1;
		const Time timePerBeat = Time::FromSec(meterDirection * 60.0 / SafetyCheckTempo(tempo).BPM);
		const ComplexF64 hbscrollBeatPerBeat = hiSpeed * static_cast<f32>(meterDirection);
		const ComplexF64 hbscrollBeatPerSec = hbscrollBeatPerBeat / timePerBeat.Seconds;
		if (Segments.empty() || (Segments.back().TimePerBeat < Time::Zero()) != (timePerBeat < Time::Zero()))
			TimeDirectionStarts.push_back(Segments.size());
		Segments.push_back({ start, time, hbscrollBeat, timePerBeat, hbscrollBeatPerSec });

		Beat next = Beat::OpenEnd();
		if (t < tempoCount) next = Min(next, tempos[t].Beat);
		if (h < speedCount) next = Min(next, speeds[h].Beat);
		// A same-direction meter change before differ-direction events needs no timing segment unless its exact
		// beat would be lost when converting its time back to a cursor position.
		while (m < meterCount && meters[m].Beat < next && Sign(meters[m].Signature) == Sign(meter))
		{
			const Beat delta = meters[m].Beat - start;
			const Time atMeter = time + (delta.BeatsFraction() * timePerBeat);
			if (Beat::FromBeatsFraction((atMeter - time) / timePerBeat) != delta)
				break;
			++m;
		}
		if (m < meterCount) next = Min(next, meters[m].Beat);
		if (next.IsOpenEnd())
			break;

		const f64 beats = (next - start).BeatsFraction();
		time += (beats * timePerBeat);
		hbscrollBeat = hbscrollBeat + hbscrollBeatPerSec * (beats * timePerBeat).Seconds;
		start = next;
	}
}
