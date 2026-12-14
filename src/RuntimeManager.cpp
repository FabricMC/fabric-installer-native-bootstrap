#include "RuntimeManager.h"
#include "JdkDownloader.h"
#include "Logger.h"
#include "RuntimeDialog.h"
#include "SevenZip.h"

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <system_error>
#include <objbase.h>

namespace {
	std::filesystem::path createStagingDirectory(const std::filesystem::path& directory) {
		GUID id{};
		wchar_t name[39]{};

		if (FAILED(::CoCreateGuid(&id)) || !::StringFromGUID2(id, name, static_cast<int>(std::size(name)))) {
			throw std::runtime_error("Could not name the temporary JDK download");
		}

		const auto path{directory / (std::wstring{name} + L".part")};
		if (!std::filesystem::create_directory(path)) {
			throw std::runtime_error("Could not create runtime staging directory");
		}
		return path;
	}

	void writeEntry(const std::filesystem::path& root, const SevenZip::Entry& entry) {
		const auto path{root / entry.path};
		if (entry.directory) {
			std::filesystem::create_directories(path);
			return;
		}

		std::filesystem::create_directories(path.parent_path());
		std::ofstream file;
		file.exceptions(std::ios::failbit | std::ios::badbit);
		file.open(path, std::ios::binary | std::ios::noreplace);
		if (!entry.data.empty()) {
			file.write(reinterpret_cast<const char*>(entry.data.data()), static_cast<std::streamsize>(entry.data.size()));
		}
		file.close();
	}

	struct StagingDirectory {
		std::filesystem::path path;

		~StagingDirectory() {
			std::error_code ignored;
			std::filesystem::remove_all(path, ignored);
		}
	};
}

RuntimeManager::RuntimeManager(const std::filesystem::path& localAppData, Architecture::Value hostArch)
	: download{hostArch == Architecture::ARM64 ? JdkDownloads::arm64 : JdkDownloads::x64},
	  runtime{localAppData / L".fabric-installer" / std::filesystem::path{download.fileName}.stem()} {
	runtime += "-";
	runtime += download.sha256.substr(0, 12);
}

std::filesystem::path RuntimeManager::javaPath() const {
	return runtime / L"bin" / L"javaw.exe";
}

bool RuntimeManager::install(Logger& logger) const {
	RuntimeDialog dialog;
	return dialog.run([&](std::stop_token stop) {
		prepare(logger, dialog, stop);
	});
}

void RuntimeManager::prepare(Logger& logger, RuntimeDialog& dialog, std::stop_token stop) const {
	const bool replacing{std::filesystem::exists(runtime)};
	std::filesystem::create_directories(runtime.parent_path());
	const StagingDirectory staging{createStagingDirectory(runtime.parent_path())};
	const auto archive{staging.path / download.fileName};
	JdkDownloader::download(download, archive, logger, [&](std::optional<int> percent) {
		dialog.downloading(percent);
	}, stop);

	const auto extracted{staging.path / L"runtime"};
	logger.log(L"Extracting Java runtime");
	dialog.extracting(0);
	if (!std::filesystem::create_directory(extracted)) {
		throw std::runtime_error("Could not create runtime extraction directory");
	}
	for (const auto& entry : SevenZip::entries(archive)) {
		if (stop.stop_requested()) {
			return;
		}
		writeEntry(extracted, entry);
		dialog.extracting(entry.percent);
	}
	if (stop.stop_requested()) {
		return;
	}

	if (!std::filesystem::is_regular_file(extracted / L"bin" / L"javaw.exe")) {
		throw std::runtime_error("Missing javaw.exe in runtime archive");
	}

	// Only replace a failed cache once its replacement is fully extracted.
	if (replacing) {
		std::filesystem::rename(runtime, staging.path / L"old");
	}
	std::error_code error;
	std::filesystem::rename(extracted, runtime, error);
	// A concurrent first launch may already have published this runtime.
	if (error && !std::filesystem::is_regular_file(javaPath())) {
		throw std::system_error(error, "Could not install Java runtime");
	}
	logger.log(L"Installed Java runtime at " + runtime.native());
}
