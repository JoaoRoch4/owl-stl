// SPDX-License-Identifier: BSD-3-Clause
// owl::str: text in whatever a function asks for (the user, 2026-12-26: "E
// owl::str que é std::string no linux e Wstring no windows. Aceita templates
// tipo str<QString> str<wchar_t>").
//
//   owl::str name = "maçã";             // a std::string, a std::wstring on
//   Windows owl::str<QString> label(name);      // with
//   owl/external/qt/core/str.h owl::str<wchar_t> wide(name);
//   SetWindowTextW(window, owl::str<LPWSTR>(name));
//
// A str<T> is the string T goes with (it inherits it), so it goes wherever that
// does, with all its functions. It is made out of any other text, recoded on
// the way. chars are always UTF-8, on Windows too, never a code page; what is
// broken comes out as U+FFFD. str's own <> can only be left out where the
// compiler sees what it is made of: a parameter is an owl::str<>.
#ifndef OWL_STR_H
#define OWL_STR_H

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "owl/attributes.h"

namespace owl {

/** The system's own characters: a path's, and what its functions take. */
using native_char = std::filesystem::path::value_type;

/**
 * How str<T> keeps text: base, the string it is; char_type, base's characters;
 * make(), a base out of them; and view(), them out of a base. For a string of
 * another library, specialize it (owl/external/qt/core/str.h, for QString).
 */
template <typename T>
struct str_traits;

namespace detail {

template <typename C>
concept utf8_char = std::same_as<C, char> || std::same_as<C, char8_t>;
/** UTF-16's, by its size: Windows' wchar_t is one. */
template <typename C>
concept utf16_char = std::same_as<C, char16_t> ||
                     (std::same_as<C, wchar_t> && sizeof(wchar_t) == 2);
template <typename C>
concept utf32_char = std::same_as<C, char32_t> ||
                     (std::same_as<C, wchar_t> && sizeof(wchar_t) == 4);
template <typename C>
concept character = utf8_char<C> || utf16_char<C> || utf32_char<C>;

/** Two that hold the same numbers: nothing to recode. */
template <typename A, typename B>
concept alike = character<A> && character<B> && sizeof(A) == sizeof(B);

inline constexpr char32_t kBroken = U'\uFFFD';

constexpr bool surrogate(char32_t code) {
  return code >= 0xD800 && code <= 0xDFFF;
}

/** The next code point of text, which then starts after it. */
template <utf8_char C>
constexpr char32_t next(std::basic_string_view<C>& text) {
  const auto byte = [&](std::size_t i) {
    return static_cast<char32_t>(static_cast<std::uint8_t>(text[i]));
  };
  const char32_t lead = byte(0);
  const std::size_t size = lead < 0x80                    ? 1
                           : lead >= 0xC2 && lead <= 0xDF ? 2
                           : lead >= 0xE0 && lead <= 0xEF ? 3
                           : lead >= 0xF0 && lead <= 0xF4 ? 4
                                                          : 0;
  if (size <= 1) {
    text.remove_prefix(1);
    return size == 1 ? lead : kBroken;
  }
  char32_t code = lead & (0x7FU >> size);
  for (std::size_t i = 1; i < size; ++i) {
    if (i == text.size() || (byte(i) & 0xC0U) != 0x80) {
      text.remove_prefix(i);
      return kBroken;
    }
    code = (code << 6U) | (byte(i) & 0x3FU);
  }
  text.remove_prefix(size);
  // Longer than it needs to be, or no character at all.
  const bool wrong = (size == 3 && code < 0x800) ||
                     (size == 4 && code < 0x10000) || code > 0x10FFFF ||
                     surrogate(code);
  return wrong ? kBroken : code;
}

template <utf16_char C>
constexpr char32_t next(std::basic_string_view<C>& text) {
  const auto code = static_cast<char32_t>(text[0]);
  text.remove_prefix(1);
  if (!surrogate(code)) return code;
  // The second of a pair, alone, or a first one with none after it.
  if (code >= 0xDC00 || text.empty()) return kBroken;
  const auto low = static_cast<char32_t>(text[0]);
  if (low < 0xDC00 || low > 0xDFFF) return kBroken;
  text.remove_prefix(1);
  return 0x10000 + ((code - 0xD800) << 10U) + (low - 0xDC00);
}

template <utf32_char C>
constexpr char32_t next(std::basic_string_view<C>& text) {
  const auto code = static_cast<char32_t>(text[0]);
  text.remove_prefix(1);
  return code > 0x10FFFF || surrogate(code) ? kBroken : code;
}

template <utf8_char C>
constexpr void put(std::basic_string<C>& text, char32_t code) {
  const auto add = [&](char32_t byte) { text.push_back(static_cast<C>(byte)); };
  const auto rest = [&](unsigned shift) {
    add(0x80U | ((code >> shift) & 0x3FU));
  };
  if (code < 0x80) return add(code);
  if (code < 0x800) {
    add(0xC0U | (code >> 6U));
  } else {
    if (code < 0x10000) {
      add(0xE0U | (code >> 12U));
    } else {
      add(0xF0U | (code >> 18U));
      rest(12);
    }
    rest(6);
  }
  rest(0);
}

template <utf16_char C>
constexpr void put(std::basic_string<C>& text, char32_t code) {
  if (code < 0x10000) {
    text.push_back(static_cast<C>(code));
    return;
  }
  text.push_back(static_cast<C>(0xD800 + ((code - 0x10000) >> 10U)));
  text.push_back(static_cast<C>(0xDC00 + ((code - 0x10000) & 0x3FFU)));
}

template <utf32_char C>
constexpr void put(std::basic_string<C>& text, char32_t code) {
  text.push_back(static_cast<C>(code));
}

/** text in another kind of characters. */
template <character To, character From>
[[nodiscard]] constexpr std::basic_string<To> recoded(
    std::basic_string_view<From> text) {
  std::basic_string<To> made;
  made.reserve(text.size());
  while (!text.empty()) put(made, next(text));
  return made;
}
/** One number for one number: as it is, broken or not. */
template <character To, character From>
  requires alike<To, From>
[[nodiscard]] constexpr std::basic_string<To> recoded(
    std::basic_string_view<From> text) {
  std::basic_string<To> made;
  made.reserve(text.size());
  for (const From c : text) made.push_back(static_cast<To>(c));
  return made;
}

/** T's characters, where it is one of the standard's: itself, a string, a view
 * or a pointer of them. */
template <typename T>
struct char_of {};
template <character C>
struct char_of<C> : std::type_identity<C> {};
template <character C>
struct char_of<std::basic_string<C>> : std::type_identity<C> {};
template <character C>
struct char_of<std::basic_string_view<C>> : std::type_identity<C> {};
template <character C>
struct char_of<C*> : std::type_identity<C> {};
template <character C>
struct char_of<const C*> : std::type_identity<C> {};

template <typename T>
concept standard_text = requires { typename char_of<T>::type; };

template <typename From, typename C>
concept viewed_as = std::convertible_to<const From&, std::basic_string_view<C>>;

/** What text is made of, in its own characters. */
template <typename From>
  requires viewed_as<From, char>
constexpr std::string_view view_of(const From& from OWL_LIFETIMEBOUND) {
  return from;
}
template <typename From>
  requires viewed_as<From, wchar_t>
constexpr std::wstring_view view_of(const From& from OWL_LIFETIMEBOUND) {
  return from;
}
template <typename From>
  requires viewed_as<From, char8_t>
constexpr std::u8string_view view_of(const From& from OWL_LIFETIMEBOUND) {
  return from;
}
template <typename From>
  requires viewed_as<From, char16_t>
constexpr std::u16string_view view_of(const From& from OWL_LIFETIMEBOUND) {
  return from;
}
template <typename From>
  requires viewed_as<From, char32_t>
constexpr std::u32string_view view_of(const From& from OWL_LIFETIMEBOUND) {
  return from;
}
/** No text where a function gave none. */
template <character C>
constexpr std::basic_string_view<C> view_of(const C* const& from) {
  return from == nullptr ? std::basic_string_view<C>()
                         : std::basic_string_view<C>(from);
}
template <character C>
constexpr std::basic_string_view<C> view_of(C* const& from) {
  return view_of(static_cast<const C*>(from));
}
inline std::basic_string_view<native_char> view_of(
    const std::filesystem::path& from OWL_LIFETIMEBOUND) {
  return from.native();
}

/** A string of another library, or what inherits it. */
template <typename From>
concept foreign_text = requires(const From& from) {
  str_traits<From>::view(from);
} && !standard_text<From>;

}  // namespace detail

template <detail::standard_text T>
struct str_traits<T> {
  using char_type = typename detail::char_of<T>::type;
  using base = std::basic_string<char_type>;

