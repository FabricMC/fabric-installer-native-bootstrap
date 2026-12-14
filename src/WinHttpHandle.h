#pragma once

#include "raii.h"

#include <winhttp.h>

namespace http {
	struct InternetHandleTraits {
		using value_type = HINTERNET;

		static constexpr value_type invalid() noexcept { return nullptr; }
		static void close(value_type handle) noexcept { ::WinHttpCloseHandle(handle); }
	};

	using InternetHandle = RAII<InternetHandleTraits>;
}
