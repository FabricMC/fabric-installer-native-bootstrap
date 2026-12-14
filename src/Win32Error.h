#pragma once

#include "Concat.h"

#include <string_view>
#include <system_error>
#include <Windows.h>

[[nodiscard]] inline std::error_code windowsErrorCode(DWORD error = ::GetLastError()) noexcept {
	return {static_cast<int>(error), std::system_category()};
}

template<class Error = std::system_error>
[[noreturn]] void throwWindowsError(std::string_view operation, DWORD error = ::GetLastError()) {
	throw Error(windowsErrorCode(error), text::concat(operation, " (Windows error ", error, ")"));
}
