#pragma once
#include <memory>
#include <stdint.h>
#include <limits>
#include <cfloat>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <complex>
#include <optional>
#include <regex>

using i8 = int8_t;
using u8 = uint8_t;

using i16 = int16_t;
using u16 = uint16_t;

using i32 = int32_t;
using u32 = uint32_t;

using i64 = int64_t;
using u64 = uint64_t;

using f32 = float;
using f64 = double;

using b8 = bool;

constexpr i32 BitsPerByte = CHAR_BIT;

constexpr i8 I8Min = INT8_MIN;
constexpr i8 I8Max = INT8_MAX;
constexpr u8 U8Min = 0;
constexpr u8 U8Max = UINT8_MAX;

constexpr i16 I16Min = INT16_MIN;
constexpr i16 I16Max = INT16_MAX;
constexpr u16 U16Min = 0;
constexpr u16 U16Max = UINT16_MAX;

constexpr i32 I32Min = INT32_MIN;
constexpr i32 I32Max = INT32_MAX;
constexpr u32 U32Min = 0;
constexpr u32 U32Max = UINT32_MAX;

constexpr i64 I64Min = INT64_MIN;
constexpr i64 I64Max = INT64_MAX;
constexpr u64 U64Min = 0;
constexpr u64 U64Max = UINT64_MAX;

constexpr f32 F32Min = FLT_MIN;
constexpr f32 F32Max = FLT_MAX;

constexpr f64 F64Min = DBL_MIN;
constexpr f64 F64Max = DBL_MAX;

// NOTE: Null terminated sequence of characters (always assumed to be UTF-8)
using cstr = const char*;

#include <assert.h>
#include <type_traits>

// NOTE: Example: keep_or_static_cast<T>(value); to be used when T is a template parameter
struct keep_deduced_t {};
template <typename T, typename TValue>
constexpr std::conditional_t<std::is_same_v<T, keep_deduced_t>, TValue, T> keep_or_static_cast(TValue value) {
	return value;
}

// NOTE: Example: defer { DoEndOfScopeCleanup(); };
#ifndef defer
struct defer_dummy {};
template <class F> struct deferrer { F f; ~deferrer() { f(); } };
template <class F> __forceinline deferrer<F> operator*(defer_dummy, F f) { return { f }; }
#define DEFER_DETAIL(LINE) zz_defer##LINE
#define DEFER(LINE) DEFER_DETAIL(LINE)
#define defer auto DEFER(__LINE__) = ::defer_dummy {} *[&]()
#endif /* defer */

// NOTE: Example: ForceConsteval<ExampleConstexprHash("example")>
template <auto ConstexprExpression>
constexpr auto ForceConsteval = ConstexprExpression;

// Note: Example: ConstevalStrJoined<Str1, Str2>, where each of Str1 and Str2 is a constexpr variable holding a string
// cannot pass string literals as template argument without much more efforts until C++20
template <const auto&... Strs>
constexpr auto StrJoinImpl()
{
	constexpr size_t len = (0 + ... + std::string_view(Strs).length());
	std::array<char, len> arr = {};
	auto append = [&, i = 0](const auto& s) mutable
	{
		for (auto c : s)
			arr[i++] = c;
	};
	(append(std::string_view(Strs)), ...);
	return arr;
}
template <const auto&... Strs>
constexpr auto ConstevalStrJoinedArr = StrJoinImpl<Strs...>();
template <const auto&... Strs>
constexpr std::string_view ConstevalStrJoined = {ConstevalStrJoinedArr<Strs...>.data(), ForceConsteval<ConstevalStrJoinedArr<Strs...>.size()>};

// NOTE: Example: if constexpr (expect_type_v<TTested, TExpected>); to be used where TTested is a template type declaring forwarding-reference parameters
template <typename TTested, typename... TExpected>
constexpr b8 expect_type_v = (... || std::is_same_v<TExpected, std::remove_cv_t<std::remove_reference_t<TTested>>>);

// NOTE: Example: template <..., expect_type_t<TTested, TExpected> = true>; for SFINAE (template substitution programming)
template <typename TTested, typename... TExpected>
using expect_type_t = std::enable_if_t<expect_type_v<TTested, TExpected...>, bool>;

// NOTE: Example: remove_member_pointer_t<decltype(member_pointer)>; to be used when the member_pointer is declared as auto type
template <typename T>
struct remove_member_pointer { using type = T; };
template <typename T, typename U>
struct remove_member_pointer<T U::*> { using type = T; };
template <typename T>
using remove_member_pointer_t = typename remove_member_pointer<T>::type;

// NOTE: Specifically to be used with ForEachX(perXFunc) style iterator functions
// Mirroring C++ keywords, except `ContinueFromNext` for `continue` to avoid confusions
// * Topmost function: Should only directly return `Fallthrough` or `Return`
// * Iteration function without loops: non-`Fallthrough` value are forwarded and returned
// * `ContinueFromNext` & `Break` are forwarded and returned to and done in the topmost loop,
//   check the iterator function for their exact behavior
// * `Return` is forwarded and returned to the topmost function to make it return `Return`
enum class ControlFlow : u8 { Fallthrough, ContinueFromNext, Break, Return };

// Similar to std::void_t<T> but differetiates values; for SFINAE (template substitution programming)
template <typename T, T Value>
using void_v = void;

// NOTE: To allow checking the result of possibly void function callback
template <auto Value, typename Func, typename... TArgs>
constexpr decltype(auto) InvokeWithDefaultReturn(Func&& action, TArgs&&... args)
{
	if constexpr (std::is_void_v<decltype(std::forward<Func>(action)(std::forward<TArgs>(args)...))>) {
		std::forward<Func>(action)(std::forward<TArgs>(args)...);
		return Value;
	}
	else {
		return std::forward<Func>(action)(std::forward<TArgs>(args)...);
	}
}

// NOTE: same as C++26 std::constant_wrapper & std::cw, but only for integral types (including enums)
template <auto Value>
struct constant_wrapper_ints : std::integral_constant<decltype(Value), Value> {};
template <auto Value>
constexpr auto cw_ints = constant_wrapper_ints<Value>{};

// NOTE: Assumes the enum class EnumType { ..., Count }; convention to be used everywhere
template <typename EnumType, typename = void>
struct EnumCountMemberHelper {};
template <typename EnumType>
struct EnumCountMemberHelper<EnumType, void_v<EnumType, EnumType::Count>> : constant_wrapper_ints<EnumType::Count> {};
template <typename EnumType>
struct EnumCountMemberHelper<EnumType, void_v<EnumType, EnumType::COUNT>> : constant_wrapper_ints<EnumType::COUNT> {};
// If nether matches, define like follow:
// template <>
// struct EnumCountMemberHelper<EnumType> : std::constant_wrapper_ints<EnumType_COUNT> {};

