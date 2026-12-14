#pragma once

#include <cstddef>
#include <filesystem>
#include <generator>
#include <span>

namespace SevenZip {
	struct Entry {
		std::filesystem::path path;
		bool directory;
		int percent;
		std::span<const std::byte> data;
	};

	std::generator<const Entry&> entries(std::filesystem::path archive);
}
