#pragma once

#include "HttpClient.h"
#include "WinHttpSession.h"

#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>

namespace http {
	void throwIfStopped(std::stop_token stop);

	class WinHttpRequest {
	public:
		explicit WinHttpRequest(const HttpClient::RequestOptions& options);
		~WinHttpRequest();

		// Sends the request, requires a successful response, and returns its length if known.
		std::optional<std::uint64_t> receive();

		// The returned bytes are valid until the next read. An empty span marks end of input.
		std::span<const std::byte> read();

	private:
		struct Url;
		static Url parseUrl(const std::wstring& url);
		WinHttpRequest(const HttpClient::RequestOptions& options, const Url& url);

		struct Completion {
			DWORD error = ERROR_SUCCESS;
			DWORD bytesRead = 0;
		};

		template<class Operation>
		DWORD run(std::string_view operation, Operation start);
		static void CALLBACK callback(HINTERNET, DWORD_PTR context, DWORD status, void* info, DWORD size) noexcept;

		std::stop_token stop_;
		std::array<std::byte, 64 * 1024> buffer_;
		std::mutex mutex_;
		std::condition_variable_any changed_;
		std::optional<Completion> completion_;
		bool closed_ = false;

		WinHttpSession session_;
		InternetHandle connection_;
		InternetHandle request_;
	};
}
