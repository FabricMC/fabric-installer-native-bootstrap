#include "ErrorDialog.h"
#include "resource.h"

#include <string>
#include <Windows.h>
#include <Commctrl.h>


namespace ErrorDialog {
	namespace {
		constexpr std::wstring_view ERROR_TITLE = L"Fabric Installer";
		constexpr std::wstring_view ERROR_MESSAGE =
			L"Fabric Installer could not find or download a suitable version of Java.\n\n"
			L"See the Fabric documentation for instructions on installing Java manually.\n\n"
			L"<a href=\"\">https://docs.fabricmc.net/players/installing-java/windows</a>";
		constexpr std::wstring_view ERROR_URL = L"https://docs.fabricmc.net/players/installing-java/windows";

		HRESULT CALLBACK dialogCallback(HWND /*hwnd*/, UINT msg, WPARAM /*wParam*/, LPARAM /*lParam*/, LONG_PTR /*refData*/) {
			if (TDN_HYPERLINK_CLICKED != msg)
			{
				return S_OK;
			}


			::ShellExecuteW(nullptr, nullptr, ERROR_URL.data(), nullptr, nullptr, SW_SHOW);
			return S_OK;
		}
	}

	bool confirmElevation(bool elevationKnown) {
		constexpr TASKDIALOG_BUTTON buttons[]{
			{IDCANCEL, L"Close installer"},
			{IDYES, L"Continue anyway"},
		};
		const TASKDIALOGCONFIG config{
			.cbSize = sizeof(TASKDIALOGCONFIG),
			.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT,
			.pszWindowTitle = ERROR_TITLE.data(),
			.pszMainIcon = TD_WARNING_ICON,
			.pszMainInstruction = elevationKnown
				? L"Fabric Installer is running as administrator"
				: L"Fabric Installer could not check for administrator privileges",
			.pszContent = L"Fabric Installer does not need administrator privileges. Running it as administrator "
				L"could put your computer at risk.\n\n"
				L"We recommend closing the installer and reopening it normally.",
			.cButtons = ARRAYSIZE(buttons),
			.pButtons = buttons,
			.nDefaultButton = IDCANCEL,
		};

		int button{};
		return SUCCEEDED(::TaskDialogIndirect(&config, &button, nullptr, nullptr)) && button == IDYES;
	}

	void showErrorDialog() {
		::TASKDIALOGCONFIG config{
			.cbSize = sizeof(::TASKDIALOGCONFIG),
			.hInstance = ::GetModuleHandleW(nullptr),
			.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_SIZE_TO_CONTENT | TDF_ALLOW_DIALOG_CANCELLATION,
			.dwCommonButtons = TDCBF_CLOSE_BUTTON,
			.pszWindowTitle = ERROR_TITLE.data(),
			.pszMainIcon = MAKEINTRESOURCE(IDI_APP_ICON),
			.pszContent = ERROR_MESSAGE.data(),
			.pfCallback = &dialogCallback
		};

		::TaskDialogIndirect(&config, nullptr, nullptr, nullptr);
	}
}
