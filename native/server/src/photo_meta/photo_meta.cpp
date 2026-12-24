// Domain: environment-sensing
#include "photo_meta/photo_meta.hpp"

#include "photo_meta/containers.hpp"
#include "photo_meta/tiff.hpp"

namespace memoria::server::photo_meta {

PhotoMeta read_photo_meta(std::string_view file) {
	try {
		const std::optional<ByteView> exif = find_exif(file);
		return exif ? read_tiff(*exif) : PhotoMeta{};
	} catch (const Unreadable&) {
		return {};
	}
}

}
