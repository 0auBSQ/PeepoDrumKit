#pragma once
#include "core_types.h"
#include <charconv>
#include <string>
#include <string_view>
#include <utility>

// NOTE: Runs the danger of double evaluating the string expression but I'm starting to get really tired of manually typing out the size cast
#define StrViewFmtString "%.*s"
#define FmtStrViewArgs(stringView) static_cast<i32>(Size(stringView)), Data(stringView)

template <typename CharT, expect_type_t<CharT, char> = true>
size_t Size(CharT* str) { return std::strlen(str); }
template <typename StrT, expect_type_t<StrT, std::string_view, std::string> = true>
size_t Size(StrT&& str) { return std::size(str); }

template <typename CharT, expect_type_t<CharT, char> = true>
auto Data(CharT* str) { return str; }
template <typename StrT, expect_type_t<StrT, std::string_view, std::string> = true>
auto Data(StrT&& str) { return std::data(str); }

constexpr cstr BoolToCStr(b8 value) { return value ? "true" : "false"; }

// NOTE: To correctly handle potentially missing null terminator in a fixed-sized char[] buffer
template <size_t BufferSize>
inline std::string_view FixedBufferStringView(const char(&buffer)[BufferSize]) { return std::string_view(buffer, ::strnlen(buffer, BufferSize)); }
inline std::string_view FixedBufferStringView(const char* buffer, size_t bufferSize) { return std::string_view(buffer, ::strnlen(buffer, bufferSize)); }

template <size_t BufferSize>
inline std::wstring_view FixedBufferWStringView(const wchar_t(&buffer)[BufferSize]) { return std::wstring_view(buffer, ::wcsnlen(buffer, BufferSize)); }
inline std::wstring_view FixedBufferWStringView(const wchar_t* buffer, size_t bufferSize) { return std::wstring_view(buffer, ::wcsnlen(buffer, bufferSize)); }

template <size_t BufferSize>
inline void CopyStringViewIntoFixedBuffer(char(&buffer)[BufferSize], std::string_view stringToCopy)
{
	const size_t length = Min(stringToCopy.size() + 1, BufferSize) - 1;
	::memcpy(buffer, stringToCopy.data(), length);
	buffer[length] = '\0';
}
inline void CopyStringViewIntoFixedBuffer(char* buffer, size_t bufferSize, std::string_view stringToCopy)
{
	const size_t length = Min(stringToCopy.size() + 1, bufferSize) - 1;
	::memcpy(buffer, stringToCopy.data(), length);
	buffer[length] = '\0';
}

// NOTE: Following the "UTF-8 Everywhere" guidelines
namespace UTF8
{
	// NOTE: https://docs.microsoft.com/en-us/globalization/encoding/byte-order-mark
	constexpr const char BOM_UTF8[3] = { '\xEF', '\xBB', '\xBF' };
	constexpr const char BOM_UTF16_LE[2] = { '\xFF', '\xFE' };
	constexpr const char BOM_UTF16_BE[2] = { '\xFE', '\xFF' };
	constexpr const char BOM_UTF32_LE[4] = { '\xFF', '\xFE', '\x00', '\x00' };
	constexpr const char BOM_UTF32_BE[4] = { '\x00', '\x00', '\xFE', '\xFF' };

	constexpr b8 HasBOM(std::string_view input) { return (input.size() >= sizeof(BOM_UTF8)) && (input.substr(0, sizeof(BOM_UTF8)) == std::string_view(BOM_UTF8, sizeof(BOM_UTF8))); }
	constexpr std::string_view TrimBOM(std::string_view inputWithBOM) { return inputWithBOM.substr(sizeof(BOM_UTF8)); }

	// NOTE: Convert UTF-16 to UTF-8
	std::string Narrow(std::wstring_view utf16Input);

	// NOTE: Convert UTF-8 to UTF-16
	std::wstring Widen(std::string_view utf8Input);

