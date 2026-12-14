#include "Logger.h"
#include "Concat.h"

#include <limits>
#include <stdexcept>
#include <string>

Logger::Logger(ISystemHelper& systemHelper) {
	try {
		file_.emplace(systemHelper.getTempDir() /
			text::concat(L"fabric-installer-", systemHelper.getEpochTime(), L".log"));
	} catch (const std::runtime_error&) {
		// Logging is optional, even when the temp directory is unavailable.
	}
}

void Logger::log(std::string_view line) {
	if (!file_) {
		return;
	}

	try {
		file_->write(std::as_bytes(std::span{line}));
		file_->write(std::as_bytes(std::span{std::string_view{"\r\n"}}));
	} catch (const Win32Writer::Error&) {
		file_.reset();
	}
}

void Logger::log(std::wstring_view line) {
	if (!file_ || line.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
		return;
	}

	if (line.empty()) {
		log(std::string_view{});
		return;
	}

	const auto count{static_cast<int>(line.size())};
	const auto byteCount{::WideCharToMultiByte(CP_UTF8, 0, line.data(), count, nullptr, 0, nullptr, nullptr)};

	if (byteCount > 0) {
		std::string utf8(static_cast<std::size_t>(byteCount), '\0');

		if (::WideCharToMultiByte(CP_UTF8, 0, line.data(), count, utf8.data(), byteCount, nullptr, nullptr)) {
			log(utf8);
		}
	}
}
