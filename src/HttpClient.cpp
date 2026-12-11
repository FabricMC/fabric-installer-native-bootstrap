#include "HttpClient.h"
#include "WinHttpRequest.h"

#include <memory>
#include <stdexcept>
#include <utility>

namespace {
	std::generator<std::span<const std::byte>> readBody(
		std::unique_ptr<http::WinHttpRequest> pendingRequest, std::optional<std::uint64_t> contentLength) {

		// Move into a local so the request also closes when iteration finishes or throws.
		auto request{std::move(pendingRequest)};

		std::uint64_t totalRead{};

		for (auto bytes{request->read()}; !bytes.empty(); bytes = request->read()) {
			totalRead += bytes.size();
			co_yield bytes;
		}

		if (contentLength && totalRead != *contentLength) {
			throw std::runtime_error("Downloaded body size does not match HTTP Content-Length");
		}
	}
}

std::weak_ordering HttpClient::Proxy::operator<=>(const Proxy& other) const noexcept {
	if (const auto order{port <=> other.port}; order != 0) {
		return order;
	}

	const auto order{::CompareStringOrdinal(address.c_str(), -1, other.address.c_str(), -1, TRUE)};
	return order ? order <=> CSTR_EQUAL : address <=> other.address;
}

HttpClient::Response HttpClient::request(const RequestOptions& options) const {
	http::throwIfStopped(options.stop);

	auto request{std::make_unique<http::WinHttpRequest>(options)};
	const auto contentLength{request->receive()};

	return {
		.contentLength = contentLength,
		.data = readBody(std::move(request), contentLength),
	};
}