	// NOTE: To avoid needless heap allocations for temporary wchar_t C-API function arguments
	//		 Example: DummyU16FuncW(UTF8::WideArg(stringU8).c_str(), ...)
	class WideArg : NonCopyable
	{
	public:
		WideArg(std::string_view utf8Input);
		const wchar_t* c_str() const;

	private:
		std::unique_ptr<wchar_t[]> heapBuffer;
		wchar_t stackBuffer[260];
		int convertedLength;
	};

	std::string FromShiftJIS(std::string_view shiftJISInput);
}

namespace ShiftJIS
{
	// NOTE: Convert UTF-16 to Shift-JIS
	std::string Narrow(std::wstring_view utf16Input);

	// NOTE: Convert SHIFT-JIS to UTF-16
	std::wstring Widen(std::string_view shiftJISInput);

	std::string FromUTF8(std::string_view utf8Input);
}

namespace ASCII
{
	constexpr char WhitespaceCharacters[] = " \t\r\n";
	constexpr char CaseDifference = ('A' - 'a');
	constexpr char LowerCaseMin = 'a', LowerCaseMax = 'z';
	constexpr char UpperCaseMin = 'A', UpperCaseMax = 'Z';

	constexpr b8 IsWhitespace(char c) { return (c == ' ' || c == '\t' || c == '\r' || c == '\n'); }
	constexpr b8 IsAllWhitespace(std::string_view v) { for (const char c : v) { if (!IsWhitespace(c)) return false; } return true; }

	constexpr b8 IsLowerCase(char c) { return (c >= LowerCaseMin && c <= LowerCaseMax); }
	constexpr b8 IsUpperCase(char c) { return (c >= UpperCaseMin && c <= UpperCaseMax); }
	constexpr char ToLowerCase(char c) { return IsUpperCase(c) ? (c - CaseDifference) : c; }
	constexpr char ToUpperCase(char c) { return IsLowerCase(c) ? (c + CaseDifference) : c; }

	constexpr b8 MatchesInsensitive(std::string_view a, std::string_view b)
	{
		if (a.size() != b.size())
			return false;

		for (auto i = 0; i < a.size(); i++)
		{
			if (ASCII::ToLowerCase(a[i]) != ASCII::ToLowerCase(b[i]))
				return false;
		}
		return true;
	}

	constexpr b8 StartsWith(std::string_view v, char prefix) { return (!v.empty() && v.front() == prefix); }
	constexpr b8 StartsWith(std::string_view v, std::string_view prefix) { return (v.size() >= prefix.size() && (v.substr(0, prefix.size()) == prefix)); }
	constexpr b8 StartsWithInsensitive(std::string_view v, std::string_view prefix) { return (v.size() >= prefix.size() && MatchesInsensitive(v.substr(0, prefix.size()), prefix)); }
	constexpr b8 EndsWith(std::string_view v, char suffix) { return (!v.empty() && v.back() == suffix); }
	constexpr b8 EndsWith(std::string_view v, std::string_view suffix) { return (v.size() >= suffix.size() && (v.substr(v.size() - suffix.size()) == suffix)); }
	constexpr b8 EndsWithInsensitive(std::string_view v, std::string_view suffix) { return (v.size() >= suffix.size() && MatchesInsensitive(v.substr(v.size() - suffix.size()), suffix)); }

