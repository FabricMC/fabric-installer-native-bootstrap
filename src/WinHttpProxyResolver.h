#pragma once

#include "HttpClient.h"

#include <string>
#include <vector>

namespace http {
	std::vector<HttpClient::Proxy> resolveWindowsProxies(const std::wstring& url);
}
