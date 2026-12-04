#include "SystemHelper.h"
#include "raii.h"

#include <chrono>
#include <ShlObj.h>
#include <Shlwapi.h>
#include <string>
#include <string_view>
#include <Userenv.h>
#include <utility>

namespace {
	struct EnvironmentBlockTraits {
		using value_type = LPVOID;

		static constexpr value_type invalid() noexcept { return nullptr; }
		static void close(value_type block) noexcept { ::DestroyEnvironmentBlock(block); }
	};

	struct KnownFolderPathTraits {
		using value_type = PWSTR;

		static constexpr value_type invalid() noexcept { return nullptr; }
		static void close(value_type path) noexcept { ::CoTaskMemFree(path); }
	};

	void appendQuotedArgument(std::wstring& commandLine, std::wstring_view argument) {
		commandLine += L" \"";
		size_t backslashes = 0;
		for (const wchar_t character : argument) {
			if (character == L'\\') {
				++backslashes;
				continue;
			}

			if (character == L'"') {
				// Double the backslashes before a literal quote and escape the quote itself.
				commandLine.append(backslashes + 1, L'\\');
			}
			commandLine.append(backslashes, L'\\');
			commandLine += character;
			backslashes = 0;
		}
		commandLine.append(2 * backslashes, L'\\');
		commandLine += L'"';
	}

	std::unexpected<std::error_code> lastProcessError() {
		return std::unexpected(std::error_code{static_cast<int>(::GetLastError()), std::system_category()});
	}
}

std::optional<std::wstring> SystemHelper::getRegValue(HKEY hive, std::wstring_view subKey, std::wstring_view key) const {
	const std::wstring subKeyName{subKey};
	const std::wstring valueName{key};
	DWORD dataSize{};
	LONG retCode = ::RegGetValueW(
		hive,
		subKeyName.c_str(),
		valueName.c_str(),
		RRF_RT_REG_SZ,
		nullptr,
		nullptr,
		&dataSize
	);

	if (retCode != ERROR_SUCCESS) {
		return std::nullopt;
	}

	std::wstring value;
	value.resize(dataSize / sizeof(wchar_t));

	retCode = ::RegGetValueW(
		hive,
		subKeyName.c_str(),
		valueName.c_str(),
		RRF_RT_REG_SZ,
		nullptr,
		value.data(),
		&dataSize
	);

	if (retCode != ERROR_SUCCESS) {
		return std::nullopt;
	}

	DWORD stringLengthInWchars = dataSize / sizeof(wchar_t);
	stringLengthInWchars--; // Exclude the NUL written by the Win32 API
	value.resize(stringLengthInWchars);
	return value;
}

std::optional<std::wstring> SystemHelper::getEnvVar(const std::wstring& key) const {
	// Read the size of the env var
	DWORD size = ::GetEnvironmentVariableW(key.c_str(), nullptr, 0);
	if (!size) {
		return std::nullopt;
	}

	// Read the env var
	std::wstring value(size, L'\0');
	size = ::GetEnvironmentVariableW(key.c_str(), value.data(), size);
	if (!size || size >= value.size()) {
		return std::nullopt;
	}

	value.resize(size);
	return value;
}

std::expected<DWORD, std::error_code> SystemHelper::createProcess(
	const std::filesystem::path& executable, std::initializer_list<std::wstring_view> args) const {
	// Windows parses argv[0] as an executable pathname, with its own quoting rules.
	std::wstring commandLine = L'"' + executable.native() + L'"';
	for (const auto arg : args) {
		appendQuotedArgument(commandLine, arg);
	}
	if (!executable.is_absolute() || commandLine.find(L'\0') != std::wstring::npos) {
		return std::unexpected(std::make_error_code(std::errc::invalid_argument));
	}

	STARTUPINFOW info{.cb = sizeof(STARTUPINFOW)};
	PROCESS_INFORMATION processInfo{};
	if (!::CreateProcessW(
		executable.c_str(),
		commandLine.data(),
		nullptr,
		nullptr,
		false,
		CREATE_DEFAULT_ERROR_MODE,
		nullptr,
		nullptr,
		&info,
		&processInfo)) {
		return lastProcessError();
	}

	const Win32Handle process{processInfo.hProcess};
	Win32Handle thread{processInfo.hThread};
	thread.reset();
	if (::WaitForSingleObject(process.get(), INFINITE) != WAIT_OBJECT_0) {
		return lastProcessError();
	}

	DWORD exitCode{};
	if (!::GetExitCodeProcess(process.get(), &exitCode)) {
		return lastProcessError();
	}
	return exitCode;
}

bool SystemHelper::fileExists(const std::filesystem::path& path) const {
	const auto attributes = ::GetFileAttributesW(path.c_str());
	return (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY));
}

