#include "ProxyDiscovery.h"
#include "SystemHelper.h"
#include "WinHttpHandle.h"
#include "WinHttpProxyResolver.h"

#include <optional>
#include <set>
#include <string_view>
#include <utility>

namespace {
	std::wstring_view trim(std::wstring_view text) {
		constexpr std::wstring_view whitespace{L" \t\r\n"};
		const auto first{text.find_first_not_of(whitespace)};

		if (first == std::wstring_view::npos) {
			return {};
		}

		return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
	}

	std::wstring_view normalizeHost(std::wstring_view host) {
		if (host.starts_with(L'[') && host.ends_with(L']')) {
			return host.substr(1, host.size() - 2);
		}

		if (host.ends_with(L'.')) {
			host.remove_suffix(1);
		}

		return host;
	}

	std::optional<HttpClient::Proxy> parseProxy(std::wstring_view value) {
		value = trim(value);

		if (value.empty()) {
			return std::nullopt;
		}

		std::wstring url{value};

		if (!value.contains(L"://")) {
			url.insert(0, L"http://");
		}

		URL_COMPONENTS parts{
			.dwStructSize = sizeof(URL_COMPONENTS),
			.dwHostNameLength = 1,
			.dwUrlPathLength = 1,
			.dwExtraInfoLength = 1,
		};

		if (!::WinHttpCrackUrl(url.c_str(), 0, ICU_REJECT_USERPWD, &parts) ||
			parts.nScheme != INTERNET_SCHEME_HTTP || !parts.dwHostNameLength || !parts.nPort || parts.dwExtraInfoLength ||
			(parts.dwUrlPathLength && std::wstring_view{parts.lpszUrlPath, parts.dwUrlPathLength} != L"/")) {
			return std::nullopt;
		}

		const auto host{normalizeHost({parts.lpszHostName, parts.dwHostNameLength})};

		if (host.empty() || host.find_first_of(L" \t\r\n,;=?#") != std::wstring_view::npos) {
			return std::nullopt;
		}

		return HttpClient::Proxy{.address = std::wstring{host}, .port = parts.nPort};
	}
}

std::generator<std::optional<HttpClient::Proxy>> ProxyDiscovery::candidates(std::wstring url) {
	co_yield std::nullopt;

	std::set<HttpClient::Proxy> seen;

	for (auto& proxy : http::resolveWindowsProxies(url)) {
		if (seen.insert(proxy).second) {
			co_yield std::optional{std::move(proxy)};
		}
	}

	const SystemHelper system;

	for (const auto name : {L"HTTPS_PROXY", L"HTTP_PROXY"}) {
		const auto value{system.getEnvVar(name)};

		if (!value) {
			continue;
		}

		auto proxy{parseProxy(*value)};

		if (proxy && seen.insert(*proxy).second) {
			co_yield std::move(proxy);
		}
	}
}