template <typename EnumType>
constexpr EnumType EnumCountMember = EnumCountMemberHelper<EnumType>::value;

template <typename EnumType>
constexpr size_t EnumCount = static_cast<size_t>(EnumCountMember<EnumType>);

template <typename EnumType>
constexpr i32 EnumCountI32 = static_cast<i32>(EnumCountMember<EnumType>);

template <typename EnumType>
constexpr __forceinline size_t EnumToIndex(EnumType enumValue)
{
	static_assert(std::is_enum_v<EnumType>);
	return static_cast<size_t>(enumValue);
}

// NOTE: Basically "++enum", specifically to be used inside for loops. Return void to not add any confusion with the inOut& param
//		 Example: for (CoolEnum enum = {}; enum < CoolEnum::Count; IncrementEnum(enum)) { ... }
template <typename EnumType>
constexpr __forceinline void IncrementEnum(EnumType& inOutEnum)
{
	static_assert(std::is_enum_v<EnumType>);
	inOutEnum = static_cast<EnumType>(static_cast<std::underlying_type_t<EnumType>>(inOutEnum) + 1);
}

template <typename EnumType>
constexpr b8 IsEnumInBound(EnumType value) { return value >= EnumType(0) && value < EnumCountMember<EnumType>; }

// NOTE: Template programming helpers
template <typename EnumType, EnumType... Enums>
struct enum_sequence {
	// follow std::integer_sequence<> interface
	static constexpr std::size_t size() noexcept { return sizeof...(Enums); }
};

template <typename EnumType, typename IntegerSequenceT, EnumType Offset = EnumType(0)>
struct make_enum_sequence_helper { };

template <typename EnumType, EnumType Offset, typename UnderlyingType, UnderlyingType... Values>
struct make_enum_sequence_helper<EnumType, std::integer_sequence<UnderlyingType, Values...>, Offset> {
	using type = enum_sequence<EnumType, static_cast<EnumType>(static_cast<UnderlyingType>(Offset) + Values)...>;
};

template <typename EnumType, EnumType From = EnumType(0), EnumType Limit = EnumCountMember<EnumType>>
using make_enum_sequence = typename make_enum_sequence_helper<
	EnumType,
	std::make_integer_sequence<
		std::underlying_type_t<EnumType>, static_cast<std::underlying_type_t<EnumType>>(Limit) - static_cast<std::underlying_type_t<EnumType>>(From)>,
	From
>::type;

template <template <auto> typename EnumToType, typename T, typename EnumType, EnumType... Values>
constexpr EnumType FirstMatchEnumToType(enum_sequence<EnumType, Values...>)
{
	return ForceConsteval<std::min({ (expect_type_v<T, EnumToType<Values>> ? Values : EnumCountMember<EnumType>)... })>;
}

template <template <auto> typename EnumToType, typename T, typename EnumType>
constexpr EnumType TypeToEnum = FirstMatchEnumToType<EnumToType, T>(make_enum_sequence<EnumType>{});

// can omit definition in C++26: https://isocpp.org/files/papers/P2996R4.html#enum-to-string
// NOTE: Name of enum members, define yourself
template <typename EnumType>
constexpr std::string_view EnumNames[EnumCount<EnumType>] = std::declval<decltype(EnumNames)>(); // Forbid usage unless specialized

// for creating overloaded function set of lambdas
template <typename... Ts>
struct overloaded : Ts... { using Ts::operator()...; };
template <typename... Ts>
overloaded(Ts...) -> overloaded<Ts...>;

// NOTE: Shorthand of repeated initialize arguments, required when the element type has no default constructor
//		 Example: InitializedArray<i32, 3>(42), equivalent to std::array{42, 42, 42}
template <typename T, typename... Ts, size_t... Is>
static constexpr std::array<T, sizeof...(Is)> InitializedArrayHelper(std::index_sequence<Is...>, Ts&&... initArgs)
{
	return { (Is, void{}, T(initArgs...))... };
}

template <typename T, size_t Size, typename... Ts>
static constexpr std::array<T, Size> InitializedArray(Ts&&... initArgs)
{
	return InitializedArrayHelper<T>(std::make_index_sequence<Size>{}, std::forward<Ts>(initArgs)...);
}

// NOTE: Example: ArrayCount("example_string_literal")
template <typename ArrayType>
constexpr __forceinline size_t ArrayCount(const ArrayType& cStyleArray)
{
	static_assert(std::is_array_v<ArrayType>);
	return (sizeof(cStyleArray) / sizeof(cStyleArray[0]));
}

template <typename ArrayType>
constexpr __forceinline i32 ArrayCountI32(const ArrayType& cStyleArray)
{
	return static_cast<i32>(ArrayCount(cStyleArray));
}

template <typename IndexType, typename ArrayType>
constexpr __forceinline b8 InBounds(const IndexType index, const ArrayType& array)
{
	static_assert(std::is_integral_v<IndexType>);
	using SizeType = decltype(std::size(array));

	if constexpr (std::is_signed_v<IndexType>)
		return (index >= 0 && static_cast<SizeType>(index) < std::size(array));
	else
		return (index < std::size(array));
}

template <typename IndexType, typename ArrayType, typename DefaultType>
constexpr __forceinline decltype(auto) IndexOr(const IndexType index, ArrayType&& array, DefaultType&& defaultValue)
{
	return InBounds(index, array) ? array[index] : std::forward<DefaultType>(defaultValue);
}

template <typename IndexType, typename ArrayType>
constexpr __forceinline auto* IndexOrNull(const IndexType index, ArrayType& array)
{
	return InBounds(index, array) ? &array[index] : nullptr;
}

template <typename T>
constexpr __forceinline size_t ArrayItToIndex(const T* itemWithinArray, const T* arrayBegin)
{
	const ptrdiff_t distanceFromBegin = (itemWithinArray - arrayBegin);
	assert(distanceFromBegin >= 0);
	return static_cast<size_t>(distanceFromBegin);
}

template <typename T>
constexpr __forceinline i32 ArrayItToIndexI32(const T* itemWithinArray, const T* arrayBegin)
{
	return static_cast<i32>(ArrayItToIndex(itemWithinArray, arrayBegin));
}

// Note: Only to be used for evaluating an unpacked parameter pack in unspecified order
constexpr __forceinline void EvalUnpackedParamsUnordered(...) { }

// Note: Virtual container for integer range with mapped values
template <typename T>
const T& RangeDefaultMap(const T& idx) { return idx; }

template <typename T, typename F>
struct Range {
	struct iterator {
		using iterator_category = std::random_access_iterator_tag;
		using value_type = std::invoke_result_t<F, T>;
		using difference_type = T;
		using pointer = T;
		using reference = value_type;

		Range* Container;
		T Idx;

