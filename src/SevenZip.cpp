#include "SevenZip.h"
#include "raii.h"

#include <7z.h>
#include <7zAlloc.h>
#include <7zCrc.h>
#include <7zFile.h>

#include <algorithm>
#include <format>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {
	constexpr ISzAlloc allocator{SzAlloc, SzFree};

	struct Archive {
		CSzArEx entries{};
		Byte* block{};
		size_t blockSize{};
		UInt32 blockIndex{static_cast<UInt32>(-1)};

		Archive() { SzArEx_Init(&entries); }
		Archive(const Archive&) = delete;
		Archive& operator=(const Archive&) = delete;

		~Archive() {
			SzFree(&allocator, block);
			SzArEx_Free(&entries, &allocator);
		}
	};

	void checkResult(SRes result, std::string_view operation) {
		if (result != SZ_OK) {
			throw std::runtime_error(std::format("{} (7-Zip error {})", operation, result));
		}
	}

	bool isDeviceName(std::wstring_view name) {
		std::wstring stem{name.substr(0, name.find(L'.'))};
		stem.erase(stem.find_last_not_of(L' ') + 1);
		std::ranges::transform(stem, stem.begin(), [](wchar_t ch) {
			return ch >= L'a' && ch <= L'z' ? static_cast<wchar_t>(ch - L'a' + L'A') : ch;
		});

		return stem == L"CON" || stem == L"PRN" || stem == L"AUX" || stem == L"NUL" ||
			stem == L"CONIN$" || stem == L"CONOUT$" ||
			(stem.size() == 4 && (stem.starts_with(L"COM") || stem.starts_with(L"LPT")) &&
				std::wstring_view{L"0123456789\u00b9\u00b2\u00b3"}.contains(stem.back()));
	}

	std::filesystem::path entryPath(const CSzArEx& entries, UInt32 index) {
		std::vector<UInt16> name(SzArEx_GetFileNameUtf16(&entries, index, nullptr));

		if (name.size() < 2) {
			throw std::runtime_error("Missing 7-Zip entry name");
		}

		SzArEx_GetFileNameUtf16(&entries, index, name.data());
		const std::filesystem::path path{std::u16string{name.begin(), name.end() - 1}};

		if (path.has_root_path() || !path.has_filename()) {
			throw std::runtime_error("Invalid 7-Zip entry path");
		}

		for (const auto& part : path) {
			const auto& text{part.native()};

			if (text.ends_with(L'.') || text.ends_with(L' ') || text.find_first_of(L"<>:\"|?*") != std::wstring::npos ||
				std::ranges::any_of(text, [](wchar_t ch) { return ch < L' '; }) || isDeviceName(text)) {
				throw std::runtime_error("Invalid 7-Zip entry path");
			}
		}

		return path;
	}
}

std::generator<const SevenZip::Entry&> SevenZip::entries(std::filesystem::path archive) {
	static std::once_flag crcReady;
	std::call_once(crcReady, [] { CrcGenerateTable(); });

	CFileInStream source{};
	const auto error{InFile_OpenW(&source.file, archive.c_str())};

	if (error) {
		throw std::system_error(static_cast<int>(error), std::system_category(), "Could not open 7-Zip archive");
	}

	const Win32Handle file{source.file.handle};
	FileInStream_CreateVTable(&source);

	std::vector<Byte> readBuffer(1 << 16);
	CLookToRead2 input{};
	LookToRead2_CreateVTable(&input, false);
	input.realStream = &source.vt;
	input.buf = readBuffer.data();
	input.bufSize = readBuffer.size();

	Archive data;
	checkResult(SzArEx_Open(&data.entries, &input.vt, &allocator, &allocator), "Could not read 7-Zip archive");

	const auto& db{data.entries};
	for (UInt32 index{}; index < db.NumFiles; ++index) {
		Entry entry{
			.path = entryPath(db, index),
			.directory = SzArEx_IsDir(&db, index) != 0,
			.percent = static_cast<int>(100ULL * (index + 1) / db.NumFiles),
		};

		if (SzBitWithVals_Check(&db.Attribs, index)) {
			const auto attributes{db.Attribs.Vals[index]};
			constexpr UInt32 unixAttributes{0x8000};
			const auto unixType{(attributes >> 16) & 0170000};

			if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
				((attributes & unixAttributes) && unixType != (entry.directory ? 0040000u : 0100000u))) {
				throw std::runtime_error("Unsupported special entry in 7-Zip archive");
			}
		}

		if (!entry.directory) {
			size_t offset{};
			size_t size{};
			checkResult(SzArEx_Extract(&db, &input.vt, index, &data.blockIndex, &data.block,
				&data.blockSize, &offset, &size, &allocator, &allocator), "Could not extract 7-Zip entry");
			if (size) {
				entry.data = std::as_bytes(std::span{data.block + offset, size});
			}
		}

		co_yield entry;
	}
}
