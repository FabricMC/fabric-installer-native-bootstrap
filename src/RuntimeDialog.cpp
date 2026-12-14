#include "RuntimeDialog.h"
#include "resource.h"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <thread>
#include <Windows.h>
#include <Commctrl.h>

namespace {
	constexpr int downloadWeight = 75;

	struct DialogState {
		const std::atomic<int>& position;
		std::atomic<bool> finished{};
		std::exception_ptr failed;
		bool marquee{true};
		bool extracting{};
		bool complete{};
		bool closing{};
	};

	HRESULT CALLBACK updateDialog(HWND dialog, UINT notification, WPARAM, LPARAM, LONG_PTR context) noexcept {
		auto& progress{*reinterpret_cast<DialogState*>(context)};

		if (notification == TDN_CREATED) {
			const auto style{::GetWindowLongPtrW(dialog, GWL_EXSTYLE)};
			::SetWindowLongPtrW(dialog, GWL_EXSTYLE, (style & ~(WS_EX_DLGMODALFRAME | WS_EX_TOOLWINDOW)) | WS_EX_APPWINDOW);

			const auto icon{::LoadIconW(::GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP_ICON))};
			if (icon) {
				::SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
				::SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
			}

			::SetWindowPos(dialog, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
			::SendMessageW(dialog, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
		}

		if (notification == TDN_TIMER) {
			if (progress.finished && (progress.failed || progress.complete)) {
				progress.closing = true;
				::SendMessageW(dialog, TDM_CLICK_BUTTON, IDCANCEL, 0);
				return S_OK;
			}

			const int percent{progress.position.load()};
			const bool marquee{percent < 0};
			if (percent >= downloadWeight && !progress.extracting) {
				::SendMessageW(dialog, TDM_SET_ELEMENT_TEXT, TDE_MAIN_INSTRUCTION,
					reinterpret_cast<LPARAM>(L"Extracting Java"));
				::SendMessageW(dialog, TDM_SET_ELEMENT_TEXT, TDE_CONTENT,
					reinterpret_cast<LPARAM>(L"Unpacking the Java runtime for Fabric Installer."));
				progress.extracting = true;
			}

			if (marquee != progress.marquee) {
				::SendMessageW(dialog, TDM_SET_MARQUEE_PROGRESS_BAR, marquee, 0);
				::SendMessageW(dialog, TDM_SET_PROGRESS_BAR_MARQUEE, marquee, 0);
				progress.marquee = marquee;
			}

			if (!marquee) {
				::SendMessageW(dialog, TDM_SET_PROGRESS_BAR_POS, static_cast<WPARAM>(percent), 0);
				progress.complete = percent == 100;
			}
		}

		return S_OK;
	}
}

void RuntimeDialog::downloading(std::optional<int> percent) {
	// Stay in the download phase until the checksum has been verified.
	position = percent ? std::min(*percent * downloadWeight / 100, downloadWeight - 1) : -1;
}

void RuntimeDialog::extracting(int percent) {
	// Reserve 100% for the completed installation.
	position = std::min(downloadWeight + percent * (100 - downloadWeight) / 100, 99);
}

bool RuntimeDialog::run(const std::function<void(std::stop_token)>& install) {
	DialogState progress{position};
	const TASKDIALOGCONFIG config{
		.cbSize = sizeof(TASKDIALOGCONFIG),
		.hInstance = ::GetModuleHandleW(nullptr),
		.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER,
		.dwCommonButtons = TDCBF_CANCEL_BUTTON,
		.pszWindowTitle = L"Fabric Installer",
		.pszMainIcon = MAKEINTRESOURCEW(IDI_APP_ICON),
		.pszMainInstruction = L"Downloading Java",
		.pszContent = L"Downloading the Java runtime for Fabric Installer.",
		.pfCallback = updateDialog,
		.lpCallbackData = reinterpret_cast<LONG_PTR>(&progress),
	};

	std::jthread worker{[&](std::stop_token stop) {
		try {
			install(stop);
			position = 100;
		} catch (...) {
			progress.failed = std::current_exception();
		}
		progress.finished = true;
	}};

	const auto result{::TaskDialogIndirect(&config, nullptr, nullptr, nullptr)};
	if (FAILED(result)) {
		throw std::runtime_error("Could not show the Java runtime progress dialog");
	}
	if (!progress.closing) {
		return false; // The worker receives a stop request when its jthread goes out of scope.
	}
	if (progress.failed) {
		std::rethrow_exception(progress.failed);
	}
	return true;
}