	constexpr std::string_view TrimLeft(std::string_view v, size_t maxTrimmed = SIZE_MAX)
	{
		auto searchLimit = std::min(v.size(), maxTrimmed);
		size_t nonWS = v.substr(0, searchLimit).find_first_not_of(WhitespaceCharacters);
		return v.substr((nonWS == std::string_view::npos) ? searchLimit : nonWS);
	}
	constexpr std::string_view TrimRight(std::string_view v, size_t maxTrimmed = SIZE_MAX)
	{
		auto searchHead = v.size() - std::min(v.size(), maxTrimmed);
		size_t nonWS = v.substr(searchHead).find_last_not_of(WhitespaceCharacters);
		return v.substr(0, (nonWS == std::string_view::npos) ? searchHead : searchHead + nonWS + 1);
	}
	constexpr std::string_view Trim(std::string_view v) { return TrimRight(TrimLeft(v)); }
	constexpr std::string_view TrimPrefix(std::string_view v, std::string_view prefix) { return StartsWith(v, prefix) ? v.substr(prefix.size(), v.size() - prefix.size()) : v; }
	constexpr std::string_view TrimPrefixInsensitive(std::string_view v, std::string_view prefix) { return StartsWithInsensitive(v, prefix) ? v.substr(prefix.size(), v.size() - prefix.size()) : v; }
	constexpr std::string_view TrimSuffix(std::string_view v, std::string_view suffix) { return EndsWith(v, suffix) ? v.substr(0, v.size() - suffix.size()) : v; }
	constexpr std::string_view TrimSuffixInsensitive(std::string_view v, std::string_view suffix) { return EndsWithInsensitive(v, suffix) ? v.substr(0, v.size() - suffix.size()) : v; }

	// both `ControlFlow::Fallthrough` & `ControlFlow::ContinueFromNext` go to the next line
	template <typename Func>
	ControlFlow ForEachLineInMultiLineString(std::string_view multiLineString, b8 includeEmptyTrailingLine, Func perLineFunc)
	{
		const char* const begin = multiLineString.data();
		const char* const end = multiLineString.data() + multiLineString.size();
		const char* readHead = begin;
		const char* lineBegin = begin;

		if (includeEmptyTrailingLine && begin == end) {
			auto res = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perLineFunc, std::string_view(begin, 0));
			if (res >= ControlFlow::Break)
				return (res == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Fallthrough;
		}

		while (readHead < end)
		{
			if (&readHead[1] == end)
			{
				const char* lineEnd = end;
				if (auto res = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perLineFunc, std::string_view(lineBegin, (lineEnd - lineBegin)));
					res >= ControlFlow::Break
					)
					return (res == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Fallthrough;

				if (includeEmptyTrailingLine && &lineEnd[-1] >= begin && lineEnd[-1] == '\n') {
					auto res = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perLineFunc, std::string_view(lineEnd, 0));
					if (res >= ControlFlow::Break)
						return (res == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Fallthrough;
				}
			}
			else if (readHead[0] == '\n')
			{
				const char* lineEnd = (&readHead[-1] >= begin && readHead[-1] == '\r') ? (readHead - 1) : readHead;
				auto res = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perLineFunc, std::string_view(lineBegin, (lineEnd - lineBegin)));
				if (res >= ControlFlow::Break)
					return (res == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Fallthrough;
				lineBegin = (readHead + 1);
			}
			readHead++;
		}
		return ControlFlow::Fallthrough;
	}

	// both `ControlFlow::Fallthrough` & `ControlFlow::ContinueFromNext` go to the next item
	template <typename Func>
	ControlFlow ForEachInCharSeparatedList(std::string_view separatedList, char separator, Func perValueFunc)
	{
		for (size_t absoluteIndex = 0; absoluteIndex < separatedList.size(); absoluteIndex++)
		{
			const std::string_view separatedValue = separatedList.substr(absoluteIndex, separatedList.find_first_of(separator, absoluteIndex) - absoluteIndex);
			auto res = InvokeWithDefaultReturn<ControlFlow::Fallthrough>(perValueFunc, separatedValue);
			if (res >= ControlFlow::Break)
				return (res == ControlFlow::Return) ? ControlFlow::Return : ControlFlow::Fallthrough;
			absoluteIndex += separatedValue.size();
		}
		return ControlFlow::Fallthrough;
	}

	template <typename Func>
	ControlFlow ForEachInCommaSeparatedList(std::string_view commaSeparatedList, Func perValueFunc) { return ForEachInCharSeparatedList(commaSeparatedList, ',', perValueFunc); }

	template <typename Func>
	ControlFlow ForEachInSpaceSeparatedList(std::string_view spaceSeparatedList, Func perValueFunc) { return ForEachInCharSeparatedList(spaceSeparatedList, ' ', perValueFunc); }

