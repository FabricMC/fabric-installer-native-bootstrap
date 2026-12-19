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
		.path = L"/net/fabricmc/fabric-installer-native-bootstrap/runtime/25.0.5.1-2/runtime-windows-x64.7z",
		.hosts = mavenHosts,
		.fileName = L"runtime-25.0.5.1-2-windows-x64.7z",
		.sha256 = "b3841cb8ede602f9c00698cbeadbf453e413baafeb17b38eba3a815c78b5ec08",
	};

	inline constexpr Download arm64{
		.path = L"/net/fabricmc/fabric-installer-native-bootstrap/runtime/25.0.5.1-2/runtime-windows-arm64.7z",
		.hosts = mavenHosts,
		.fileName = L"runtime-25.0.5.1-2-windows-arm64.7z",
		.sha256 = "bcf4c40bfbe50facfcf5406cd85ca3c81d4a19615dead7cc8cc3d1e6b5afa4f5",
	};
}
