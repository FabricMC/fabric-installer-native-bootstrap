#include "Bootstrap.h"
#include "ErrorDialog.h"
#include "SystemHelper.h"
#include "Logger.h"

#include <stdexcept>
#include <Windows.h>

_Use_decl_annotations_ int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
	UNREFERENCED_PARAMETER(hInstance);
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(pCmdLine);
	UNREFERENCED_PARAMETER(nCmdShow);

	// Restrict the default DLL search path to the Windows system directory.
	::SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

	TOKEN_ELEVATION_TYPE elevationType{};
	DWORD size{};
	const bool checked = ::GetTokenInformation(GetCurrentProcessToken(), TokenElevationType,
		&elevationType, sizeof(elevationType), &size);
	if ((!checked || elevationType == TokenElevationTypeFull) && !ErrorDialog::confirmElevation(checked)) {
		return 0;
	}

	// https://docs.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapsetinformation
	::HeapSetInformation(::GetProcessHeap(), HeapEnableTerminationOnCorruption, NULL, 0);

	SystemHelper systemHelper;
	Logger logger { systemHelper };

	logger.log(L"Fabric launcher native bootstrap log:");

	try {
		systemHelper.refreshEnvironment();
	} catch (const std::runtime_error& error) {
		logger.log(L"refreshEnvironment failed:");
		logger.log(error.what());
	}

	auto bs = Bootstrap(systemHelper, logger);

	try {
		bs.launch();
	} catch (const std::runtime_error& error) {
		logger.log(L"a runtime error occured:");
		logger.log(error.what());
		return 1;
	}

	return 0;
}
