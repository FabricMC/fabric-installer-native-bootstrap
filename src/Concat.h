#pragma once

#include <charconv>
#include <concepts>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>

namespace text {
	template<class Char>
	constexpr void append(std::basic_string<Char>& output, std::type_identity_t<std::basic_string_view<Char>> value) {
		output.append(value);
	}

	template<class Char, std::integral Int>
	constexpr void append(std::basic_string<Char>& output, Int value) {
		char digits[std::numeric_limits<Int>::digits10 + 2];
		const auto end = std::to_chars(digits, digits + sizeof(digits), value).ptr;
		output.append(digits, end);
	}

	template<class First, class... Parts>
	constexpr auto concat(const First& first, const Parts&... parts) {
		std::basic_string output(first);
		(append(output, parts), ...);
		return output;
	}
}
