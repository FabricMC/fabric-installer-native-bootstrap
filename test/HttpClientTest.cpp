#include "HttpClient.h"

#include <cstdio>
#include <cstdint>
#include <exception>
#include <print>
#include <string>
#include <string_view>

namespace {
	constexpr std::wstring_view testUrl{
		L"https://maven.fabricmc.net/net/fabricmc/fabric-language-kotlin/"
		L"1.9.6%2Bkotlin.1.8.22/fabric-language-kotlin-1.9.6%2Bkotlin.1.8.22.jar"
	};
}

int main() {
	try {
		HttpClient client;
		auto response{client.request({.url = std::wstring{testUrl}})};

		std::uint64_t downloaded{};

		for (const auto chunk : response.data) {
			downloaded += chunk.size();

			if (const auto length{response.contentLength.value_or(0)}; length > 0) {
				const auto percent{100.0 * static_cast<double>(downloaded) / static_cast<double>(length)};
				std::println("Received {} bytes, {} total ({:.1f}%)", chunk.size(), downloaded, percent);
			} else {
				std::println("Received {} bytes, {} total", chunk.size(), downloaded);
			}

			std::fflush(stdout);
		}

		std::println("\nDownloaded {} bytes", downloaded);
	} catch (const std::exception& error) {
		std::println(stderr, "HTTP client test failed: {}", error.what());
		return 1;
	}
}
