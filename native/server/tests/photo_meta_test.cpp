// Domain: environment-sensing
//たくさんの形と壊れた写真は native/parity/photo-samples.mjs で Node 版 (exifr) と比べる。ここは、Node 版では終わらない壊れ方と、代表の形
#include "photo_meta/photo_meta.hpp"

#include <chrono>
#include <string>

#include "js/date_parse.hpp"
#include "photo_meta/written_time.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace std::string_literals;

namespace {

std::string be32(std::uint32_t value) {
	std::string out;
	for (const int shift : { 24, 16, 8, 0 }) out += static_cast<char>((value >> shift) & 0xFF);
	return out;
}

std::string box(const std::string& kind, const std::string& body) {
	return be32(static_cast<std::uint32_t>(body.size() + 8)) + kind + body;
}

//目次に、撮影日時の区画を指す 1 項目だけを持つ TIFF
std::string tiff_with_date(const std::string& date) {
	return "MM\0\x2A"s + be32(8) + "\0\x01\x87\x69\0\x04"s + be32(1) + be32(26) + be32(0)
		+ "\0\x01\x90\x03\0\x02"s + be32(static_cast<std::uint32_t>(date.size())) + be32(44) + be32(0) + date;
}

//目次に、位置の区画を指す 1 項目だけを持つ TIFF。度だけを書く (分と秒は 0)
std::string tiff_at(std::uint32_t lat, std::uint32_t lon) {
	const auto degrees = [](std::uint32_t value) { return be32(value) + be32(1) + be32(0) + be32(1) + be32(0) + be32(1); };
	return "MM\0\x2A"s + be32(8) + "\0\x01\x88\x25\0\x04"s + be32(1) + be32(26) + be32(0)
		+ "\0\x02\0\x02\0\x05"s + be32(3) + be32(56) + "\0\x04\0\x05"s + be32(3) + be32(80) + be32(0) + degrees(lat) + degrees(lon);
}

std::string iso(const std::optional<std::int64_t>& at) {
	return at ? js::iso_string(static_cast<double>(*at)) : "-";
}

std::string iso_of_wall(const std::string& wall) {
	const auto at = js::parse_date(wall);
	return iso(at);
}

}

TEST(photo_meta_date, "写真: 撮影日時を、この PC の時間帯として読む") {
	const std::string tiff = tiff_with_date("2026:01:02 03:04:05\0"s);
	CHECK_STR(iso(photo_meta::read_photo_meta(tiff).taken_at_ms), iso_of_wall("2026-01-02T03:04:05"));
	const std::string exif = "Exif\0\0"s + tiff;
	const std::string jpeg = "\xFF\xD8\xFF\xE1\0"s + static_cast<char>(exif.size() + 2) + exif + "\xFF\xDA\0\0"s;
	CHECK_STR(iso(photo_meta::read_photo_meta(jpeg).taken_at_ms), iso_of_wall("2026-01-02T03:04:05"));
	CHECK_STR(iso(photo_meta::read_photo_meta(jpeg.substr(0, jpeg.size() - 8)).taken_at_ms), "-");
	CHECK(!photo_meta::read_photo_meta(jpeg).lat);
}

TEST(photo_meta_position, "写真: 地球に無い場所は、位置が無いものとする") {
	CHECK_EQ(photo_meta::read_photo_meta(tiff_at(35, 139)).lon.value_or(0), 139.0);
	CHECK(!photo_meta::read_photo_meta(tiff_at(35, 181)).lon);
	CHECK(!photo_meta::read_photo_meta(tiff_at(35, 181)).lat);
	CHECK(!photo_meta::read_photo_meta(tiff_at(91, 139)).lon);
}

TEST(photo_meta_written_time, "写真: 日時の文字の読み方。足りなければ日時にならず、数でない時刻は 0 時") {
	CHECK_STR(iso(photo_meta::parse_written_time("0000:00:00 00:00:00")), iso_of_wall("1899-11-30T00:00:00"));
	CHECK_STR(iso(photo_meta::parse_written_time("2026:13:01 25:00:60")), iso_of_wall("2027-01-02T01:01:00"));
	CHECK_STR(iso(photo_meta::parse_written_time("2026:01:02 aa:04:05")), iso_of_wall("2026-01-02T00:00:00"));
	CHECK(!photo_meta::parse_written_time("2026:01:02"));
	CHECK(!photo_meta::parse_written_time("x"));
	CHECK(!photo_meta::parse_written_time("99999999999999999999:01:02 03:04:05"));
	CHECK(!photo_meta::parse_written_time("2026:01:02 1e300:04:05"));
}

TEST(photo_meta_endless_boxes, "写真: meta の無い HEIC でも、箱をたどり続けない") {
	const std::string type = box("ftyp", "mif1"s + be32(0) + "mif1heic");
	const auto started = std::chrono::steady_clock::now();
	for (const std::string& rest : { be32(0) + "free", be32(1) + "free" + be32(0xFFFFFFFF) + be32(0xFFFFFFF0), box("free", std::string(64, '\0')), be32(4) + "free", std::string(1'000'000, '\2') }) {
		CHECK(!photo_meta::read_photo_meta(type + rest).taken_at_ms);
	}
	CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(5));
}
