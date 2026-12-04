#pragma once

#include <string>

namespace Architecture
{
	enum Value {
		UNKNOWN,
		ARM64,
		X64,
	};

	std::wstring AsString(const Value& arch);
};

