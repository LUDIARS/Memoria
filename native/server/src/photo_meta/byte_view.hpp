// Domain: environment-sensing
#pragma once
//写真のファイルを、数の並び (バイト順つき) として読む。範囲の外を読もうとしたら Unreadable
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace memoria::server::photo_meta {

class Unreadable : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

enum class ByteOrder { big, little };

//ファイルの中の 1 区間。数は区間の中だけを読む。文字の並びは、exifr と同じくファイルの終わりまで読める
//  (書かれた長さが区間を少しはみ出す写真があり、そこで断ると日時が読めなくなる)
class ByteView {
public:
	explicit ByteView(std::string_view file) : file_(file), size_(file.size()) {}

	[[nodiscard]] ByteView part(std::uint64_t offset, std::uint64_t size) const;
	[[nodiscard]] ByteView from(std::uint64_t offset) const;
	void set_order(ByteOrder order) { order_ = order; }

	[[nodiscard]] std::size_t size() const { return size_; }
	//byte_count は 1〜8
	[[nodiscard]] std::uint64_t unsigned_at(std::uint64_t offset, std::size_t byte_count) const;
	[[nodiscard]] std::uint8_t u8(std::uint64_t offset) const { return static_cast<std::uint8_t>(unsigned_at(offset, 1)); }
	[[nodiscard]] std::uint16_t u16(std::uint64_t offset) const { return static_cast<std::uint16_t>(unsigned_at(offset, 2)); }
	[[nodiscard]] std::uint32_t u32(std::uint64_t offset) const { return static_cast<std::uint32_t>(unsigned_at(offset, 4)); }
	[[nodiscard]] std::string_view text(std::uint64_t offset, std::uint64_t length) const;

	//[offset, offset + length) が区間の中か
	[[nodiscard]] bool contains(std::uint64_t offset, std::uint64_t length) const { return offset <= size_ && length <= size_ - offset; }

private:
	std::string_view file_;
	std::size_t start_ = 0;
	std::size_t size_ = 0;
	ByteOrder order_ = ByteOrder::big;
};

}
