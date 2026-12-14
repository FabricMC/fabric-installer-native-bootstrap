#include "WinHttpProxyResolver.h"
#include "WinHttpHandle.h"
#include "Win32Error.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <span>
#include <system_error>

namespace {
	constexpr auto lookupTimeout{std::chrono::seconds{10}};

	struct UserProxyConfig {
		WINHTTP_CURRENT_USER_IE_PROXY_CONFIG value{};

		~UserProxyConfig() {
			::GlobalFree(value.lpszAutoConfigUrl);
			::GlobalFree(value.lpszProxy);
			::GlobalFree(value.lpszProxyBypass);
		}
	};

	struct ProxyResult {
		WINHTTP_PROXY_RESULT value{};

		~ProxyResult() {
			if (value.pEntries) {
				::WinHttpFreeProxyResult(&value);
			}
		}
	};

	class ProxyLookup {
	public:
		explicit ProxyLookup(HINTERNET session) {
			if (const auto error{::WinHttpCreateProxyResolver(session, resolver_.put())}; error != ERROR_SUCCESS) {
				throwWindowsError("WinHttpCreateProxyResolver", error);
			}

			auto context{reinterpret_cast<DWORD_PTR>(this)};

			if (!::WinHttpSetOption(resolver_.get(), WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context))) {
				throwWindowsError("Set WinHTTP resolver context");
			}
		}

		~ProxyLookup() {
			resolver_.reset();
			std::unique_lock lock{mutex_};
			changed_.wait(lock, [this] { return closed_; });
		}

		std::vector<HttpClient::Proxy> resolve(const std::wstring& url, WINHTTP_AUTOPROXY_OPTIONS& options) {
			if (::WinHttpGetProxyForUrlEx(resolver_.get(), url.c_str(), &options, reinterpret_cast<DWORD_PTR>(this))
				!= ERROR_IO_PENDING) {
				return {};
			}

			{
				std::unique_lock lock{mutex_};

				if (!changed_.wait_for(lock, lookupTimeout, [this] { return result_.has_value(); }) ||
					*result_ != ERROR_SUCCESS) {
					return {};
				}
			}

			ProxyResult result;

			if (::WinHttpGetProxyResult(resolver_.get(), &result.value) != ERROR_SUCCESS) {
				return {};
			}

			std::vector<HttpClient::Proxy> proxies;

			for (const auto& entry : std::span{result.value.pEntries, result.value.cEntries}) {
				if (entry.fProxy && entry.ProxyScheme == INTERNET_SCHEME_HTTP && entry.pwszProxy && *entry.pwszProxy) {
					proxies.push_back({.address = entry.pwszProxy,
						.port = entry.ProxyPort ? entry.ProxyPort : INTERNET_PORT{INTERNET_DEFAULT_HTTP_PORT}});
				}
			}

			return proxies;
		}

		static void CALLBACK callback(HINTERNET, DWORD_PTR context, DWORD status, void* info, DWORD) noexcept {
			if (!context) {
				return;
			}

			auto& lookup{*reinterpret_cast<ProxyLookup*>(context)};
			std::lock_guard lock{lookup.mutex_};

			if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
				lookup.closed_ = true;
			} else if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) {
				lookup.result_ = static_cast<const WINHTTP_ASYNC_RESULT*>(info)->dwError;
			} else {
				lookup.result_ = ERROR_SUCCESS;
			}

			lookup.changed_.notify_one();
		}

	private:
		std::mutex mutex_;
		std::condition_variable changed_;
		std::optional<DWORD> result_;
		bool closed_{};
		http::InternetHandle resolver_;
	};
}

std::vector<HttpClient::Proxy> http::resolveWindowsProxies(const std::wstring& url) {
	const InternetHandle session{::WinHttpOpen(L"Fabric Installer", WINHTTP_ACCESS_TYPE_NO_PROXY,
		WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC)};
	constexpr DWORD notifications{WINHTTP_CALLBACK_FLAG_GETPROXYFORURL_COMPLETE | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR |
		WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING};

	if (!session || ::WinHttpSetStatusCallback(session.get(), ProxyLookup::callback, notifications, 0)
		== WINHTTP_INVALID_STATUS_CALLBACK) {
		return {};
	}

	UserProxyConfig config;
	::WinHttpGetIEProxyConfigForCurrentUser(&config.value);
	WINHTTP_AUTOPROXY_OPTIONS options{
		.dwFlags = WINHTTP_AUTOPROXY_ALLOW_STATIC | WINHTTP_AUTOPROXY_ALLOW_CM | WINHTTP_AUTOPROXY_ALLOW_AUTOCONFIG,
	};

	if (config.value.lpszAutoConfigUrl) {
		options.dwFlags |= WINHTTP_AUTOPROXY_CONFIG_URL;
		options.lpszAutoConfigUrl = config.value.lpszAutoConfigUrl;
	}

	if (config.value.fAutoDetect) {
		options.dwFlags |= WINHTTP_AUTOPROXY_AUTO_DETECT;
		options.dwAutoDetectFlags = WINHTTP_AUTO_DETECT_TYPE_DHCP | WINHTTP_AUTO_DETECT_TYPE_DNS_A;
	}

	try {
		ProxyLookup lookup{session.get()};
		return lookup.resolve(url, options);
	} catch (const std::system_error&) {
		return {};
	}
}
