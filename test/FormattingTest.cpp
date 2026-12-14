#include "Concat.h"
#include "Sha256.h"

#include <cstdint>
#include <limits>
#include <span>

static_assert(text::concat(std::string_view{"HTTP"}, " ", 404) == "HTTP 404");
static_assert(text::concat(L"[", std::wstring_view{L"::1"}, L"]:", 8080) == L"[::1]:8080");
static_assert(text::concat("", std::numeric_limits<std::int64_t>::min()) == "-9223372036854775808");
static_assert(text::concat(L"", std::numeric_limits<std::uint64_t>::max()) == L"18446744073709551615");

int main() {
	Sha256 hash;
	hash.update(std::as_bytes(std::span{std::string_view{"abc"}}));
	return hash.finishHex() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" ? 0 : 1;
}
