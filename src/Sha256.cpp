#include "Sha256.h"

#include <array>
#include <limits>

void Sha256::HandleTraits::close(value_type handle) noexcept {
	::BCryptDestroyHash(handle);
}

Sha256::Sha256() {
	if (!BCRYPT_SUCCESS(::BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, handle.put(), nullptr, 0, nullptr, 0, 0))) {
		throw Error("Could not initialize SHA-256");
	}
}

void Sha256::update(std::span<const std::byte> bytes) {
	if (bytes.size() > std::numeric_limits<ULONG>::max()) {
		throw Error("SHA-256 input chunk is too large");
	}

	const auto status{::BCryptHashData(handle.get(),
		reinterpret_cast<PUCHAR>(const_cast<std::byte*>(bytes.data())), static_cast<ULONG>(bytes.size()), 0)};

	if (!BCRYPT_SUCCESS(status)) {
		throw Error("Could not update SHA-256");
	}
}

std::string Sha256::finishHex() {
	std::array<UCHAR, 32> digest{};

	if (!BCRYPT_SUCCESS(::BCryptFinishHash(handle.get(), digest.data(), static_cast<ULONG>(digest.size()), 0))) {
		throw Error("Could not finish SHA-256");
	}

	std::string hex{};
	hex.reserve(digest.size() * 2);

	constexpr char digits[]{"0123456789abcdef"};
	for (const auto byte : digest) {
		hex.push_back(digits[byte >> 4]);
		hex.push_back(digits[byte & 0x0f]);
	}

	return hex;
}
