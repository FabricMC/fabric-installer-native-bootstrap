#include "Bootstrap.h"
#include "ErrorDialog.h"

#include <array>
#include <format>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

namespace {
	
	constexpr std::wstring_view MC_LAUNCH_REG_PATH = LR"(SOFTWARE\Mojang\InstalledProducts\Minecraft Launcher)";
	constexpr std::wstring_view MC_LAUNCH_REG_KEY = L"InstallLocation";

	constexpr std::wstring_view UWP_PACKAGE_NAME = L"Microsoft.4297127D64EC6_8wekyb3d8bbwe";

	// Find these here: https://piston-meta.mojang.com/v1/products/java-runtime/2ec0cc96c44e5a76b9c8b7c39df7210883d12871/all.json
	constexpr std::array<std::wstring_view, 6> JAVA_NAMES = {
		L"java-runtime-epsilon", // Java 25
		L"java-runtime-delta", // Java 21.0.2
		L"java-runtime-gamma", // Java 17.0.8
		L"java-runtime-beta", // Java 17.0.1
		L"java-runtime-alpha", // Java 16
		L"jre-legacy", // Java 8
	};

	constexpr std::span<const std::wstring_view> getJavaRuntimeOrder(Architecture::Value hostArch) {
		static constexpr std::array<std::wstring_view, 3> arm64Order = {L"windows-arm64", L"windows-x64", L"windows-x86"};
		static constexpr std::array<std::wstring_view, 2> x64Order = {L"windows-x64", L"windows-x86"};

		switch (hostArch) {
		case Architecture::X64:
			return x64Order;
		case Architecture::ARM64:
		case Architecture::UNKNOWN:
		default:
			return arm64Order;
		}
	}
}

Bootstrap::Bootstrap(ISystemHelper& systemHelper, Logger& logger) : systemHelper(systemHelper), logger(logger) {}

void Bootstrap::launch() {
	for (const auto& candidate : findJavaCandidates()) {
		if (attemptLaunch(candidate)) {
			return;
		}
	}

	showErrorMessage();
}

std::generator<std::filesystem::path> Bootstrap::findJavaCandidates() {
	const Architecture::Value hostArch = systemHelper.getHostArchitecture();
	logger.log(L"Host architecture: " + Architecture::AsString(hostArch));

	std::filesystem::path installPath;
	if (auto minecraftLauncherPath = systemHelper.getRegValue(HKEY_CURRENT_USER, MC_LAUNCH_REG_PATH, MC_LAUNCH_REG_KEY); minecraftLauncherPath) {
		// This is weird, on my tests machine the reg key value is just "C:\Program Files (x86)\"
		installPath = minecraftLauncherPath.value();
	}
	else {
		logger.log(L"Failed to find minecraft launcher installation directory in registry. Falling back to 'Program Files (x86)'");
		installPath = systemHelper.getProgramFilesX86Dir().value_or({});
	}
	
	if (!installPath.empty()) {
		if (!installPath.has_filename()) {
			installPath = installPath.parent_path();
		}
		if (installPath.filename() != L"Minecraft Launcher") {
			installPath /= L"Minecraft Launcher";
		}

		logger.log(L"Minecraft launcher installation path: " + installPath.native());

		co_yield std::ranges::elements_of{getMinecraftJavaPaths(installPath, hostArch)};
	}

	// Check %LOCALAPPDATA% for the UWP installer
	if (auto localAppData = systemHelper.getEnvVar(L"LOCALAPPDATA"); localAppData) {
		const auto launcherPath = std::filesystem::path{*localAppData}
			/ L"Packages" / UWP_PACKAGE_NAME / L"LocalCache" / L"Local";

		if (systemHelper.dirExists(launcherPath)) {
			co_yield std::ranges::elements_of{getMinecraftJavaPaths(launcherPath, hostArch)};
		}
		else { 
			logger.log(L"Did not find Minecraft UWP at " + launcherPath.native());
		}
	}
	else {
		logger.log(L"LOCALAPPDATA is unavailable. Skipping the Store launcher lookup.");
	}

	logger.log(L"Failed to launch using Java from the Minecraft Launcher");

	// Check %JAVA_HOME% for system java
	if (auto javaHome = systemHelper.getEnvVar(L"JAVA_HOME"); javaHome) {
		logger.log(L"JAVA_HOME = " + javaHome.value());
		co_yield std::filesystem::path{*javaHome} / L"bin" / L"javaw.exe";
	}
	else {
		logger.log("Could not find JAVA_HOME env var");
	}

	logger.log("Trying Java from the system path");
	if (auto searchPath = systemHelper.getEnvVar(L"PATH")) {
		for (const auto entry : *searchPath | std::views::split(L';')) {
			std::wstring_view directory{entry.begin(), entry.end()};
			if (directory.size() >= 2 && directory.front() == L'"' && directory.back() == L'"') {
				directory.remove_prefix(1);
				directory.remove_suffix(1);
			}

			if (const std::filesystem::path path{directory}; path.is_absolute()) {
				co_yield path / L"javaw.exe";
			}
		}
	}
}

std::generator<std::filesystem::path> Bootstrap::getMinecraftJavaPaths(
	std::filesystem::path launcherDirectory, Architecture::Value hostArch) {
	for (const auto javaName : getJavaRuntimeOrder(hostArch)) {
		for (const auto& name : JAVA_NAMES) {
			auto path = launcherDirectory / L"runtime" / name / javaName / name / L"bin" / L"javaw.exe";
			logger.log(L"Adding possible java path: " + path.native());
			co_yield std::move(path);
		}
	}
}

void Bootstrap::showErrorMessage() {
	logger.log("Failed to launch showing error dialog");
	ErrorDialog::showErrorDialog();
}

bool Bootstrap::attemptLaunch(const std::filesystem::path& candidatePath) {
	const auto& path = candidatePath.native();
	if (!systemHelper.fileExists(candidatePath)) {
		logger.log(L"Java path (" + path + L") does not exist");
		return false;
	}

	logger.log(L"Testing for valid java at (" + path + L")");
	const auto probe = systemHelper.createProcess(candidatePath, {L"-version"});
	if (!probe) {
		logger.log(std::format(L"Failed to run Java at {} (Windows error {})", path, probe.error().value()));
		return false;
	}
	if (*probe != 0) {
		logger.log(std::format(L"Java at {} returned exit code {}", path, *probe));
		return false;
	}

	logger.log(L"Found valid Java path (" + path + L")");

	const auto bootstrapPath = systemHelper.getBootstrapPath();
	const auto installer = systemHelper.createProcess(
		candidatePath, {L"-jar", bootstrapPath.native(), L"-fabricInstallerBootstrap", L"true"});
	if (!installer) {
		throw std::system_error(installer.error(), "Failed to run the Fabric Installer");
	}
	if (*installer != 0) {
		throw std::runtime_error(std::format("Installer returned exit code {}", *installer));
	}

	return true;
}
