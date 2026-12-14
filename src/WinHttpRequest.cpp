#include "WinHttpRequest.h"
#include "Concat.h"
#include "Win32Error.h"

#include <stdexcept>
#include <string>
#include <system_error>

namespace {
	constexpr std::wstring_view requestMethod(HttpClient::Method method) {
		switch (method) {
		case HttpClient::Method::Get:
			return L"GET";
		}

		throw std::invalid_argument("Unsupported HTTP method");
	}
}

struct http::WinHttpRequest::Url {
	std::wstring host;
	INTERNET_PORT port;
	std::wstring target;
};

http::WinHttpRequest::Url http::WinHttpRequest::parseUrl(const std::wstring& url) {
	if (url.contains(L'\0')) {
		throw std::invalid_argument("Download URL contains a NUL character");
	}

	URL_COMPONENTS parts{
		.dwStructSize = sizeof(URL_COMPONENTS),
		.dwHostNameLength = 1,
		.dwUrlPathLength = 1,
	};

	if (!::WinHttpCrackUrl(url.c_str(), 0, ICU_REJECT_USERPWD, &parts)) {
		throwWindowsError("WinHttpCrackUrl");
	}

	if (parts.nScheme != INTERNET_SCHEME_HTTPS || parts.dwHostNameLength == 0) {
		throw std::invalid_argument("Download URL must use HTTPS and include a host");
	}

	return {
		.host = {parts.lpszHostName, parts.dwHostNameLength},
		.port = parts.nPort,
		.target = parts.dwUrlPathLength ? std::wstring{parts.lpszUrlPath, parts.dwUrlPathLength} : L"/",
	};
}

void http::throwIfStopped(std::stop_token stop) {
	if (stop.stop_requested()) {
		throw std::system_error(std::make_error_code(std::errc::operation_canceled), "HTTP download");
	}
}

http::WinHttpRequest::WinHttpRequest(const HttpClient::RequestOptions& options)
	: WinHttpRequest{options, parseUrl(options.url)} {}

http::WinHttpRequest::WinHttpRequest(const HttpClient::RequestOptions& options, const Url& url)
	: stop_{options.stop}, session_{options.timeout, options.proxy} {
	connection_ = InternetHandle{::WinHttpConnect(session_.get(), url.host.c_str(), url.port, 0)};

	if (!connection_) {
		throwWindowsError("WinHttpConnect");
	}

	const auto method{requestMethod(options.method)};
	request_ = InternetHandle{::WinHttpOpenRequest(connection_.get(), method.data(), url.target.c_str(), nullptr,
		WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};

	if (!request_) {
		throwWindowsError("WinHttpOpenRequest");
	}

	DWORD autoLogonPolicy{WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH};

	if (!::WinHttpSetOption(request_.get(), WINHTTP_OPTION_AUTOLOGON_POLICY, &autoLogonPolicy, sizeof(autoLogonPolicy))) {
		throwWindowsError("Disable automatic Windows logon");
	}

	BOOL rejectUrlCredentials{TRUE};

	if (!::WinHttpSetOption(request_.get(), WINHTTP_OPTION_REJECT_USERPWD_IN_URL,
		&rejectUrlCredentials, sizeof(rejectUrlCredentials))) {
		throwWindowsError("Reject URL credentials");
	}

	auto context{reinterpret_cast<DWORD_PTR>(this)};

	if (!::WinHttpSetOption(request_.get(), WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context))) {
		throwWindowsError("Set WinHTTP callback context");
	}

	constexpr DWORD notifications{
		WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE |
		WINHTTP_CALLBACK_FLAG_READ_COMPLETE | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR | WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING
	};

	if (::WinHttpSetStatusCallback(request_.get(), callback, notifications, 0) == WINHTTP_INVALID_STATUS_CALLBACK) {
		throwWindowsError("WinHttpSetStatusCallback");
	}
}

http::WinHttpRequest::~WinHttpRequest() {
	request_.reset();

	std::unique_lock lock{mutex_};
	changed_.wait(lock, [this] { return closed_; });
}

template<class Operation>
DWORD http::WinHttpRequest::run(std::string_view operation, Operation start) {
	throwIfStopped(stop_);

	{
		std::lock_guard lock{mutex_};
		completion_.reset();
	}

	Completion result{.error = start() ? ERROR_SUCCESS : ::GetLastError()};

	if (result.error == ERROR_SUCCESS || result.error == ERROR_IO_PENDING) {
		std::unique_lock lock{mutex_};

		if (changed_.wait(lock, stop_, [this] { return completion_.has_value(); })) {
			result = *completion_;
		}
	}

	throwIfStopped(stop_);

	if (result.error != ERROR_SUCCESS) {
		throwWindowsError(operation, result.error);
	}

	return result.bytesRead;
}

void CALLBACK http::WinHttpRequest::callback(HINTERNET, DWORD_PTR context, DWORD status, void* info, DWORD size) noexcept {
	auto& request{*reinterpret_cast<WinHttpRequest*>(context)};
	std::lock_guard lock{request.mutex_};

	if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
		request.closed_ = true;
	} else {
		request.completion_ = Completion{
			.error = status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR
				? static_cast<const WINHTTP_ASYNC_RESULT*>(info)->dwError : ERROR_SUCCESS,
			.bytesRead = status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE ? size : 0,
		};
	}

	request.changed_.notify_one();
}

std::optional<std::uint64_t> http::WinHttpRequest::receive() {
	run("WinHttpSendRequest", [this] {
		return ::WinHttpSendRequest(request_.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
			WINHTTP_NO_REQUEST_DATA, 0, 0, reinterpret_cast<DWORD_PTR>(this));
	});

	run("WinHttpReceiveResponse", [this] { return ::WinHttpReceiveResponse(request_.get(), nullptr); });

	DWORD status{};
	DWORD size{sizeof(status)};

	if (!::WinHttpQueryHeaders(request_.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
		WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) {
		throwWindowsError("Read HTTP status");
	}

	if (status != HTTP_STATUS_OK) {
		throw std::runtime_error(text::concat("Download failed with HTTP status ", status));
	}

	std::uint64_t contentLength{};
	size = sizeof(contentLength);

	if (::WinHttpQueryHeaders(request_.get(), WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64,
		WINHTTP_HEADER_NAME_BY_INDEX, &contentLength, &size, WINHTTP_NO_HEADER_INDEX)) {
		return contentLength;
	}

	if (const auto error{::GetLastError()}; error != ERROR_WINHTTP_HEADER_NOT_FOUND) {
		throwWindowsError("Read HTTP Content-Length", error);
	}

	return std::nullopt;
}

std::span<const std::byte> http::WinHttpRequest::read() {
	const auto size{run("WinHttpReadData", [this] {
		return ::WinHttpReadData(request_.get(), buffer_.data(), static_cast<DWORD>(buffer_.size()), nullptr);
	})};

	return std::span{buffer_}.first(size);
}
