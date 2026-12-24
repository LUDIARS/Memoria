// Domain: environment-sensing
#include "photo_meta/heif.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace memoria::server::photo_meta {

namespace {

struct Box {
	std::uint64_t length = 0;
	std::string_view kind;
	std::uint64_t start = 0;		//中身の始まり
};

//中身の頭に版と旗の 4 バイトが付いた箱
struct VersionedBox {
	std::uint8_t version = 0;
	std::uint64_t start = 0;
};

Box box_at(const ByteView& file, std::uint64_t offset) {
	constexpr std::uint32_t kLongLength = 1;
	Box box{ .length = file.u32(offset), .kind = file.text(offset + 4, 4), .start = offset + 8 };
	if (box.length == kLongLength) {
		box.length = file.unsigned_at(offset + 8, 8);
		//受け取る写真よりずっと長い。位置の足し算があふれないよう、ここで断る
		if (box.length > std::numeric_limits<std::int32_t>::max()) throw Unreadable("箱が長すぎます");
		box.start += 8;
	}
	return box;
}

VersionedBox open(const ByteView& file, const Box& box) {
	const std::uint32_t version_and_flags = file.u32(box.start);
	return { static_cast<std::uint8_t>(version_and_flags >> 24), box.start + 4 };
}

bool is_photo(const ByteView& file) {
	constexpr std::uint16_t kMaxTypeBytes = 50;
	constexpr std::uint64_t kFirstBrand = 16;
	const std::uint16_t length = file.u16(2);
	if (length > kMaxTypeBytes) return false;
	bool found = false;
	for (std::uint64_t offset = kFirstBrand; offset < length; offset += 4) {
		const std::string_view brand = file.text(offset, 4);
		if (brand == "heic" || brand == "avif") found = true;
	}
	return found;
}

Box find_meta(const ByteView& file) {
	std::uint64_t offset = file.u32(0);
	for (;;) {
		const Box box = box_at(file, offset);
		if (box.kind == "meta") return box;
		//長さ 0 は「ファイルの終わりまで」。この先に meta は無い
		if (box.length == 0) throw Unreadable("meta がありません");
		offset += box.length;
	}
}

struct Indexes {
	std::optional<Box> items;			//iinf: 品の名前
	std::optional<Box> locations;		//iloc: 品の置き場所
};

Indexes find_indexes(const ByteView& file, std::uint64_t offset) {
	Indexes found;
	while (offset + 4 < file.size()) {
		const Box box = box_at(file, offset);
		if (box.kind == "iinf" && !found.items) found.items = box;
		if (box.kind == "iloc" && !found.locations) found.locations = box;
		if (box.length == 0) break;
		offset += box.length;
	}
	return found;
}

std::optional<std::uint64_t> find_exif_item(const ByteView& file, const Box& items) {
	std::uint64_t offset = open(file, items).start;
	std::uint16_t count = file.u16(offset);
	offset += 2;
	for (; count > 0; --count) {
		const Box box = box_at(file, offset);
		const VersionedBox item = open(file, box);
		//最上位の桁が立った版は、exifr では負の数になって読み飛ばされる
		if (item.version >= 2 && item.version < 0x80) {
			const std::size_t id_bytes = item.version == 3 ? 4 : 2;
			if (file.text(item.start + id_bytes + 2, 4) == "Exif") return file.unsigned_at(item.start, id_bytes);
		}
		offset += box.length;
	}
	return std::nullopt;
}

struct Extent {
	std::uint64_t offset = 0;
	std::optional<std::uint64_t> length;		//書かれていなければ、ファイルの終わりまで
};

bool is_number_size(std::size_t bytes) {
	return bytes == 1 || bytes == 2 || bytes == 4 || bytes == 8;
}

std::optional<Extent> find_extent(const ByteView& file, const Box& locations, std::uint64_t wanted) {
	const VersionedBox box = open(file, locations);
	const std::uint8_t sizes = file.u8(box.start);
	const std::uint8_t more_sizes = file.u8(box.start + 1);
	const std::size_t offset_bytes = sizes >> 4;
	const std::size_t length_bytes = sizes & 0xF;
	const std::size_t base_bytes = more_sizes >> 4;
	const std::size_t index_bytes = more_sizes & 0xF;
	const std::size_t id_bytes = box.version == 2 ? 4 : 2;
	const std::size_t method_bytes = box.version == 1 || box.version == 2 ? 2 : 0;

	std::uint64_t offset = box.start + 2;
	std::uint64_t count = file.unsigned_at(offset, id_bytes);
	offset += id_bytes;
	for (; count > 0; --count) {
		const std::uint64_t id = file.unsigned_at(offset, id_bytes);
		offset += id_bytes + method_bytes + 2 + base_bytes;
		const std::uint16_t extents = file.u16(offset);
		offset += 2;
		if (id == wanted) {
			if (!is_number_size(offset_bytes)) return std::nullopt;
			Extent extent{ .offset = file.unsigned_at(offset + index_bytes, offset_bytes), .length = std::nullopt };
			if (is_number_size(length_bytes)) extent.length = file.unsigned_at(offset + index_bytes + offset_bytes, length_bytes);
			return extent;
		}
		offset += extents * static_cast<std::uint64_t>(index_bytes + offset_bytes + length_bytes);
	}
	return std::nullopt;
}

}

std::optional<ByteView> find_in_heif(const ByteView& file) {
	if (!is_photo(file)) throw Unreadable("知らない形のファイルです");
	const Indexes indexes = find_indexes(file, open(file, find_meta(file)).start);
	if (!indexes.items || !indexes.locations) return std::nullopt;
	const std::optional<std::uint64_t> item = find_exif_item(file, *indexes.items);
	if (!item) return std::nullopt;
	const std::optional<Extent> extent = find_extent(file, *indexes.locations, *item);
	if (!extent || extent->offset > file.size()) return std::nullopt;

	//頭に、TIFF の始まりまでの長さが付いている
	const std::uint64_t skipped = 4 + static_cast<std::uint64_t>(file.u32(extent->offset));
	const std::uint64_t start = extent->offset + skipped;
	if (!extent->length || *extent->length == skipped) return file.from(start);
	if (*extent->length < skipped) throw Unreadable("Exif が空です");
	return file.part(start, *extent->length - skipped);
}

}
