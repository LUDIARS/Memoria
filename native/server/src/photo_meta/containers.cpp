// Domain: environment-sensing
#include "photo_meta/containers.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>

#include <portus/util.hpp>

#include "photo_meta/heif.hpp"

namespace memoria::server::photo_meta {

namespace {

constexpr std::uint16_t kJpegStart = 0xFFD8;
constexpr std::uint16_t kPngStart = 0x8950;
constexpr std::uint16_t kTiffLittle = 0x4949;
constexpr std::uint16_t kTiffBig = 0x4D4D;

constexpr std::uint8_t kMarker = 0xFF;
constexpr std::uint8_t kFirstApp = 0xE0;
constexpr std::uint8_t kLastApp = 0xEF;
constexpr std::uint8_t kApp1 = 0xE1;
constexpr std::uint8_t kStartOfScan = 0xDA;		//ここから先は画素
constexpr std::uint8_t kSizedMarkers[] = { 0xC0, 0xC2, 0xC4, 0xDB, 0xDD, 0xFE };
constexpr std::uint32_t kExifName = 0x45786966;
constexpr std::uint64_t kExifHeaderBytes = 10;		//印 2・長さ 2・"Exif\0\0"

//exifr と同じく、長さが 0 と書かれていれば 64 KiB とみなし、ファイルの終わりにちょうど届く区間も断る (写真では、後ろに必ず画素が続く)
ByteView segment_at(const ByteView& file, std::uint64_t start, std::uint64_t written_size) {
	constexpr std::uint64_t kUnknownBytes = 65536;
	const std::uint64_t size = written_size == 0 ? kUnknownBytes : written_size;
	if (start + size >= file.size()) throw Unreadable("区間がファイルの終わりを越えています");
	return file.part(start, size);
}

std::optional<ByteView> find_in_jpeg(const ByteView& file) {
	for (std::uint64_t offset = 0; offset + 2 < file.size(); ++offset) {
		if (file.u8(offset) != kMarker) continue;
		const std::uint8_t kind = file.u8(offset + 1);
		const bool is_app = kind >= kFirstApp && kind <= kLastApp;
		if (!is_app && kind != kStartOfScan && std::ranges::find(kSizedMarkers, kind) == std::end(kSizedMarkers)) continue;
		const std::uint16_t length = file.u16(offset + 2);
		if (kind == kStartOfScan) return std::nullopt;
		if (kind == kApp1 && file.u32(offset + 4) == kExifName && file.u16(offset + 8) == 0) {
			if (length + 2U < kExifHeaderBytes) throw Unreadable("Exif が短すぎます");
			return segment_at(file, offset + kExifHeaderBytes, length + 2U - kExifHeaderBytes);
		}
		offset += length + 1U;
	}
	return std::nullopt;
}

std::optional<ByteView> find_in_png(const ByteView& file) {
	constexpr std::uint32_t kSignature[] = { 0x89504E47, 0x0D0A1A0A };
	constexpr std::string_view kExif = "exif";
	constexpr std::string_view kDescribing[] = { "ihdr", "iccp", "text", "itxt", kExif };
	constexpr std::uint64_t kChunkFrameBytes = 12;		//長さ 4・種類 4・検査の値 4
	if (file.u32(0) != kSignature[0] || file.u32(4) != kSignature[1]) throw Unreadable("PNG ではありません");
	std::optional<ByteView> found;
	for (std::uint64_t offset = 8; offset < file.size();) {
		const std::uint32_t size = file.u32(offset);
		const std::string kind = portus::to_lower(file.text(offset + 4, 4));
		if (std::ranges::find(kDescribing, kind) != std::end(kDescribing)) {
			const ByteView chunk = segment_at(file, offset + 8, size);
			if (kind == kExif && !found) found = chunk;
		}
		offset += size + kChunkFrameBytes;
	}
	return found;
}

}

std::optional<ByteView> find_exif(std::string_view bytes) {
	const ByteView file(bytes);
	switch (file.u16(0)) {
	case kJpegStart: return find_in_jpeg(file);
	case kPngStart: return find_in_png(file);
	case kTiffLittle:
	case kTiffBig: return file;
	case 0: return find_in_heif(file);
	default: throw Unreadable("知らない形のファイルです");
	}
}

}