	// { sign, whole, point, exp, end }
	template <typename CharT, expect_type_t<CharT, char> = true>
	auto DecomposeCharsFloating(CharT* begin, CharT* end)
	{
		if (end <= begin || tolower(*begin) == 'i' || tolower(*begin) == 'n') // inf, nan
			return std::tuple{ end, end, end, end, end };
		// decompose into (sign) + pre-digits + (point + (post-digits)) + (e + exponential)
		auto* beg = (*begin == '+' || *begin == '-') ? begin + 1 : begin;
		auto* point = static_cast<CharT*>(memchr(begin, '.', end - begin));
		auto* exp = static_cast<CharT*>(memchr(begin, 'e', end - begin));
		if (!exp)
			exp = end;
		if (!point)
			point = exp;
		return std::tuple{ begin, beg, point, exp, end };
	}

	template <typename T>
	constexpr b8 TryParsePrimitive(std::string_view string, T& out)
	{
		const std::from_chars_result result = std::from_chars(string.data(), string.data() + string.size(), out);
		const b8 hasNoError = (result.ec == std::errc{});
		const b8 parsedFully = (result.ptr == string.data() + string.size());

		return hasNoError && parsedFully;
	}

	constexpr b8 TryParse(std::string_view string, u32& out) { return TryParsePrimitive(string, out); }
	constexpr b8 TryParse(std::string_view string, i32& out) { return TryParsePrimitive(string, out); }
	constexpr b8 TryParse(std::string_view string, u64& out) { return TryParsePrimitive(string, out); }
	constexpr b8 TryParse(std::string_view string, i64& out) { return TryParsePrimitive(string, out); }
	constexpr b8 TryParse(std::string_view string, f32& out) { return TryParsePrimitive(string, out); }
	constexpr b8 TryParse(std::string_view string, f64& out) { return TryParsePrimitive(string, out); }

	template <typename F>
	constexpr b8 TryParse(std::string_view string, ComplexF<F>& out) {
		std::istringstream in(std::string{ string });
		in >> out;
		return static_cast<bool>(in); // allow eof, reject fail & bad
	}

	constexpr size_t MaxToStringBufferSize = 256;

	// for F returning std::to_chars_result
	template <typename F, expect_type_t<std::invoke_result_t<F, char*, char*>, std::to_chars_result> = true>
	constexpr std::string ToStringWithFixedBufferInput(F&& to_string)
	{
		std::string string;
		for (size_t size = 8;;) {
			string.resize(size);
			// will reattempt, do not std::move
			const std::to_chars_result result = to_string(string.data(), string.data() + string.size());
			if (result.ec == std::errc::value_too_large && size < MaxToStringBufferSize) {
				size *= 2;
				continue;
			}
			if (result.ec == std::errc{})
				string.resize(result.ptr - string.data());
			else
				string = ""; // empty for error
			break;
		}

		return string;
	}

	// for F returning string length if success and negative if failure
	template <typename F, std::enable_if_t<std::is_signed_v<std::invoke_result_t<F, char*, char*>>, bool> = true>
	constexpr std::string ToStringWithFixedBufferInput(F&& to_string)
	{
		return ASCII::ToStringWithFixedBufferInput([&](auto&& begin, auto&& end)
		{
			std::to_chars_result result = {};
			if (auto res = to_string(begin, end); res < 0) {
				result.ec = std::errc::value_too_large;
				result.ptr = begin;
			}
			else {
				result.ptr = begin + res;
			}
			return result;
		});
	}

