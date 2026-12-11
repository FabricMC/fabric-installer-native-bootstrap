#pragma once

#include "HttpClient.h"

#include <generator>
#include <optional>
#include <string>

class ProxyDiscovery {
public:
	// Yields direct (nullopt), Windows proxies for the URL, then environment proxies.
	[[nodiscard]] static std::generator<std::optional<HttpClient::Proxy>> candidates(std::wstring url);
};
