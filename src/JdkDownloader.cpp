#include "JdkDownloader.h"
#include "HttpClient.h"
#include "Logger.h"
#include "ProxyDiscovery.h"
#include "Sha256.h"

#include <cstdint>
#include <exception>
#include <expected>
#include <format>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>

namespace {
	std::expected<std::uint64_t, std::exception_ptr> downloadFromHost(const std::wstring& url, std::string_view sha256,
		const std::filesystem::path& partial,
		Logger& logger, const JdkDownloader::Progress& progress, std::stop_token stop) {
		logger.log(std::format(L"Downloading JDK from {}", url));
		const HttpClient client;
		std::exception_ptr failure;

		for (const auto& proxy : ProxyDiscovery::candidates(url)) {
			if (stop.stop_requested()) {
				throw std::system_error(std::make_error_code(std::errc::operation_canceled));
			}

			if (proxy) {
				logger.log(std::format(L"Trying JDK download through proxy {} (port {})", proxy->address, proxy->port));
			} else {
				logger.log(L"Trying JDK download with a direct connection");
			}

			progress(std::nullopt);

			Sha256 hash{};
			std::uint64_t written{};

			try {
				auto response{client.request({.url = url, .stop = stop, .proxy = proxy})};
				const auto length{response.contentLength};

				if (length) {
					progress(0);
				}

				std::ofstream file;
				file.exceptions(std::ios::failbit | std::ios::badbit);
				file.open(partial, std::ios::binary);

				for (const auto bytes : response.data) {
					file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
					hash.update(bytes);
					written += bytes.size();

					if (length) {
						progress(written >= *length ? 100 :
							static_cast<int>(100.0 * static_cast<double>(written) / static_cast<double>(*length)));
					}
				}

				file.close();
			} catch (const std::ios_base::failure&) {
				throw;
			} catch (const Sha256::Error&) {
				throw;
			} catch (const std::runtime_error& error) {
				if (stop.stop_requested()) {
					throw;
				}

				logger.log(std::format("JDK download attempt failed: {}", error.what()).c_str());
				failure = std::current_exception();
				continue;
			}

			const auto digestHex{hash.finishHex()};

			if (digestHex != sha256) {
				logger.log(std::format("JDK SHA-256 mismatch: expected {}, got {}", sha256, digestHex).c_str());
				return std::unexpected{std::make_exception_ptr(std::runtime_error("JDK download SHA-256 checksum mismatch"))};
			}

			return written;
		}

		return std::unexpected{failure};
	}
}

void JdkDownloader::download(const JdkDownloads::Download& download, const std::filesystem::path& destination,
	Logger& logger, const JdkDownloader::Progress& progress, std::stop_token stop) {
	std::exception_ptr failure;

	for (const auto host : download.hosts) {
		const auto url{std::format(L"https://{}{}", host, download.path)};
		const auto written{downloadFromHost(url, download.sha256, destination, logger, progress, stop)};

		if (written) {
			logger.log(std::format(L"Saved JDK archive to {} ({} bytes, SHA-256 verified)", destination.native(), *written));
			return;
		}

		failure = written.error();
	}

	if (failure) {
		std::rethrow_exception(failure);
	}

	throw std::runtime_error("No JDK download hosts configured");
}
