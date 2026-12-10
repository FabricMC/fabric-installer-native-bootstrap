#pragma once

#include "raii.h"

#include <format>
#include <string_view>
#include <system_error>
#include <winhttp.h>

namespace http {
	struct InternetHandleTraits {
		using value_type = HINTERNET;

		static constexpr value_type invalid() noexcept { return nullptr; }
		static void close(value_type handle) noexcept { ::WinHttpCloseHandle(handle); }
	};

	using InternetHandle = RAII<InternetHandleTraits>;

	[[noreturn]] inline void throwWindowsError(std::string_view operation, DWORD error = ::GetLastError()) {
		throw std::system_error(static_cast<int>(error), std::system_category(),
			std::format("{} (Windows error {})", operation, error));
	}

	inline void setOption(HINTERNET handle, DWORD option, DWORD value, std::string_view operation) {
		if (!::WinHttpSetOption(handle, option, &value, sizeof(value))) {
			throwWindowsError(operation);
		}
	}
}