		constexpr iterator(Range* container, T start) : Container{ container }, Idx { start } { }
		constexpr T operator*() const { return Container->Map(Idx); }
		constexpr iterator& operator++() { ++Idx; return *this; }
		constexpr iterator operator++(int) { return { Container, Idx++ }; }
		constexpr iterator& operator+=(T n) { Idx += n; return *this; }
		constexpr iterator& operator-=(T n) { Idx -= n; return *this; }
		constexpr iterator operator+(T n) { return { Container, Idx + n }; }
		constexpr friend iterator operator+(T n, const iterator& it) { return it + n; }
		constexpr iterator operator-(T n) { return { Container, Idx - n }; }
		constexpr T operator-(const iterator& other) { return Idx - other.Idx; }

		constexpr std::tuple<Range*, T> as_tuple() const { return { Container, Idx }; }
		// constexpr b8 operator<=>(const iterator& other) const { return as_tuple() <=> other.as_tuple(); } // replaces the following in C++20
		constexpr b8 operator<(const iterator& other) const { return as_tuple() < other.as_tuple(); }
		constexpr b8 operator>(const iterator& other) const { return other < *this; }
		constexpr b8 operator<=(const iterator& other) const { return !(*this > other); }
		constexpr b8 operator>=(const iterator& other) const { return !(*this < other); }
		constexpr b8 operator==(const iterator& other) const { return as_tuple() == other.as_tuple(); }
		constexpr b8 operator!=(const iterator& other) const { return !(*this == other); }
	};

	iterator Begin, End;
	F Map;

	constexpr iterator begin() const { return Begin; }
	constexpr iterator end() const { return End; }
	constexpr Range(const T& begin, const T& end) : Begin{ this, begin }, End{ this, end }
	{
		if constexpr (std::is_same_v<F, std::decay_t<decltype(RangeDefaultMap<T>)>>)
			Map = RangeDefaultMap<T>;
	}
	template <typename FT>
	constexpr Range(const T& begin, const T& end, FT&& map) : Begin{ this, begin }, End{ this, end }, Map{ map } { }
};

// deduction guides for optional mapping function
template <typename T>
Range(const T& begin, const T& end) -> Range<T, std::decay_t<decltype(RangeDefaultMap<T>)>>;
template <typename T, typename FT>
Range(const T& begin, const T& end, FT&& map) -> Range<T, std::decay_t<FT>>;

// NOTE: Only to be used for temporary POD* function arguments
template<typename T>
struct PtrArg
{
	T Value;
	inline explicit PtrArg(T v) : Value(v) {}

	inline constexpr operator T*() { return &Value; }
	inline constexpr operator const T*() const { return &Value; }
};

struct NonCopyable
{
	NonCopyable() = default;
	~NonCopyable() = default;

	NonCopyable(const NonCopyable&) = delete;
	NonCopyable& operator=(const NonCopyable&) = delete;
};

// NOTE: Breaking regular PascalCase naming convention for these basic vector types
//		 to treat them more like built-in types and because it's just easier to type

struct ivec2
{
	i32 x, y;

	ivec2() = default;
	explicit constexpr ivec2(i32 scalar) : x(scalar), y(scalar) {}
	constexpr ivec2(i32 x, i32 y) : x(x), y(y) {}
	constexpr ivec2(const ivec2& other) : x(other.x), y(other.y) {}

	constexpr b8 operator==(const ivec2& other) const { return (x == other.x) && (y == other.y); }
	constexpr b8 operator!=(const ivec2& other) const { return !(*this == other); }

	constexpr ivec2 operator+(const ivec2& other) const { return { (x + other.x), (y + other.y) }; }
	constexpr ivec2 operator-(const ivec2& other) const { return { (x - other.x), (y - other.y) }; }
	constexpr ivec2 operator*(const ivec2& other) const { return { (x * other.x), (y * other.y) }; }
	constexpr ivec2 operator/(const ivec2& other) const { return { (x / other.x), (y / other.y) }; }
	constexpr ivec2 operator*(const i32 scalar) const { return { (x * scalar), (y * scalar) }; }
	constexpr ivec2 operator/(const i32 scalar) const { return { (x / scalar), (y / scalar) }; }

	constexpr ivec2& operator+=(const ivec2& other) { *this = (*this + other); return *this; }
	constexpr ivec2& operator-=(const ivec2& other) { *this = (*this - other); return *this; }
	constexpr ivec2& operator*=(const ivec2& other) { *this = (*this * other); return *this; }
	constexpr ivec2& operator/=(const ivec2& other) { *this = (*this / other); return *this; }
	constexpr ivec2& operator*=(const i32 scalar) { *this = (*this * scalar); return *this; }
	constexpr ivec2& operator/=(const i32 scalar) { *this = (*this / scalar); return *this; }
	constexpr ivec2 operator-() const { return { -x, -y }; }

	inline i32& operator[](size_t index) { return (&x)[index]; }
	inline i32 operator[](size_t index) const { return (&x)[index]; }

	inline i32* data() { return &x; }
	inline const i32* data() const { return &x; }
};

struct vec2
{
	f32 x, y;

	vec2() = default;
	explicit constexpr vec2(f32 scalar) : x(scalar), y(scalar) {}
	constexpr vec2(f32 x, f32 y) : x(x), y(y) {}
	constexpr vec2(const vec2& other) : x(other.x), y(other.y) {}
	explicit constexpr vec2(const ivec2& other) : x(static_cast<f32>(other.x)), y(static_cast<f32>(other.y)) {}

	constexpr b8 operator==(const vec2& other) const { return (x == other.x) && (y == other.y); }
	constexpr b8 operator!=(const vec2& other) const { return !(*this == other); }

	constexpr vec2 operator+(const vec2& other) const { return { (x + other.x), (y + other.y) }; }
	constexpr vec2 operator-(const vec2& other) const { return { (x - other.x), (y - other.y) }; }
	constexpr vec2 operator*(const vec2& other) const { return { (x * other.x), (y * other.y) }; }
	constexpr vec2 operator/(const vec2& other) const { return { (x / other.x), (y / other.y) }; }
	constexpr vec2 operator*(const f32 scalar) const { return { (x * scalar), (y * scalar) }; }
	constexpr vec2 operator/(const f32 scalar) const { return { (x / scalar), (y / scalar) }; }

	constexpr vec2& operator+=(const vec2& other) { *this = (*this + other); return *this; }
	constexpr vec2& operator-=(const vec2& other) { *this = (*this - other); return *this; }
	constexpr vec2& operator*=(const vec2& other) { *this = (*this * other); return *this; }
	constexpr vec2& operator/=(const vec2& other) { *this = (*this / other); return *this; }
	constexpr vec2& operator*=(const f32 scalar) { *this = (*this * scalar); return *this; }
	constexpr vec2& operator/=(const f32 scalar) { *this = (*this / scalar); return *this; }
	constexpr vec2 operator-() const { return { -x, -y }; }

