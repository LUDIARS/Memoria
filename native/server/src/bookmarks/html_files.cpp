// Domain: memo-and-diary
#include "bookmarks/html_files.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <random>
#include <stdexcept>
#include <system_error>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/util.hpp>

namespace memoria::server::bookmarks {

namespace {

constexpr std::size_t kMaxFileBytes = 256 * 1024 * 1024;
constexpr int kRandomChars = 6;

//"2026-01-02T03-04-05-678Z_a1b2c3.html"
std::string new_file_name() {
	constexpr std::string_view kDigits = "0123456789abcdefghijklmnopqrstuvwxyz";
	std::string name = portus::iso_time(portus::now_ms());
	std::ranges::replace_if(name, [](char c) { return c == ':' || c == '.'; }, '-');
	name += '_';
	std::random_device random;
	std::uniform_int_distribution<std::size_t> digit(0, kDigits.size() - 1);
	for (int i = 0; i < kRandomChars; ++i) name += kDigits[digit(random)];
	return name + ".html";
}

}

HtmlFiles::HtmlFiles(std::filesystem::path directory) : directory_(std::move(directory)) {
	std::filesystem::create_directories(directory_);
}

std::filesystem::path HtmlFiles::path_of(const std::string& name) const {
	return directory_ / shared::path_from_utf8(name);
}

std::string HtmlFiles::save(std::string_view html) const {
	const std::string name = new_file_name();
	const std::filesystem::path path = path_of(name);
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	out.write(html.data(), static_cast<std::streamsize>(html.size()));
	out.close();
	if (!out) {
		remove(name);
		throw std::runtime_error("cannot write " + shared::utf8_from_path(path));
	}
	return name;
}

bool HtmlFiles::is_inside(const std::string& name) const {
	const std::filesystem::path relative = path_of(name).lexically_normal().lexically_relative(directory_.lexically_normal());
	return !relative.empty() && *relative.begin() != "..";
}

bool HtmlFiles::exists(const std::string& name) const {
	std::error_code error;
	return !name.empty() && std::filesystem::is_regular_file(path_of(name), error);
}

std::optional<std::string> HtmlFiles::read(const std::string& name) const {
	if (!exists(name) || !is_inside(name)) return std::nullopt;
	return shared::read_file(path_of(name), kMaxFileBytes);
}

void HtmlFiles::remove(const std::string& name) const noexcept {
	try {
		std::error_code error;
		if (exists(name)) std::filesystem::remove(path_of(name), error);
	} catch (const std::exception&) {
		//名前をパスにできなかった。消すものは無い
		return;
	}
}

}
