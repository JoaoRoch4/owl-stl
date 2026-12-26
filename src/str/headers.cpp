// SPDX-License-Identifier: BSD-3-Clause
// owl::str checked when owl-stl itself is built; never linked.
#include <concepts>
#include <filesystem>
#include <string>
#include <string_view>

#include "owl/str.h"

namespace {

using owl::str;

// The system's own, and one of each kind.
static_assert(std::derived_from<str<>, std::filesystem::path::string_type>);
static_assert(std::derived_from<str<wchar_t>, std::wstring>);
static_assert(std::derived_from<str<std::string_view>, std::string>);
static_assert(std::same_as<decltype(str("a")), str<>>);
static_assert(std::convertible_to<str<wchar_t*>, wchar_t*>);
static_assert(std::convertible_to<const str<const char*>&, const char*>);
static_assert(!owl::text<int> && !owl::text<char>);

// GCC 13 can't follow a std::string that is inherited through a constant.
#ifdef __clang__
// An accent (2 bytes), a sign (3) and an owl (4; a pair in UTF-16).
constexpr std::u8string_view kText = u8"ç€🦉!";
static_assert(str<char16_t>(kText) == u"ç€🦉!");
static_assert(str<char32_t>(kText) == U"ç€🦉!");
static_assert(str<wchar_t>(kText) == L"ç€🦉!");
static_assert(str<char8_t>(std::u16string_view(u"ç€🦉!")) == kText);
static_assert(str<char8_t>(std::wstring_view(L"ç€🦉!")) == kText);
static_assert(str<char>(str<wchar_t>(kText)).size() == 10);
static_assert(str<wchar_t>(str<char>(kText)).to<char8_t>() == kText);

// What is broken: a byte that begins nothing, a character cut short, one longer
// than it needs to be, half a pair, and one no Unicode has.
static_assert(str<char16_t>("a\xFF"
                            "b") == u"a\uFFFDb");
static_assert(str<char16_t>("\xE2\x82") == u"\uFFFD");
static_assert(str<char16_t>("\xE2\x82"
                            "b") == u"\uFFFDb");
static_assert(str<char16_t>("\xE0\x80\x80") == u"\uFFFD");
static_assert(str<char32_t>("\xED\xA0\x80") == U"\uFFFD");
static_assert(str<char32_t>(std::u16string{0xD83E, u'b'}) == U"\uFFFDb");
static_assert(str<char32_t>(std::u16string{0xDD89}) == U"\uFFFD");
static_assert(str<char8_t>(std::u32string{0x110000}) == u8"\uFFFD");

// None given is none.
static_assert(str<char>(static_cast<const wchar_t*>(nullptr)).empty());
#endif

}  // namespace
