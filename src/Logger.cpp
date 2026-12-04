#include "Logger.h"

#include <format>

Logger::Logger(ISystemHelper& systemHelper)
	: file_(systemHelper.getTempDir() /
		std::format(L"fabric-installer-{}.log", systemHelper.getEpochTime()))
{
}