	inline f32& operator[](size_t index) { return (&x)[index]; }
	inline f32 operator[](size_t index) const { return (&x)[index]; }

	inline f32* data() { return &x; }
	inline const f32* data() const { return &x; }
};

constexpr vec2 operator*(const f32 scalar, const vec2& vec) { return { (vec.x * scalar), (vec.y * scalar) }; }

struct RGBA8
{
	u8 R, G, B, A;

	RGBA8() = default;
	explicit constexpr RGBA8(u8 scalar) : R(scalar), G(scalar), B(scalar), A(scalar) {}
	constexpr RGBA8(u8 x, u8 y, u8 z, u8 w) : R(x), G(y), B(z), A(w) {}
	constexpr RGBA8(const RGBA8& other) = default;
};

constexpr f32 PI = 3.14159265358979323846f;
constexpr f32 DegreesToRadians = 0.01745329251994329577f;
constexpr f32 RadiansToDegrees = 57.2957795130823208768f;

struct Angle
{
	f32 Radians;

	constexpr f32 ToRadians() const { return Radians; }
	constexpr f32 ToDegrees() const { return Radians * RadiansToDegrees; }
	static constexpr Angle FromRadians(f32 radians) { return Angle { radians }; }
	static constexpr Angle FromDegrees(f32 degrees) { return Angle { degrees * DegreesToRadians }; }

	constexpr Angle operator+(const Angle other) const { return { (Radians + other.Radians) }; }
	constexpr Angle operator-(const Angle other) const { return { (Radians - other.Radians) }; }
	constexpr Angle operator*(const Angle other) const { return { (Radians * other.Radians) }; }
	constexpr Angle operator/(const Angle other) const { return { (Radians / other.Radians) }; }
	constexpr Angle operator*(const f32 scalar) const { return { (Radians * scalar) }; }
	constexpr Angle operator/(const f32 scalar) const { return { (Radians / scalar) }; }

	constexpr Angle& operator+=(const Angle other) { *this = (*this + other); return *this; }
	constexpr Angle& operator-=(const Angle other) { *this = (*this - other); return *this; }
	constexpr Angle& operator*=(const Angle other) { *this = (*this * other); return *this; }
	constexpr Angle& operator/=(const Angle other) { *this = (*this / other); return *this; }
	constexpr Angle& operator*=(const f32 scalar) { *this = (*this * scalar); return *this; }
	constexpr Angle& operator/=(const f32 scalar) { *this = (*this / scalar); return *this; }
	constexpr Angle operator-() const { return { -Radians }; }
};

template <typename TScalar>
struct ComplexF {
	using Scalar = TScalar;
	std::complex<Scalar> cpx;

	ComplexF() = default;
	template <typename F>
	explicit constexpr ComplexF(F scalar) : cpx(static_cast<Scalar>(scalar)) {}

	// allow implicit conversion if Scalar can contains the values
	template <typename F, i8 = std::enable_if_t<!std::is_same_v<F, Scalar> && std::is_same_v<Scalar, std::common_type_t<F, Scalar>>, i8>{}>
	constexpr ComplexF(const ComplexF<F>& other)
		: cpx{ other.cpx.real(), other.cpx.imag() }
	{ }
	// otherwise only allow explicit conversion
	template <typename F, i64 = std::enable_if_t<!std::is_same_v<F, Scalar> && !std::is_same_v<Scalar, std::common_type_t<F, Scalar>>, i64>{}>
	explicit constexpr ComplexF(const ComplexF<F>&other)
		: cpx{ static_cast<Scalar>(other.cpx.real()), static_cast<Scalar>(other.cpx.imag()) }
	{ }

	constexpr ComplexF(Scalar x, Scalar y) : cpx(x, y) {}
	constexpr ComplexF(std::complex<Scalar> cpx) : cpx(cpx) {}
	constexpr ComplexF(const ComplexF& other) : cpx(other.cpx) {}
	ComplexF(const std::string& s) { std::istringstream iss(s); iss >> *this; }

	std::string toString() const {
		std::ostringstream oss;
		oss << *this;
		return oss.str();
	}
	// for TJA compatibility
	std::string toStringCompat(std::string_view separator = "") const {
		std::ostringstream oss;
		oss << std::noshowpos << this->GetRealPart();
		if (this->GetImaginaryPart() != 0)
			oss << separator << std::showpos << this->GetImaginaryPart() << 'i';
		return oss.str();
	}


	constexpr Scalar GetRealPart() const { return cpx.real(); }
	constexpr Scalar GetImaginaryPart() const { return cpx.imag(); }
	constexpr b8 IsReal() const { return cpx.imag() == .0f; }
	void SetRealPart(Scalar real) { cpx.real(real); }
	void SetImaginaryPart(Scalar imag) { cpx.imag(imag); }
	
	constexpr b8 operator==(const ComplexF& other) const { return cpx == other.cpx; }
	constexpr b8 operator!=(const ComplexF& other) const { return !(*this == other); }

	template <typename F, typename R = std::common_type_t<Scalar, F>>
	constexpr ComplexF<R> operator+(const ComplexF<F>& other) const { return { (ComplexF<R>(*this).cpx + ComplexF<R>(other).cpx) }; }
	template <typename F, typename R = std::common_type_t<Scalar, F>>
	constexpr ComplexF<R> operator-(const ComplexF<F>& other) const { return { (ComplexF<R>(*this).cpx - ComplexF<R>(other).cpx) }; }
	template <typename F, typename R = std::common_type_t<Scalar, F>>
	constexpr ComplexF<R> operator*(const ComplexF<F>& other) const { return { (ComplexF<R>(*this).cpx * ComplexF<R>(other).cpx) }; }
	template <typename F, typename R = std::common_type_t<Scalar, F>>
	constexpr ComplexF<R> operator/(const ComplexF<F>& other) const { return { (ComplexF<R>(*this).cpx / ComplexF<R>(other).cpx) }; }

	template <typename F, typename R = std::common_type_t<Scalar, F>>
	constexpr ComplexF<R> operator*(const F scalar) const { return { (ComplexF<R>(*this).cpx * scalar) }; }
	template <typename F, typename R = std::common_type_t<Scalar, F>>
	constexpr ComplexF<R> operator/(const F scalar) const { return { (ComplexF<R>(*this).cpx / scalar) }; }
	template <typename F, typename R = std::common_type_t<Scalar, F>>
	friend constexpr ComplexF<R> operator*(const F scalar, const ComplexF& complex) { return { (complex.cpx * scalar) }; }
	template <typename F, typename R = std::common_type_t<Scalar, F>>
	friend constexpr ComplexF<R> operator/(const F scalar, const ComplexF& complex) { return { (complex.cpx / scalar) }; }

