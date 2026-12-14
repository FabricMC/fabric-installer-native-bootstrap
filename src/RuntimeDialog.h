#pragma once

#include <atomic>
#include <functional>
#include <optional>
#include <stop_token>

class RuntimeDialog {
public:
	[[nodiscard]] bool run(const std::function<void(std::stop_token)>& install);
	void downloading(std::optional<int> percent);
	void extracting(int percent);

private:
	std::atomic<int> position{-1};
};
