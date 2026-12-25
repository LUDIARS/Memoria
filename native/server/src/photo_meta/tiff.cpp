// Domain: environment-sensing
#include "photo_meta/tiff.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "photo_meta/written_time.hpp"

namespace memoria::server::photo_meta {

namespace {

constexpr std::uint16_t kLittleEndian = 0x4949;
constexpr std::uint64_t kHeaderBytes = 8;
constexpr std::uint64_t kEntryBytes = 12;
constexpr double kMostLatitude = 90;
constexpr double kMostLongitude = 180;

enum Tag : std::uint16_t {
	kLatitudeRef = 0x0001,
	kLatitude = 0x0002,
	kLongitudeRef = 0x0003,
	kLongitude = 0x0004,
	kModified = 0x0132,
	kExifBlock = 0x8769,
	kGpsBlock = 0x8825,
	kInteropBlock = 0xA005,
	kTaken = 0x9003,
	kDigitized = 0x9004,
};

enum class Type : std::uint16_t {
	u8 = 1, ascii, u16, u32, u_ratio, s8, raw, s16, s32, s_ratio, f32, f64, block,
};

//種類ごとの 1 個のバイト数 (0 番は使わない)
constexpr std::uint64_t kTypeBytes[] = { 0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8, 4 };

struct Field {
	Type type = Type::u8;
	std::uint32_t count = 0;
	std::uint64_t offset = 0;		//値の位置
};

using Fields = std::map<std::uint16_t, Field>;

//値の全部が読める所にあることまで確かめる。中身は、使うものだけを後で読む
Field field_at(const ByteView& body, std::uint64_t entry) {
	const std::uint16_t type = body.u16(entry + 2);
	const std::uint32_t count = body.u32(entry + 4);
	if (type == 0 || type >= std::size(kTypeBytes)) throw Unreadable("知らない種類の値です");
	const std::uint64_t total = kTypeBytes[type] * count;
	const Field field{ static_cast<Type>(type), count, total <= 4 ? entry + 8 : body.u32(entry + 8) };
	if (field.offset > body.size()) throw Unreadable("値の位置がはみ出しています");
	if (field.type == Type::u8 || field.type == Type::ascii || field.type == Type::raw) {
		//1 個だけでも、exifr は並びとして読む
		(void)body.text(field.offset, count);
	} else if (count > 0 && !body.contains(field.offset, total)) {
		throw Unreadable("値がはみ出しています");
	}
	return field;
}

//wanted があれば、それぞれ最初に出てきたものだけを読み、揃えばそこで終える。無ければ全部を読む (同じ札は後のものが残る)
void read_fields(const ByteView& body, std::uint64_t offset, std::vector<std::uint16_t> wanted, Fields& out) {
	const bool reads_all = wanted.empty();
	const std::uint16_t count = body.u16(offset);
	offset += 2;
	for (std::uint16_t i = 0; i < count; ++i, offset += kEntryBytes) {
		const std::uint16_t tag = body.u16(offset);
		if (reads_all) {
			out.insert_or_assign(tag, field_at(body, offset));
			continue;
		}
		const auto found = std::ranges::find(wanted, tag);
		if (found == wanted.end()) continue;
		out.emplace(tag, field_at(body, offset));
		wanted.erase(found);
		if (wanted.empty()) return;
	}
}

//途中で壊れていれば false。out には、そこまでに読めたものが残る
bool try_read_fields(const ByteView& body, std::uint64_t offset, std::vector<std::uint16_t> wanted, Fields& out) {
	try {
		read_fields(body, offset, std::move(wanted), out);
		return true;
	} catch (const Unreadable&) {
		return false;
	}
}

double number_at(const ByteView& body, const Field& field, std::uint32_t index) {
	const std::uint64_t at = field.offset + index * kTypeBytes[static_cast<std::size_t>(field.type)];
	const auto s32 = [&](std::uint64_t offset) { return static_cast<double>(std::bit_cast<std::int32_t>(body.u32(offset))); };
	switch (field.type) {
	case Type::u8:
	case Type::raw: return static_cast<unsigned char>(body.text(at, 1).front());
	case Type::u16: return body.u16(at);
	case Type::u32:
	case Type::block: return body.u32(at);
	case Type::u_ratio: return static_cast<double>(body.u32(at)) / static_cast<double>(body.u32(at + 4));
	case Type::s8: return std::bit_cast<std::int8_t>(body.u8(at));
	case Type::s16: return std::bit_cast<std::int16_t>(body.u16(at));
	case Type::s32: return s32(at);
	case Type::s_ratio: return s32(at) / s32(at + 4);
	case Type::f32: return std::bit_cast<float>(body.u32(at));
	case Type::f64: return std::bit_cast<double>(body.unsigned_at(at, 8));
	case Type::ascii: break;
	}
	return std::numeric_limits<double>::quiet_NaN();
}

const Field* find(const Fields& fields, Tag tag) {
	const auto found = fields.find(tag);
	return found == fields.end() ? nullptr : &found->second;
}

//終わりの NUL と前後の空白を除いた文字。空なら nullopt
std::optional<std::string> text_of(const ByteView& body, const Field* field) {
	if (!field || field->type != Type::ascii) return std::nullopt;
	std::string text = portus::utf8_decode_lossy(body.text(field->offset, field->count));
	text.erase(text.find_last_not_of('\0') + 1);
	text = std::string(portus::ecma_trim(text));
	return text.empty() ? std::nullopt : std::optional(std::move(text));
}

std::optional<std::int64_t> time_of(const ByteView& body, const Fields& fields, Tag tag) {
	const std::optional<std::string> text = text_of(body, find(fields, tag));
	return text ? parse_written_time(*text) : std::nullopt;
}

//別の区画の位置。1 つの数で書かれていなければ、その区画は無いものとする
std::optional<std::uint64_t> pointer_of(const ByteView& body, const Fields& fields, Tag tag) {
	const Field* field = find(fields, tag);
	if (!field || field->count != 1 || field->type == Type::u8 || field->type == Type::raw) return std::nullopt;
	const double value = number_at(body, *field, 0);
	if (!(value >= 0) || value > static_cast<double>(body.size())) return std::nullopt;
	return static_cast<std::uint64_t>(value);
}

bool is_list(const ByteView& body, const Field& field) {
	if (field.type == Type::ascii) return text_of(body, &field).has_value();
	return field.count != 1 || field.type == Type::u8 || field.type == Type::raw;
}

//度・分・秒の 3 つの数。向きが南か西なら負
std::optional<double> degrees_of(const ByteView& body, const Fields& fields, Tag tag, Tag ref_tag) {
	const Field& field = *find(fields, tag);
	constexpr std::uint32_t kParts = 3;
	if (field.type == Type::ascii || field.count < kParts) return std::nullopt;
	double degrees = number_at(body, field, 0) + number_at(body, field, 1) / 60 + number_at(body, field, 2) / 3600;
	//4 つ以上あると、exifr は 4 つめを向きとして読むので、向きの札を見ない
	const std::optional<std::string> ref = field.count == kParts ? text_of(body, find(fields, ref_tag)) : std::nullopt;
	if (ref == "S" || ref == "W") degrees *= -1;
	return std::isfinite(degrees) ? std::optional(degrees) : std::nullopt;
}

void read_position(const ByteView& body, const Fields& fields, PhotoMeta& out) {
	if (!find(fields, kLatitude) || !find(fields, kLongitude)) return;
	//緯度が並びでなければ、exifr はそこで失敗して経度も読まない
	if (!is_list(body, *find(fields, kLatitude))) return;
	const std::optional<double> lat = degrees_of(body, fields, kLatitude, kLatitudeRef);
	const std::optional<double> lon = degrees_of(body, fields, kLongitude, kLongitudeRef);
	//地球に無い場所なら、もう片方も信じない
	if (std::abs(lat.value_or(0)) > kMostLatitude || std::abs(lon.value_or(0)) > kMostLongitude) return;
	out.lat = lat;
	out.lon = lon;
}

}

PhotoMeta read_tiff(ByteView body) {
	if (body.u16(0) == kLittleEndian) body.set_order(ByteOrder::little);
	const std::uint32_t first_block = body.u32(4);
	if (first_block < kHeaderBytes) throw Unreadable("目次の位置がおかしいです");
	Fields main;
	read_fields(body, first_block, { kModified, kExifBlock, kGpsBlock, kInteropBlock }, main);

	Fields exif;
	if (const auto offset = pointer_of(body, main, kExifBlock)) {
		//壊れていても、それより前に読めた日時は使う
		(void)try_read_fields(body, *offset, { kTaken, kDigitized, kInteropBlock }, exif);
	}
	PhotoMeta out;
	out.taken_at_ms = time_of(body, exif, kTaken);
	if (!out.taken_at_ms) out.taken_at_ms = time_of(body, exif, kDigitized);
	if (!out.taken_at_ms) out.taken_at_ms = time_of(body, main, kModified);

	if (const auto offset = pointer_of(body, main, kGpsBlock)) {
		//位置は、区画の全部が読めたときだけ使う
		Fields gps;
		if (try_read_fields(body, *offset, {}, gps)) read_position(body, gps, out);
	}
	return out;
}

}
