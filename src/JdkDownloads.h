#pragma once

#include <array>
#include <span>
#include <string_view>

namespace JdkDownloads {
	struct Download {
		std::wstring_view path;
		std::span<const std::wstring_view> hosts;
		std::wstring_view fileName;
		std::string_view sha256;
	};

	inline constexpr std::array<std::wstring_view, 3> mavenHosts{
		L"maven.fabricmc.net",
		L"maven2.fabricmc.net",
		L"maven3.fabricmc.net",
	};

	inline constexpr Download x64{
		.path = L"/net/fabricmc/fabric-installer-native-bootstrap/runtime/25.0.5.1-1/runtime-windows-x64.7z",
		.hosts = mavenHosts,
		.fileName = L"runtime-25.0.5.1-1-windows-x64.7z",
		.sha256 = "9d12ef374b6ae25c62a6a5e2ec7099300bffbde27b92d56c966bbae025ddc789",
	};

	inline constexpr Download arm64{
		.path = L"/net/fabricmc/fabric-installer-native-bootstrap/runtime/25.0.5.1-1/runtime-windows-arm64.7z",
		.hosts = mavenHosts,
		.fileName = L"runtime-25.0.5.1-1-windows-arm64.7z",
		.sha256 = "64689353ae4e5b1433d2b706d2931c5416715f203d94d4cd9ae1f0087a709afb",
	};
}
