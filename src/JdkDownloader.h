#pragma once

#include "JdkDownloads.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>

class Logger;

class JdkDownloader {
public:
	using Progress = std::function<void(std::optional<int>)>;

	static void download(const JdkDownloads::Download& download,
		const std::filesystem::path& destination, Logger& logger, const Progress& progress, std::stop_token stop);
};