	template <typename T>
	std::to_chars_result ToCharsFloating(char* begin, char* end, const T& in, b8 roundTrip = true, int minPreDigits = 0, int minPostDigits = 0, std::chars_format format = std::chars_format::general)
	{
		int precision = -1;
		for (;;) {
			std::to_chars_result result = (precision < 0) ? std::to_chars(begin, end, in)
				: std::to_chars(begin, end, in, format, precision);
			if (result.ec != std::errc{} || !std::isfinite(in) || (roundTrip && minPreDigits <= 1 && minPostDigits <= 0))
				return result; // error or non-digit

			// decompose into (sign) + pre-digits + (point + (post-digits)) + (e + exponential)
			auto [sign, beg, point, exp, pEnd] = DecomposeCharsFloating(begin, result.ptr);
			if (sign == pEnd) // non-digit
				return result;
			const auto prePointDigits = point - beg;
			const auto postPointDigits = std::max(static_cast<ptrdiff_t>(0), exp - point - 1);

			// fill or (for post digits) truncate
			for (auto& [pBase, fillRaw] : { std::tuple{ &exp, minPostDigits - postPointDigits }, std::tuple{ &beg, minPreDigits - prePointDigits } }) {
				auto fill = fillRaw;
				if (!(pBase == &exp && !roundTrip))
					fill = std::max(static_cast<ptrdiff_t>(0), fill);
				if (precision < 0 && fill < 0) { // re-convert with rounding for the correct post digits
					auto preDigits = point - beg;
					auto postDigitsFilled = std::max(static_cast<ptrdiff_t>(0), exp - point - 1 + fill);
					precision = ((format & std::chars_format::general) == std::chars_format::general) ? std::max(static_cast<ptrdiff_t>(0), preDigits + postDigitsFilled)
						: postDigitsFilled;
					goto continue_rounded;
				}
				b8 fillDot = (pBase == &exp && point == exp && fill > 0);
				if (result.ptr + fill + fillDot > end) {
					result.ec = std::errc::value_too_large;
					return result;
				}
				std::move(*pBase, result.ptr, *pBase + fill + fillDot);
				if (fillDot)
					**pBase = '.';
				if (fill > 0)
					std::fill(*pBase + fillDot, *pBase + fill + fillDot, '0');
				for (auto** pp : { &result.ptr, &exp, &point }) {
					if (*pp < *pBase)
						break;
					*pp += fill + fillDot;
				}
			}
			return result;
		continue_rounded:
			;
		}
	}

	template <typename T, typename... Args>
	std::string ToStringPrimitive(T&& in, Args&&... args)
	{
		return ToStringWithFixedBufferInput([&](const auto& begin, const auto& end) { return std::to_chars(begin, end, in, args...); });
	}

	template <typename T>
	std::string ToStringFloating(T&& in, b8 roundTrip = true, int minPreDigits = 0, int minPostDigits = 0)
	{
		return ToStringWithFixedBufferInput([&](auto&& begin, auto&& end) { return ToCharsFloating(begin, end, in, roundTrip, minPreDigits, minPostDigits); });
	}

	inline std::string ToString(const u32& in) { return ToStringPrimitive(in); }
	inline std::string ToString(const i32& in) { return ToStringPrimitive(in); }
	inline std::string ToString(const u64& in) { return ToStringPrimitive(in); }
	inline std::string ToString(const i64& in) { return ToStringPrimitive(in); }
	inline std::string ToString(const f32& in, b8 roundTrip = true, int minPreDigits = 0, int minPostDigits = 0) { return ToStringFloating(in, roundTrip, minPreDigits, minPostDigits); }
	inline std::string ToString(const f64& in, b8 roundTrip = true, int minPreDigits = 0, int minPostDigits = 0) { return ToStringFloating(in, roundTrip, minPreDigits, minPostDigits); }
	inline std::string ToString(const void* in) { return ToStringPrimitive(reinterpret_cast<uintptr_t>(in), 16); }

	template <typename F>
	std::string ToString(const ComplexF<F>& in, b8 roundTrip = true, int minPreDigits = 0, int minPostDigits = 0)
	{
		auto result = ToStringFloating(in.GetRealPart(), roundTrip, minPreDigits, minPostDigits);
		const auto imag = in.GetImaginaryPart();
		if (imag != 0) result += (imag < 0 ? "" : "+") + ToStringFloating(imag, roundTrip, minPreDigits, minPostDigits) + "i";
		return result;
	}

	// method ToString()
	template <typename T, typename... Args, typename = decltype(std::declval<T>().ToString(std::declval<Args>()...))>
	decltype(auto) ToString(const T& in, Args&&... args) { return in.ToString(std::forward<Args>(args)...); }