	constexpr ComplexF& operator+=(const ComplexF& other) { *this = (*this + other); return *this; }
	constexpr ComplexF& operator-=(const ComplexF& other) { *this = (*this - other); return *this; }
	constexpr ComplexF& operator*=(const ComplexF& other) { *this = (*this * other); return *this; }
	constexpr ComplexF& operator/=(const ComplexF& other) { *this = (*this / other); return *this; }
	constexpr ComplexF& operator*=(const Scalar scalar) { *this = (*this * scalar); return *this; }
	constexpr ComplexF& operator/=(const Scalar scalar) { *this = (*this / scalar); return *this; }
	constexpr ComplexF operator-() const { return { -cpx }; }

#define PAT_APLUSB_RE "[+-]?(?:\\d+(?:\\.\\d*)?|\\.\\d+)(?:[eE][+-]?\\d+)?(?![iI.\\d])"
#define PAT_APLUSB_IM "[+-]?(?:\\d+(?:\\.\\d*)?|\\.\\d+)(?:[eE][+-]?\\d+)?[iI]"
#define PAT_APLUSB_IM_UNIT "[+-]?[iI]"
	static inline const std::regex PatPureImaginary = std::regex("^(?=[iI.\\d+-])(?:(" PAT_APLUSB_IM ")|(" PAT_APLUSB_IM_UNIT "))?$");
	static inline const std::regex PatComplex = std::regex("^(?=[iI.\\d+-])(" PAT_APLUSB_RE ")?\\s*(?:(" PAT_APLUSB_IM ")|(" PAT_APLUSB_IM_UNIT "))?$");
#undef PAT_APLUSB_RE
#undef PAT_APLUSB_IM
#undef PAT_APLUSB_IM_UNIT

	friend std::istream& operator>>(std::istream& in, ComplexF& value)
	{
		f32 real = 0.0f;
		f32 imag = 0.0f;
		std::string input;
		in >> input;

		std::smatch matches;

		if (std::regex_match(input, matches, PatComplex)) {
			if (matches[1].length() > 0) {
				real = std::stof(matches[1]);
			}
			if (matches[2].length() > 0) {
				imag = std::stof(matches[2]);
			}
			else if (matches[3].length() > 0) { // +i / -i / i
				imag = ((matches[3].first[0] == '-') ? -1 : 1);
			}
		}
		else {
			in.setstate(std::ios_base::failbit);
		}

		value.SetRealPart(real);
		value.SetImaginaryPart(imag);
		return in;
	}

	friend std::ostream& operator<< (std::ostream& out, const ComplexF& value)
	{
		f32 real = value.GetRealPart();
		f32 imag = value.GetImaginaryPart();

		if (imag == .0f) return out << real;
		else if (real == .0f) return out << imag << 'i';
		return out << real << (std::signbit(imag) ? "" : "+") << imag << 'i';
	}
};

using Complex = ComplexF<f32>;
using ComplexF64 = ComplexF<f64>;

static_assert(sizeof(ivec2) == sizeof(i32[2]));
static_assert(sizeof(vec2) == sizeof(f32[2]));
static_assert(sizeof(RGBA8) == sizeof(u8[4]));
static_assert(sizeof(Angle) == sizeof(f32));
static_assert(sizeof(Complex) == sizeof(typename Complex::Scalar[2]));

struct Rect
{
	vec2 TL;
	vec2 BR;

	Rect() = default;
	constexpr Rect(vec2 tl, vec2 br) : TL(tl), BR(br) {}
	static constexpr Rect FromTLSize(vec2 tl, vec2 size) { return Rect(tl, tl + size); }
	static constexpr Rect FromCenterSize(vec2 center, vec2 size) { vec2 half = (size * 0.5f); return Rect(center - half, center + half); }

	constexpr vec2 GetCenter() const { return (TL + BR) * 0.5f; }
	constexpr vec2 GetSize() const { return (BR - TL); }
	constexpr f32 GetWidth() const { return (BR.x - TL.x); }
	constexpr f32 GetHeight() const { return (BR.y - TL.y); }
	constexpr f32 GetArea() const { return (BR.x - TL.x) * (BR.y - TL.y); }
	constexpr vec2 GetTL() const { return TL; }
	constexpr vec2 GetTR() const { return vec2(BR.x, TL.y); }
	constexpr vec2 GetBL() const { return vec2(TL.x, BR.y); }
	constexpr vec2 GetBR() const { return BR; }
	constexpr vec2 GetMin() const { return vec2(((BR.x < TL.x) ? BR.x : TL.x), ((BR.y < TL.y) ? BR.y : TL.y)); }
	constexpr vec2 GetMax() const { return vec2(((TL.x < BR.x) ? BR.x : TL.x), ((TL.y < BR.y) ? BR.y : TL.y)); }

	constexpr b8 Contains(vec2 point) const { return (point.x >= TL.x) && (point.y >= TL.y) && (point.x < BR.x) && (point.y < BR.y); }
	constexpr b8 Contains(const Rect& rect) const { return (rect.TL.x >= TL.x) && (rect.TL.y >= TL.y) && (rect.BR.x <= BR.x) && (rect.BR.y <= BR.y); }
	constexpr b8 Overlaps(const Rect& rect) const { return (rect.TL.y < BR.y) && (rect.BR.y > TL.y) && (rect.TL.x < BR.x) && (rect.BR.x > TL.x); }

	constexpr Rect operator+(vec2 offset) const { return Rect(TL + offset, BR + offset); }
	constexpr Rect operator-(vec2 offset) const { return Rect(TL - offset, BR - offset); }
	constexpr Rect& operator+=(vec2 offset) { TL += offset; BR += offset; return *this; }
	constexpr Rect& operator-=(vec2 offset) { TL -= offset; BR -= offset; return *this; }
};

constexpr f32 GetAspectRatio(f32 width, f32 height) { return (height != 0.0f) ? (width / height) : 0.0f; }
constexpr f32 GetAspectRatio(vec2 value) { return GetAspectRatio(value.x, value.y); }
constexpr f32 GetAspectRatio(Rect value) { return GetAspectRatio(value.GetWidth(), value.GetHeight()); }

enum class EFitInside { Contain, Cover, Fill, None, ScaleDown };
std::pair<Rect, Rect> FitInside(vec2 sizeSrc, Rect drawnRectSrc, Rect rectTarget, EFitInside fit, std::optional<f32> aspectRatioTargetGiven = {});
static inline Rect FitInside(Rect rect, f32 aspectRatioTarget, EFitInside fit) { return FitInside(rect.GetSize(), rect, rect, fit, aspectRatioTarget).first; }

