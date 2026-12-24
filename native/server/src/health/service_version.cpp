// Domain: http-api
#include "health/service_version.hpp"

#include <fstream>
#include <iterator>
#include <optional>

#include <portus/json.hpp>
#include <portus/text.hpp>

namespace memoria::server::health {

namespace {

constexpr const char* kUnknown = "0.0.0+unversioned";

std::optional<std::string> from_manifest(const std::filesystem::path& file) {
	std::ifstream in(file, std::ios::binary);
	if (!in) return std::nullopt;
	const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	try {
		std::string version(portus::ecma_trim(portus::Json::parse(text).at("version").as_string()));
		if (version.empty()) return std::nullopt;
		return version;
	} catch (const portus::JsonError&) {
		return std::nullopt;	//読めない package.json は無いものとして、次の場所を見る
	}
}

}

std::string resolve_service_version(const EnvLookup& env, const std::filesystem::path& server_dir) {
	for (const char* key : { "EXCUBITOR_SERVICE_VERSION", "MEMORIA_SERVICE_VERSION", "npm_package_version" }) {
		const std::string value = env(key).value_or("");
		const std::string_view trimmed = portus::ecma_trim(value);
		if (!trimmed.empty()) return std::string(trimmed);
	}
	for (const auto& dir : { server_dir, server_dir.parent_path() }) {
		if (auto version = from_manifest(dir / "package.json")) return *version;
	}
	return kUnknown;
}

}