bool SystemHelper::dirExists(const std::filesystem::path& path) const {
	const auto attributes = ::GetFileAttributesW(path.c_str());
	return (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY));
}

std::filesystem::path SystemHelper::getBootstrapPath() const {
	std::wstring buffer(MAX_PATH, L'\0');
	for (;;) {
		const auto length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		if (length == 0) {
			const auto error = static_cast<int>(::GetLastError());
			throw std::system_error(error, std::system_category(), "GetModuleFileNameW");
		}
		if (length < buffer.size()) {
			buffer.resize(length);
			return std::filesystem::path{std::move(buffer)};
		}
		buffer.resize(buffer.size() * 2);
	}
}

std::filesystem::path SystemHelper::getTempDir() const {
	std::wstring tempDir;
	tempDir.resize_and_overwrite(MAX_PATH + 1, [](wchar_t* buffer, size_t capacity) noexcept -> size_t {
		const auto length = ::GetTempPathW(static_cast<DWORD>(capacity), buffer);
		return length < capacity ? length : 0;
	});
	if (tempDir.empty()) {
		throw std::runtime_error("Failed to get temp path");
	}
	return std::filesystem::path{std::move(tempDir)};
}

// https://devblogs.microsoft.com/oldnewthing/20220209-00/?p=106239
// An x64 bootstrap can run under emulation on an ARM64 host.
Architecture::Value SystemHelper::getHostArchitecture() const {
#if defined(_M_ARM64)
	// ARM64 bin will only run on ARM64.
	return Architecture::ARM64;
#else
	const auto kernel32Handle = ::GetModuleHandle(TEXT("kernel32.dll"));

	if (kernel32Handle == NULL) {
		throw std::runtime_error("Failed to get kernel32.dll handle, irreversible global collapse imminent!");
	}

	// IsWow64Process2 was added in Windows 10 1709 
	typedef BOOL(WINAPI* IsWow64Process2Func)(HANDLE, USHORT*, USHORT*);
	const IsWow64Process2Func is_wow64_process2 = reinterpret_cast<IsWow64Process2Func>(::GetProcAddress(kernel32Handle, "IsWow64Process2"));

	if (!is_wow64_process2) {
		// Windows versions without this API cannot emulate x64 on ARM64.
		return Architecture::X64;
	}

	USHORT process_machine = 0;
	USHORT native_machine = IMAGE_FILE_MACHINE_UNKNOWN;
	const auto result = is_wow64_process2(::GetCurrentProcess(), &process_machine, &native_machine);

	if (result == 0) {
		// Error/Unknown
		return Architecture::Value::UNKNOWN;
	}

	switch (native_machine) {
	case IMAGE_FILE_MACHINE_ARM64:
		return Architecture::Value::ARM64;
	case IMAGE_FILE_MACHINE_AMD64:
		return Architecture::Value::X64;
	default:
		return Architecture::Value::UNKNOWN;
	}
# endif
}

int64_t SystemHelper::getEpochTime() const {
	const auto now = std::chrono::system_clock::now();
	return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

void SystemHelper::refreshEnvironment() {
	Win32Handle token;
	if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, token.put())) {
		throw std::runtime_error("RefreshEnvironment: OpenProcessToken failed");
	}

	RAII<EnvironmentBlockTraits> environment;
	if (!::CreateEnvironmentBlock(environment.put(), token.get(), FALSE)) {
		throw std::runtime_error("RefreshEnvironment: CreateEnvironmentBlock failed");
	}
	::SetLastError(0);

	const wchar_t* pVar = static_cast<const wchar_t*>(environment.get());
	while (*pVar != L'\0') {
		std::wstring_view entry(pVar);
		const size_t eqPos = entry.find(L'=');

		if (eqPos != std::wstring_view::npos && eqPos > 0) {
			std::wstring name(entry.substr(0, eqPos));
			std::wstring value(entry.substr(eqPos + 1));
			::SetEnvironmentVariableW(name.c_str(), value.c_str());
		}

		pVar += entry.length() + 1;
	}
}

static inline std::optional<std::filesystem::path> getKnownFolder(REFKNOWNFOLDERID folderId) {
	RAII<KnownFolderPathTraits> path;
	const HRESULT hr = ::SHGetKnownFolderPath(folderId, KF_FLAG_DEFAULT, nullptr, path.put());

	if (SUCCEEDED(hr) && path) {
		return std::filesystem::path{path.get()};
	}

	return std::nullopt;
}

std::optional<std::filesystem::path> SystemHelper::getProgramFilesX86Dir() const {
	if (auto path = getKnownFolder(FOLDERID_ProgramFilesX86)) {
		return path;
	}
	return getKnownFolder(FOLDERID_ProgramFiles);
}