	// enum to string
	template <typename EnumType, typename = std::enable_if_t<std::is_enum_v<EnumType>>>
	constexpr decltype(auto) ToString(EnumType enumValue) { return IndexOr(EnumToIndex(enumValue), EnumNames<EnumType>, ""); }

	// no-op
	template <typename StrT, expect_type_t<StrT, cstr, std::string_view, std::string> = true>
	StrT ToString(StrT&& in) { return in; }

	// https://stackoverflow.com/questions/7035825/regular-expression-for-a-language-tag-as-defined-by-bcp47
#define IETF_ "_" // delim
#define IETF_REGULAR "(art" IETF_ "lojban|cel" IETF_ "gaulish|no" IETF_ "bok|no" IETF_ "nyn|zh" IETF_ "guoyu|zh" IETF_ "hakka|zh" IETF_ "min|zh" IETF_ "min" IETF_ "nan|zh" IETF_ "xiang)"
#define IETF_IRREGULAR "(en" IETF_ "GB" IETF_ "oed|i" IETF_ "ami|i" IETF_ "bnn|i" IETF_ "default|i" IETF_ "enochian|i" IETF_ "hak|i" IETF_ "klingon|i" IETF_ "lux|i" IETF_ "mingo|i" IETF_ "navajo|i" IETF_ "pwn|i" IETF_ "tao|i" IETF_ "tay|i" IETF_ "tsu|sgn" IETF_ "BE" IETF_ "FR|sgn" IETF_ "BE" IETF_ "NL|sgn" IETF_ "CH" IETF_ "DE)"
#define IETF_GRANDFATHERED "(?:" IETF_IRREGULAR "|" IETF_REGULAR ")"
#define IETF_PRIVATEUSE "(?:[xX](" IETF_ "[A-Za-z0-9]{1,8})+)"
#define IETF_SINGLETON "[0-9A-WY-Za-wy-z]"
#define IETF_EXTENSION "(?:" IETF_SINGLETON "(" IETF_ "[A-Za-z0-9]{2,8})+)"
#define IETF_VARIANT "(?:[A-Za-z0-9]{5,8}|[0-9][A-Za-z0-9]{3})"
#define IETF_REGION "(?:[A-Za-z]{2}|[0-9]{3})"
#define IETF_SCRIPT "(?:[A-Za-z]{4})"
#define IETF_EXTLANG "(?:[A-Za-z]{3}(" IETF_ "[A-Za-z]{3}){0,2})"
#define IETF_LANGUAGE "(?:([A-Za-z]{2,3}(" IETF_ IETF_EXTLANG ")?)|[A-Za-z]{4}|[A-Za-z]{5,8})"
#define IETF_LANGTAG "(" IETF_LANGUAGE "(" IETF_ IETF_SCRIPT ")?" "(" IETF_ IETF_REGION ")?" "(" IETF_ IETF_VARIANT ")*" "(" IETF_ IETF_EXTENSION ")*" "(" IETF_ IETF_PRIVATEUSE ")?" ")"
#define IETF_LANGUAGETAG "^(" IETF_GRANDFATHERED "|" IETF_LANGTAG "|" IETF_PRIVATEUSE ")$"
	static const std::regex PatIETFLangTagForTJA = std::regex(IETF_LANGUAGETAG, std::regex::icase);

	constexpr char IETFLangTagToTJALangTag(char c) { return ASCII::IsWhitespace(c) ? '\0' : (c == '-') ? '_' : ASCII::ToUpperCase(c); }
	static inline std::string IETFLangTagToTJALangTag(std::string&& lang)
	{
		char* pc = &lang[0];
		for (char& c : lang) {
			if (char nc = IETFLangTagToTJALangTag(c); nc != '\0')
				*pc++ = nc;
		}
		lang.resize(pc - &lang[0]);
		return lang;
	}
	static inline std::string IETFLangTagToTJALangTag(std::string_view lang) { return IETFLangTagToTJALangTag(std::string{ lang }); }
}