  static constexpr base make(base text) { return text; }
  static constexpr std::basic_string_view<char_type> view(const base& text) {
    return text;
  }
};

/** What a str is made of: a string, a view, a pointer or a literal of any
 * characters, a path, or a str_traits' string. */
template <typename From>
concept text = detail::foreign_text<From> ||
               requires(const From& from) { detail::view_of(from); };

/** Text as the string T goes with, made out of any other. */
template <typename T = native_char>
class str : public str_traits<T>::base {
 public:
  using traits = str_traits<T>;
  using base = typename traits::base;
  using char_type = typename traits::char_type;

  constexpr str() = default;
  /** The same string: nothing to recode. */
  constexpr str(const base& text) : base(text) {}
  constexpr str(base&& text) noexcept : base(std::move(text)) {}
  template <text From>
    requires(!std::derived_from<From, base>)
  constexpr str(const From& from) : base(traits::make(recode(from))) {}

  /** Where T is a pointer, as Windows' LPWSTR: to this very text, which has to
   * outlive the call it is for. */
  constexpr operator T() const OWL_LIFETIMEBOUND
    requires std::is_pointer_v<T> && std::is_const_v<std::remove_pointer_t<T>>
  {
    return this->data();
  }
  constexpr operator T() OWL_LIFETIMEBOUND
    requires std::is_pointer_v<T> &&
             (!std::is_const_v<std::remove_pointer_t<T>>)
  {
    return this->data();
  }

  /** The same text as another. */
  template <typename Other>
  [[nodiscard]] constexpr str<Other> to() const {
    return str<Other>(static_cast<const base&>(*this));
  }
  [[nodiscard]] constexpr std::string utf8() const {
    return detail::recoded<char>(traits::view(*this));
  }

 private:
  template <typename From>
  static constexpr std::basic_string<char_type> recode(const From& from) {
    return detail::recoded<char_type>(detail::view_of(from));
  }
  template <detail::foreign_text From>
  static constexpr std::basic_string<char_type> recode(const From& from) {
    return detail::recoded<char_type>(str_traits<From>::view(from));
  }
};

/** owl::str name = "x"; is the system's own string. */
template <typename From>
str(const From&) -> str<native_char>;

}  // namespace owl

/** In a std::format or an owl::log line: as UTF-8, whatever it is. */
template <typename T>
struct std::formatter<owl::str<T>, char> : std::formatter<std::string_view> {
  auto format(const owl::str<T>& text, std::format_context& context) const {
    return std::formatter<std::string_view>::format(text.utf8(), context);
  }
};

#endif  // OWL_STR_H