inline f32 Floor(f32 value) { return ::floorf(value); }
inline f64 Floor(f64 value) { return ::floor(value); }
inline f32 Round(f32 value) { return ::roundf(value); }
inline f64 Round(f64 value) { return ::round(value); }
inline f32 Ceil(f32 value) { return ::ceilf(value); }
inline f64 Ceil(f64 value) { return ::ceil(value); }
inline vec2 Floor(vec2 value) { return { Floor(value.x), Floor(value.y) }; }
inline vec2 Round(vec2 value) { return { Round(value.x), Round(value.y) }; }
inline vec2 Ceil(vec2 value) { return { Ceil(value.x), Ceil(value.y) }; }

template <typename T>
T Floor(T value, T resolution) { return Floor(value / resolution) * resolution; }
template <typename T>
T Round(T value, T resolution) { return Round(value / resolution) * resolution; }
template <typename T>
T Ceil(T value, T resolution) { return Ceil(value / resolution) * resolution; }

inline f32 Mod(f32 value, f32 modulo) { return ::fmodf(value, modulo); }
inline f64 Mod(f64 value, f64 modulo) { return ::fmod(value, modulo); }

constexpr u32 RoundUpToPowerOfTwo(u32 v) { v--; v |= v >> 1; v |= v >> 2; v |= v >> 4; v |= v >> 8; v |= v >> 16; v++; return v; }

inline f32 Sin(Angle value) { return ::sinf(value.Radians); }
inline f32 Cos(Angle value) { return ::cosf(value.Radians); }

inline Angle Atan2(f32 y, f32 x) { return Angle::FromRadians(::atan2f(y, x)); }
inline Angle AngleBetween(vec2 pointA, vec2 pointB) { return Atan2(pointA.y - pointB.y, pointA.x - pointB.x); }

inline vec2 Rotate(vec2 point, f32 sin, f32 cos) { return vec2((point.x * cos) - (point.y * sin), (point.x * sin) + (point.y * cos)); }
inline vec2 Rotate(vec2 point, Angle angle) { return Rotate(point, Sin(angle), Cos(angle)); }
inline vec2 RotateAround(vec2 point, vec2 pivot, Angle angle) { return Rotate(point - pivot, angle) + pivot; }

constexpr i32 Sign(i32 value) { return (value < 0) ? -1 : (value > 0) ? 1 : 0; }
constexpr f32 Sign(f32 value) { return (value < 0.0f) ? -1.0f : (value > 0.0f) ? 1.0f : 0.0f; }
constexpr f64 Sign(f64 value) { return (value < 0.0) ? -1.0 : (value > 0.0) ? 1.0 : 0.0; }
inline i8  Absolute(i8  value) { return (value >= static_cast<i8>(0)) ? value : -value; }
inline i16 Absolute(i16 value) { return (value >= static_cast<i16>(0)) ? value : -value; }
inline i32 Absolute(i32 value) { return (value >= static_cast<i32>(0)) ? value : -value; }
inline i64 Absolute(i64 value) { return (value >= static_cast<i64>(0)) ? value : -value; }
inline f32 Absolute(f32 value) { return ::fabsf(value); }
inline f64 Absolute(f64 value) { return ::fabs(value); }

template <typename F>
inline b8 ApproxmiatelySame(ComplexF<F> a, ComplexF<F> b, F threshold = 0.0001f) { return Absolute(a.GetRealPart() - b.GetRealPart()) < threshold && Absolute(a.GetImaginaryPart() - b.GetImaginaryPart()) < threshold; }
inline b8 ApproxmiatelySame(f32 a, f32 b, f32 threshold = 0.0001f) { return Absolute(a - b) < threshold; }
inline b8 ApproxmiatelySame(f64 a, f64 b, f64 threshold = 0.0001) { return Absolute(a - b) < threshold; }
inline b8 ApproxmiatelySame(vec2 a, vec2 b, f32 threshold = 0.0001f) { return ApproxmiatelySame(a.x, b.x, threshold) && ApproxmiatelySame(a.y, b.y, threshold); }
template <typename T, typename U, std::enable_if_t<std::is_same_v<T, U> || (std::is_integral_v<T> != std::is_integral_v<U>), bool> = true>
constexpr b8 ApproxmiatelySame(T a, U b, std::common_type_t<T, U> threshold = 1) { return std::abs(a - b) < threshold; }

constexpr f32 ToPercent(f32 value) { return (value * 100.0f); }
constexpr f32 FromPercent(f32 percent) { return (percent * 0.01f); }

template <typename T> constexpr T Min(T a, T b) { return (b < a) ? b : a; }
template <> constexpr ivec2 Min<ivec2>(ivec2 a, ivec2 b) { return { Min(a.x, b.x), Min(a.y, b.y) }; }
template <> constexpr vec2 Min<vec2>(vec2 a, vec2 b) { return { Min(a.x, b.x), Min(a.y, b.y) }; }

template <typename T> constexpr T Max(T a, T b) { return (a < b) ? b : a; }
template <> constexpr ivec2 Max<ivec2>(ivec2 a, ivec2 b) { return { Max(a.x, b.x), Max(a.y, b.y) }; }
template <> constexpr vec2 Max<vec2>(vec2 a, vec2 b) { return { Max(a.x, b.x), Max(a.y, b.y) }; }

template <typename T> constexpr T Clamp(T value, T min, T max) { return Min<T>(Max<T>(value, min), max); }
template <typename T> constexpr T ClampBot(T value, T min) { return Max<T>(value, min); }
template <typename T> constexpr T ClampTop(T value, T max) { return Min<T>(value, max); }

// directional range clamp
template <typename T> constexpr T RClamp(T value, T start, T end) { return (start <= end) ? Clamp(value, start, end) : Clamp(value, end, start); }
template <typename T> constexpr T RClampStart(T value, T start, T end) { return (start <= end) ? ClampBot(value, start) : ClampTop(value, end); }
template <typename T> constexpr T RClampEnd(T value, T start, T end) { return (start <= end) ? ClampTop(value, end) : ClampBot(value, start); }

template <typename T, typename F>
constexpr T Lerp(T start, T end, F t) { return start * (1.0f - t) + (end * t); }

template <typename T, typename F> // float, target
constexpr T LerpClamped(T start, T end, F t) { return Lerp<T>(start, end, Clamp(t, 0.0f, 1.0f)); }

template <typename T, typename U, typename = void>
constexpr b8 can_multiply_then_divide = false;
template <typename T, typename U>
constexpr b8 can_multiply_then_divide<T, U, std::void_t<decltype(std::declval<T>() * std::declval<U>() / std::declval<U>())>> = true;

