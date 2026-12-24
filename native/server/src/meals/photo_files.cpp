// Domain: environment-sensing
#include "meals/photo_files.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <random>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/util.hpp>

namespace memoria::server::meals {

namespace {

constexpr std::size_t kMaxFileBytes = 64 * 1024 * 1024;
constexpr int kNameAttempts = 5;

//区切り・ドライブ名・上の階層・制御文字を含まない、1 つのファイルの名前か
bool is_plain_name(std::string_view name) {
	if (name.empty() || name == "." || name == "..") return false;
	return name.find_first_of(std::string_view("/\\:\0", 4)) == std::string_view::npos;
}

}

PhotoFiles::PhotoFiles(std::filesystem::path directory) : directory_(std::filesystem::absolute(directory)) {
	std::filesystem::create_directories(directory_);
}

std::string PhotoFiles::save(std::int64_t meal_id, std::string_view extension, std::string_view bytes) const {
	std::random_device random;
	for (int attempt = 0; attempt < kNameAttempts; ++attempt) {
		const std::string name = std::format("{}-{:08x}{}", meal_id, std::uniform_int_distribution<std::uint32_t>()(random), extension);
		const std::filesystem::path path = directory_ / shared::path_from_utf8(name);
		std::ofstream out(path, std::ios::binary | std::ios::out | std::ios::noreplace);
		if (!out) {
			if (std::filesystem::exists(path)) continue;
			throw std::runtime_error("cannot open " + shared::utf8_from_path(path));
		}
		out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
		out.close();
		if (out) return name;
		std::error_code ignored;		//書けなかった理由のほうを知らせる
		std::filesystem::remove(path, ignored);
		throw std::runtime_error("cannot write " + shared::utf8_from_path(path));
	}
	throw std::runtime_error("no unused file name");
}

std::optional<std::filesystem::path> PhotoFiles::find(const std::string& name) const {
	if (!is_plain_name(name)) return std::nullopt;
	std::filesystem::path path = directory_ / shared::path_from_utf8(name);
	std::error_code error;
	if (!std::filesystem::is_regular_file(path, error)) return std::nullopt;
	return path;
}

std::optional<std::string> PhotoFiles::read(const std::string& name) const {
	const auto path = find(name);
	return path ? shared::read_file(*path, kMaxFileBytes) : std::nullopt;
}

void PhotoFiles::remove(const std::string& name) const {
	const auto path = find(name);
	if (!path) return;
	std::error_code error;
	std::filesystem::remove(*path, error);
	if (error) throw std::runtime_error(error.message());
}

std::string_view photo_extension(std::string_view file_name, std::string_view content_type) {
	constexpr std::pair<std::string_view, std::string_view> kByName[] = {
		{ ".png", ".png" }, { ".heic", ".heic" }, { ".heif", ".heic" }, { ".webp", ".webp" }, { ".jpg", ".jpg" }, { ".jpeg", ".jpg" },
	};
	constexpr std::pair<std::string_view, std::string_view> kByType[] = {
		{ "image/png", ".png" }, { "image/heic", ".heic" }, { "image/heif", ".heic" }, { "image/webp", ".webp" },
	};
	const std::string lower = portus::to_lower(file_name);
	for (const auto& [ending, extension] : kByName) {
		if (lower.ends_with(ending)) return extension;
	}
	for (const auto& [type, extension] : kByType) {
		if (content_type == type) return extension;
	}
	return ".jpg";
}

std::string_view photo_content_type(std::string_view name) {
	if (name.ends_with(".png")) return "image/png";
	if (name.ends_with(".heic") || name.ends_with(".heif")) return "image/heic";
	if (name.ends_with(".webp")) return "image/webp";
	return "image/jpeg";
}

}
