#pragma once

#include "Concat.h"
#include "ISystemHelper.h"
#include "Win32Writer.h"

#include <optional>
#include <string_view>

class Logger {
public:
	Logger(ISystemHelper& systemHelper);

	void log(std::string_view line);
	void log(std::wstring_view line);

	template<class... Parts>
		requires (sizeof...(Parts) > 1)
	void log(const Parts&... parts) {
		if (file_) {
			log(text::concat(parts...));
		}
	}

private:
	std::optional<Win32Writer> file_;
};