template <typename T, typename S, std::enable_if_t<can_multiply_then_divide<T, S>, bool> = true> // source, target; when multiplying before dividing is possible
constexpr T ConvertRange(S oldStart, S oldEnd, T newStart, T newEnd, S value) { return (newStart + (newEnd - newStart) * (value - oldStart) / (oldEnd - oldStart)); }
template <typename T, typename S, std::enable_if_t<!can_multiply_then_divide<T, S>, bool> = true> // source, target
constexpr T ConvertRange(S oldStart, S oldEnd, T newStart, T newEnd, S value) { return (newStart + (newEnd - newStart) * ((value - oldStart) / (oldEnd - oldStart))); }

// NOTE: It's easy to accidentally misuse these in cases where (max < min) resulting in "incorrect" clamps
template <typename T, typename S>
constexpr T ConvertRangeClampInput(S oldMin, S oldMax, T newMin, T newMax, S value) { return ConvertRange<T>(oldMin, oldMax, newMin, newMax, Clamp<S>(value, oldMin, oldMax)); }
template <typename T, typename S>
constexpr T ConvertRangeClampOutput(S oldMin, S oldMax, T newMin, T newMax, S value) { return Clamp<T>(ConvertRange<T>(oldMin, oldMax, newMin, newMax, value), newMin, newMax); }

// directional range clamp
template <typename T, typename S>
constexpr T ConvertRangeRClampInput(S oldMin, S oldMax, T newMin, T newMax, S value) { return ConvertRange<T>(oldMin, oldMax, newMin, newMax, RClamp<S>(value, oldMin, oldMax)); }
template <typename T, typename S>
constexpr T ConvertRangeRClampOutput(S oldMin, S oldMax, T newMin, T newMax, S value) { return RClamp<T>(ConvertRange<T>(oldMin, oldMax, newMin, newMax, value), newMin, newMax); }
template <typename T, typename S>
constexpr T ConvertRangeRClampInOut(S oldMin, S oldMax, T newMin, T newMax, S value) { return RClamp<T>(ConvertRange<T>(oldMin, oldMax, newMin, newMax, RClamp<S>(value, oldMin, oldMax)), newMin, newMax); }

// interval operations
template <typename T>
constexpr b8 IntervalSameDirection(T aStart, T aEnd, T bStart, T bEnd) { return (aStart == aEnd) || (bStart == bEnd) || ((aStart <= aEnd) == (bStart <= bEnd)); }

template <typename T>
constexpr b8 IntervalIntersected(T aStart, T aEnd, T bStart, T bEnd)
{
	return IntervalSameDirection(aStart, aEnd, bStart, bEnd)
		&& ((aStart <= aEnd) ? (aStart <= bEnd && aEnd >= bStart) : (aStart >= bEnd && aEnd <= bEnd));
};

template <typename T, typename S>
constexpr std::pair<T, T> ConvertRangeInterval(S oldStart, S oldEnd, T newStart, T newEnd, S vStart, S vEnd)
{
	if (oldStart == oldEnd) {
		return IntervalIntersected(oldStart, oldEnd, vStart, vEnd) ? std::pair{ newStart, newEnd }
		: std::pair{ newStart * std::nan(""), newEnd * std::nan("") }; // impossible to intersect
	}
	if (std::isinf(oldStart))
		return std::pair{ (vStart == oldStart) ? newStart : newEnd, (vEnd == oldStart) ? newStart : newEnd };
	if (std::isinf(oldEnd))
		return std::pair{ (vStart == oldEnd) ? newEnd : newStart, (vEnd == oldEnd) ? newEnd : newStart };
	return std::pair{
		ConvertRange(oldStart, oldEnd, newStart, newEnd, vStart),
		ConvertRange(oldStart, oldEnd, newStart, newEnd, vEnd),
	};
};

constexpr Rect Intersect(const Rect& a, const Rect& b) { return Rect{ Max(a.TL, b.TL), Min(a.BR, b.BR) }; }

constexpr void AnimateExponentialF32(f32* inOutCurrent, f32 target, f32 animationSpeed, f32 deltaTime)
{
	// NOTE: If no time elapsed then no animation should take place
	if (deltaTime <= 0.0f) { return; }
	// NOTE: If the animation speed is "disabled" however it should always snap to its target immediately
	if (animationSpeed <= 0.0f) { *inOutCurrent = target; return; }

	const b8 targetIsLess = (target <= *inOutCurrent);
	*inOutCurrent += (target - *inOutCurrent) * animationSpeed * deltaTime;

	// NOTE Prevent overshooting the target resulting in unstable 'jittering' for high speed values
	*inOutCurrent = targetIsLess ? ClampBot(*inOutCurrent, target) : ClampTop(*inOutCurrent, target);
}

constexpr void AnimateExponentialVec2(vec2* inOutCurrent, vec2 target, f32 animationSpeed, f32 deltaTime)
{
	AnimateExponentialF32(&inOutCurrent->x, target.x, animationSpeed, deltaTime);
	AnimateExponentialF32(&inOutCurrent->y, target.y, animationSpeed, deltaTime);
}

constexpr f32 Dot(vec2 a, vec2 b) { return (a.x * b.x) + (a.y * b.y); }
constexpr f32 LengthSqr(vec2 value) { return Dot(value, value); }
inline f32 Length(vec2 value) { return std::sqrt(LengthSqr(value)); }
inline vec2 Normalize(vec2 value) { value / Length(value); }
inline f32 Distance(f32 a, f32 b) { return Absolute(a - b); }
inline f32 Distance(vec2 a, vec2 b) { return Length(a - b); }
inline vec2 LookAtDirection(vec2 from, vec2 target) { return Normalize(target - from); }
constexpr vec2 Reflect(vec2 value, vec2 normal) { return value - normal * Dot(value, normal) * 2; }

template <typename T>
struct BezierKeyFrame
{
	f32 Time; T Value, HandleL, HandleR;
	static constexpr BezierKeyFrame Linear(f32 time, T value) { return BezierKeyFrame { time, value, value, value }; }
};

using BezierKeyFrame1D = BezierKeyFrame<f32>;
using BezierKeyFrame2D = BezierKeyFrame<vec2>;

template <typename T>
constexpr T InterpolateCubicBezier(T pointA, T pointB, T pointC, T pointD, f32 t)
{
	const f32 invT = (1.0f - t);
	return
		(pointA * invT * invT * invT) +
		(pointB * 3.0f * invT * invT * t) +
		(pointC * 3.0f * invT * t * t) +
		(pointD *  t * t * t);
}

template <typename T>
constexpr T InterpolateCubicBezierKeys(const BezierKeyFrame<T>& left, const BezierKeyFrame<T>& right, f32 time)
{
	const f32 t = (time - left.Time) / ClampBot((right.Time - left.Time), 0.00001f);
	return InterpolateCubicBezier<T>(left.Value, left.HandleR, right.HandleL, right.Value, t);
}

