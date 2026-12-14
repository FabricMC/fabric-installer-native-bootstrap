#pragma once

#include "Architecture.h"
#include "JdkDownloads.h"

#include <filesystem>
#include <stop_token>

class Logger;
class RuntimeDialog;

class RuntimeManager {
public:
	RuntimeManager(const std::filesystem::path& localAppData, Architecture::Value hostArch);

	[[nodiscard]] std::filesystem::path javaPath() const;
	[[nodiscard]] bool install(Logger& logger) const;

private:
	void prepare(Logger& logger, RuntimeDialog& dialog, std::stop_token stop) const;

	const JdkDownloads::Download& download;
	std::filesystem::path runtime;
};
