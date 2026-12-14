#pragma once

#include "raii.h"

#include <cstddef>
#include <filesystem>
#include <span>
#include <system_error>

class Win32Writer {
public:
	enum class Mode { overwrite, createNew };

	class Error : public std::system_error {
	public:
		using std::system_error::system_error;
	};

	explicit Win32Writer(const std::filesystem::path& path, Mode mode = Mode::overwrite);

	void write(std::span<const std::byte> bytes);

private:
	Win32Handle handle;
};