template <typename T>
constexpr T SampleBezierFCurve(const BezierKeyFrame<T>* keys, size_t keyCount, f32 time)
{
	if (keyCount == 0) return T(0.0f);
	if (keyCount == 1) return keys[0].Value;

	const BezierKeyFrame<T>& first = keys[0];
	const BezierKeyFrame<T>& last = keys[keyCount - 1];
	if (time <= first.Time) return first.Value;
	if (time >= last.Time) return last.Value;

	const BezierKeyFrame<T>* keyL = &keys[0];
	const BezierKeyFrame<T>* keyR = &keys[0];
	for (size_t i = 1; i < keyCount; i++)
	{
		keyR = &keys[i];
		if (keyR->Time >= time)
			break;
		keyL = keyR;
	}

	return InterpolateCubicBezierKeys<T>(*keyL, *keyR, time);
}

template <typename T, size_t KeyCount>
constexpr T SampleBezierFCurve(const BezierKeyFrame<T>(&keys)[KeyCount], f32 time)
{
	return SampleBezierFCurve<T>(keys, KeyCount, time);
}

// NOTE: Just a quick wrapper for std::remove_if from <algorithm>, also breaking naming convention because this should really just be part of the standard
template <typename T, typename Pred>
inline void erase_remove_if(T& container, Pred pred)
{
	container.erase(std::remove_if(container.begin(), container.end(), pred), container.end());
}

struct Time
{
	f64 Seconds;

	Time() = default;
	constexpr explicit Time(f64 sec) : Seconds(sec) {}

	static constexpr Time Zero() { return Time(0.0); }
	static constexpr Time FromMin(f64 min) { return Time(min * 60.0); }
	static constexpr Time FromSec(f64 sec) { return Time(sec); }
	static constexpr Time FromMS(f64 ms) { return Time(ms / 1000.0); }
	static constexpr Time FromFrames(f64 frames, f64 fps = 60.0) { return Time(frames / fps); }

	constexpr f64 ToMin() const { return Seconds / 60.0; }
	constexpr f32 ToMin_F32() const { return static_cast<f32>(ToMin()); }
	constexpr f64 ToSec() const { return Seconds; }
	constexpr f32 ToSec_F32() const { return static_cast<f32>(ToSec()); }
	constexpr f64 ToMS() const { return Seconds * 1000.0; }
	constexpr f32 ToMS_F32() const { return static_cast<f32>(ToMS()); }
	constexpr f32 ToFrames(f32 fps = 60.0f) const { return static_cast<f32>(Seconds * static_cast<f64>(fps)); }

	constexpr b8 operator==(const Time& other) const { return Seconds == other.Seconds; }
	constexpr b8 operator!=(const Time& other) const { return Seconds != other.Seconds; }
	constexpr b8 operator<=(const Time& other) const { return Seconds <= other.Seconds; }
	constexpr b8 operator>=(const Time& other) const { return Seconds >= other.Seconds; }
	constexpr b8 operator<(const Time& other) const { return Seconds < other.Seconds; }
	constexpr b8 operator>(const Time& other) const { return Seconds > other.Seconds; }

	constexpr Time operator+(const Time& other) const { return FromSec(Seconds + other.Seconds); }
	constexpr Time operator-(const Time& other) const { return FromSec(Seconds - other.Seconds); }

	constexpr Time& operator+=(const Time& other) { Seconds += other.Seconds; return *this; }
	constexpr Time& operator-=(const Time& other) { Seconds -= other.Seconds; return *this; }

	constexpr Time operator*(const f64 other) const { return FromSec(Seconds * other); }
	constexpr Time operator*(const i32 other) const { return FromSec(Seconds * other); }

	constexpr f64 operator/(const Time& other) const { return Seconds / other.Seconds; }
	constexpr Time operator/(const f64 other) const { return Time::FromSec(Seconds / other); }

	constexpr Time operator+() const { return Time(+Seconds); }
	constexpr Time operator-() const { return Time(-Seconds); }

	i32 ToString(char* outBuffer, size_t bufferSize, b8 roundTrip = false, int minSecPostDigits = 3) const;
	std::string ToString(b8 roundTrip = false, int minSecPostDigits = 3) const;
	static Time FromString(cstr inBuffer);
};

constexpr Time abs(Time time) { return Time::FromSec(abs(time.Seconds)); }
template <typename T>
constexpr auto operator*(T&& v, Time time) { return time * v; }

struct Date
{
	// NOTE: This struct is only intended for quick string formatting and version checks so the storage format matches that of how a human would write it
	i16 Year; // NOTE: [0000-9999]
	i8 Month; // NOTE: [01-12]
	i8 Day;   // NOTE: [01-31]

	static constexpr Date Zero() { return Date {}; }
	constexpr b8 operator==(const Date& o) const { return (Year == o.Year) && (Month == o.Month) && (Day == o.Day); }
	constexpr b8 operator!=(const Date& o) const { return !(*this == o); }
	constexpr b8 operator<=(const Date& o) const { return (*this < o) || (*this == o); }
	constexpr b8 operator>=(const Date& o) const { return (*this > o) || (*this == o); }
	constexpr b8 operator<(const Date& o) const { return (Year < o.Year || Year == o.Year && (Month < o.Month || Month == o.Month && (Day < o.Day))); }
	constexpr b8 operator>(const Date& o) const { return !(*this < o) && (*this != o); }

	static Date GetToday();

	i32 ToString(char* outBuffer, size_t bufferSize, char separator) const;
	std::string ToString(char separator = '/') const;
	static Date FromString(cstr inBuffer);
};

static_assert(sizeof(Date) == sizeof(u32));

struct CPUTime
{
	i64 Ticks;

	CPUTime() = default;
	constexpr explicit CPUTime(i64 ticks) : Ticks(ticks) {}

	static CPUTime GetNow();
	static CPUTime GetNowAbsolute();
	static Time DeltaTime(const CPUTime& startTime, const CPUTime& endTime);
};

struct CPUStopwatch
{
	b8 IsRunning = false;
	CPUTime StartTime = {};

	inline void Start() { if (!IsRunning) { StartTime = CPUTime::GetNow(); IsRunning = true; } }
	inline Time Restart() { const Time elapsed = Stop(); Start(); return elapsed; }
	inline Time Stop() { const Time elapsed = GetElapsed(); IsRunning = false; StartTime = {}; return elapsed; }
	inline Time GetElapsed() const { return IsRunning ? CPUTime::DeltaTime(StartTime, CPUTime::GetNow()) : Time::Zero(); }

	static CPUStopwatch StartNew() { CPUStopwatch out; out.Start(); return out; }
};

enum class Endianness : u8
{
	Little,
	Big,
	Native = Little,
	Count
};

struct SemanticVersion
{
	u32 Major;
	u32 Minor;
	u32 Patch;
};
