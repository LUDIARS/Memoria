#include "config.hpp"

#include <map>
#include <string>

#include <memoria/shared/path_text.hpp>

#include "health/service_version.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

EnvLookup fake_env(std::map<std::string, std::string> values) {
	return [values = std::move(values)](const char* name) -> std::optional<std::string> {
		const auto found = values.find(name);
		if (found == values.end()) return std::nullopt;
		return found->second;
	};
}

const std::filesystem::path kServerDir = std::filesystem::path("repo") / "server";

}

TEST(config_defaults, "設定: 既定は 5180 番と、server/ の隣の data") {
	const ServerConfig config = load_server_config(fake_env({}), kServerDir);
	CHECK_EQ(config.port, 5180);
	CHECK(config.data_dir == std::filesystem::path("repo") / "data");
	CHECK(config.public_dir() == kServerDir / "public");
}

TEST(config_env, "設定: 環境変数で変える。番号でない MEMORIA_PORT は断る") {
	const ServerConfig config = load_server_config(fake_env({ { "MEMORIA_PORT", "15180" }, { "MEMORIA_DATA", "別の data" } }), kServerDir);
	CHECK_EQ(config.port, 15180);
	CHECK(config.data_dir == kServerDir / memoria::shared::path_from_utf8("別の data"));
	CHECK_THROWS(load_server_config(fake_env({ { "MEMORIA_PORT", "http" } }), kServerDir));
	CHECK_THROWS(load_server_config(fake_env({ { "MEMORIA_PORT", "70000" } }), kServerDir));
}

TEST(version_order, "版: Excubitor の値を先に見て、空なら次を見る") {
	CHECK_STR(health::resolve_service_version(fake_env({ { "EXCUBITOR_SERVICE_VERSION", " 2.0.0 " }, { "MEMORIA_SERVICE_VERSION", "1.0.0" } }), kServerDir), "2.0.0");
	CHECK_STR(health::resolve_service_version(fake_env({ { "EXCUBITOR_SERVICE_VERSION", " " }, { "npm_package_version", "1.5.0" } }), kServerDir), "1.5.0");
	CHECK_STR(health::resolve_service_version(fake_env({}), kServerDir), "0.0.0+unversioned");
}
