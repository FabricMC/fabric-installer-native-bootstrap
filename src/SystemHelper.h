#pragma once

#include "ISystemHelper.h"

class SystemHelper : public ISystemHelper {
public:
	std::optional<std::wstring> getRegValue(HKEY hive, std::wstring_view subKey, std::wstring_view key) const override;
	std::optional<std::wstring> getEnvVar(const std::wstring& key) const override;
	std::expected<DWORD, std::error_code> createProcess(
		const std::filesystem::path& executable, std::initializer_list<std::wstring_view> args) const override;
	bool fileExists(const std::filesystem::path& path) const override;
	bool dirExists(const std::filesystem::path& path) const override;
	std::filesystem::path getBootstrapPath() const override;
	std::filesystem::path getTempDir() const override;
	Architecture::Value getHostArchitecture() const override;
	int64_t getEpochTime() const override;
	void refreshEnvironment() override;
	std::optional<std::filesystem::path> getProgramFilesX86Dir() const override;
};
