// Domain: environment-sensing
#include "photo_meta/byte_view.hpp"

namespace memoria::server::photo_meta {

ByteView ByteView::part(std::uint64_t offset, std::uint64_t size) const {
	if (!contains(offset, size)) throw Unreadable("区間がはみ出しています");
	ByteView out(file_);
	out.start_ = start_ + static_cast<std::size_t>(offset);
	out.size_ = static_cast<std::size_t>(size);
	return out;
}

ByteView ByteView::from(std::uint64_t offset) const {
	return part(offset, offset <= size_ ? size_ - offset : 0);
}

std::uint64_t ByteView::unsigned_at(std::uint64_t offset, std::size_t byte_count) const {
	if (!contains(offset, byte_count)) throw Unreadable("途中で切れています");
	const std::string_view bytes = file_.substr(start_ + static_cast<std::size_t>(offset), byte_count);
	std::uint64_t value = 0;
	for (std::size_t i = 0; i < byte_count; ++i) {
		const char byte = bytes[order_ == ByteOrder::big ? i : byte_count - 1 - i];
		value = (value << 8) | static_cast<unsigned char>(byte);
	}
	return value;
}

std::string_view ByteView::text(std::uint64_t offset, std::uint64_t length) const {
	const std::size_t rest = file_.size() - start_;
	if (offset > rest || length > rest - offset) throw Unreadable("文字の途中で切れています");
	return file_.substr(start_ + static_cast<std::size_t>(offset), static_cast<std::size_t>(length));
}

}
