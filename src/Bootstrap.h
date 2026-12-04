#pragma once

#include <filesystem>
#include <generator>

#include "ISystemHelper.h"
#include "Logger.h"

class Bootstrap {
public:
	explicit Bootstrap(ISystemHelper& systemHelper, Logger& logger);

public:
	void launch();

private:
	std::generator<std::filesystem::path> findJavaCandidates();

	bool attemptLaunch(const std::filesystem::path& path);

	std::generator<std::filesystem::path> getMinecraftJavaPaths(
		std::filesystem::path launcherDirectory, Architecture::Value hostArch);

	void showErrorMessage();

private:
	ISystemHelper& systemHelper;
	Logger& logger;
};
