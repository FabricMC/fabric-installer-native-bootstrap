#pragma once

#include <utility>
#include <Windows.h>

// Traits provide value_type, invalid(), and close(value).
template<class Traits>
class RAII {
public:
	using value_type = typename Traits::value_type;

	explicit RAII(value_type value = Traits::invalid()) noexcept : value_(value) {}
	~RAII() { reset(); }

	RAII(const RAII&) = delete;
	RAII& operator=(const RAII&) = delete;

	RAII(RAII&& other) noexcept : value_(std::exchange(other.value_, Traits::invalid())) {}

	RAII& operator=(RAII&& other) noexcept {
		if (this != &other) {
			reset();
			value_ = std::exchange(other.value_, Traits::invalid());
		}
		return *this;
	}

	[[nodiscard]] value_type get() const noexcept { return value_; }
	explicit operator bool() const noexcept { return value_ != Traits::invalid(); }

	// Release the current resource before passing an owning out parameter.
	[[nodiscard]] value_type* put() noexcept {
		reset();
		return &value_;
	}

	void reset() noexcept {
		if (*this) {
			Traits::close(std::exchange(value_, Traits::invalid()));
		}
	}

private:
	value_type value_;
};

// Use these traits for APIs that report an invalid handle as nullptr.
struct Win32HandleTraits {
	using value_type = HANDLE;

	static constexpr value_type invalid() noexcept { return nullptr; }
	static void close(value_type handle) noexcept { ::CloseHandle(handle); }
};

using Win32Handle = RAII<Win32HandleTraits>;
