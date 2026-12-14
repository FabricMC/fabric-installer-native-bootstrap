#include "Win32Writer.h"
#include "Win32Error.h"

#include <algorithm>

namespace {
	constexpr std::size_t maxWriteSize = 1024 * 1024;
}

Win32Writer::Win32Writer(const std::filesystem::path& path, Mode mode) {
	const auto file = ::CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
		mode == Mode::createNew ? CREATE_NEW : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) {
		throwWindowsError<Error>("Could not open output file");
	}
	handle = Win32Handle{file};
}

void Win32Writer::write(std::span<const std::byte> bytes) {
	while (!bytes.empty()) {
		const auto size{static_cast<DWORD>(std::min(bytes.size(), maxWriteSize))};
		DWORD written{};

		if (!::WriteFile(handle.get(), bytes.data(), size, &written, nullptr)) {
			throwWindowsError<Error>("Could not write output file");
		}

		if (!written) {
			throwWindowsError<Error>("Could not write output file", ERROR_WRITE_FAULT);
		}

		bytes = bytes.subspan(written);
	}
}
