#pragma once

#include <Windows.h>

#include <expected>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include "Architecture.h"

class ISystemHelper {
public:
	virtual std::optional<std::wstring> getRegValue(HKEY hive, std::wstring_view subKey, std::wstring_view key) const = 0;
	virtual std::optional<std::wstring> getEnvVar(const std::wstring& key) const = 0;
	virtual std::expected<DWORD, std::error_code> createProcess(
		const std::filesystem::path& executable, std::initializer_list<std::wstring_view> args) const = 0;
	virtual bool fileExists(const std::filesystem::path& path) const = 0;
	virtual bool dirExists(const std::filesystem::path& path) const = 0;
	virtual std::filesystem::path getBootstrapPath() const = 0;
	virtual std::filesystem::path getTempDir() const = 0;
	virtual Architecture::Value getHostArchitecture() const = 0;
	virtual int64_t getEpochTime() const = 0;
	virtual void refreshEnvironment() = 0;
	virtual std::optional<std::filesystem::path> getProgramFilesX86Dir() const = 0;
};
