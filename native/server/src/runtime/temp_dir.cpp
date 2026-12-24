// Domain: service-runtime
#include "runtime/temp_dir.hpp"

#include <string>
#include <system_error>

#include <portus/crypto.hpp>

#ifndef _WIN32
#include <cerrno>
#include <sys/stat.h>
#endif

namespace memoria::server::runtime {

namespace {

constexpr std::size_t kRandomBytes = 16;

void create_private(const std::filesystem::path& path) {
#ifdef _WIN32
	//利用者ごとの一時フォルダの権限を引き継ぐ
	if (!std::filesystem::create_directory(path)) throw std::filesystem::filesystem_error("temporary directory already exists", path, std::make_error_code(std::errc::file_exists));
#else
	constexpr mode_t kOwnerOnly = 0700;
	if (::mkdir(path.c_str(), kOwnerOnly) != 0) throw std::filesystem::filesystem_error("cannot create a temporary directory", path, std::error_code(errno, std::generic_category()));
#endif
}

}

TempDir::TempDir(std::string_view prefix)
	: path_(std::filesystem::temp_directory_path() / (std::string(prefix) + portus::hex(portus::random_bytes(kRandomBytes)))) {
	create_private(path_);
}

TempDir::~TempDir() {
	std::error_code ignored;	//消せなくても、仕事の結果は変えない
	std::filesystem::remove_all(path_, ignored);
}

}
