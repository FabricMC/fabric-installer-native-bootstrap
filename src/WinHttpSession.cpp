#include "WinHttpSession.h"
#include "Concat.h"
#include "Win32Error.h"

#include <stdexcept>
#include <string>
#include <utility>

namespace {
	http::InternetHandle openSession(const std::optional<HttpClient::Proxy>& proxy) {
		DWORD accessType{WINHTTP_ACCESS_TYPE_NO_PROXY};
		std::wstring endpoint;

		if (proxy) {
			accessType = WINHTTP_ACCESS_TYPE_NAMED_PROXY;
			const auto& address{proxy->address};
			// Bracket bare IPv6 addresses when appending the port.
			endpoint = address.contains(L':') && !address.starts_with(L'[')
				? text::concat(L"[", address, L"]:", proxy->port)
				: text::concat(address, L":", proxy->port);
		}

		return http::InternetHandle{::WinHttpOpen(L"Fabric Installer", accessType,
			proxy ? endpoint.c_str() : WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC)};
	}
}

http::WinHttpSession::WinHttpSession(std::chrono::milliseconds timeout, const std::optional<HttpClient::Proxy>& proxy)
	: handle_{openSession(proxy)} {
	if (!handle_) {
		throwWindowsError("WinHttpOpen");
	}

	const auto session{handle_.get()};

	DWORD protocols{WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3};

	if (!::WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
		const auto error{::GetLastError()};

		if (error != ERROR_INVALID_PARAMETER) {
			throwWindowsError("Set WinHTTP TLS protocols", error);
		}

		protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;

		if (!::WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
			throwWindowsError("Set WinHTTP TLS 1.2");
		}
	}

	DWORD redirectPolicy{WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP};

	if (!::WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy))) {
		throwWindowsError("Require HTTPS redirects");
	}

	DWORD redirectLimit{5};

	if (!::WinHttpSetOption(session, WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS, &redirectLimit, sizeof(redirectLimit))) {
		throwWindowsError("Limit HTTP redirects");
	}

	if (!std::in_range<int>(timeout.count())) {
		throw std::out_of_range("WinHTTP timeout does not fit in a signed integer in milliseconds");
	}

	const auto timeoutMs{static_cast<int>(timeout.count())};

	if (!::WinHttpSetTimeouts(session, timeoutMs, timeoutMs, timeoutMs, timeoutMs)) {
		throwWindowsError("WinHttpSetTimeouts");
	}
}
