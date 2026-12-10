#pragma once

#include "HttpClient.h"
#include "WinHttpHandle.h"

#include <chrono>
#include <optional>

namespace http {
	class WinHttpSession {
	public:
		WinHttpSession(std::chrono::milliseconds timeout, const std::optional<HttpClient::Proxy>& proxy);

		HINTERNET get() const noexcept { return handle_.get(); }

	private:
		InternetHandle handle_;
	};
}
