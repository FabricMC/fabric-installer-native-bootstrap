#pragma once

#include "raii.h"

#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <bcrypt.h>

class Sha256 {
public:
	class Error : public std::runtime_error {
	public:
		using std::runtime_error::runtime_error;
	};

	Sha256();
	void update(std::span<const std::byte> bytes);
	[[nodiscard]] std::string finishHex();

private:
	struct HandleTraits {
		using value_type = BCRYPT_HASH_HANDLE;

		static constexpr value_type invalid() noexcept { return nullptr; }
		static void close(value_type handle) noexcept;
	};

	RAII<HandleTraits> handle{};
};
