#pragma once

#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <generator>
#include <optional>
#include <span>
#include <stop_token>
#include <string>

class HttpClient {
public:
	enum class Method { Get, };

	struct Proxy {
		std::wstring address;
		std::uint16_t port{};

		std::weak_ordering operator<=>(const Proxy& other) const noexcept;
	};

	struct RequestOptions {
		std::wstring url;
		Method method{Method::Get};
		std::stop_token stop{};
		std::chrono::milliseconds timeout{std::chrono::seconds{30}};
		std::optional<Proxy> proxy{};
	};

	struct Response {
		std::optional<std::uint64_t> contentLength;
		std::generator<std::span<const std::byte>> data;
	};

	[[nodiscard]] Response request(const RequestOptions& options) const;
};
