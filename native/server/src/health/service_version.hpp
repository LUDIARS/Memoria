// Domain: http-api
#pragma once
//このプロセスが名乗る版 (server/service-version.ts)
#include <filesystem>
#include <string>

#include "config.hpp"

namespace memoria::server::health {

//Excubitor が起動時に渡した値 → MEMORIA_SERVICE_VERSION → npm の値 → package.json。どれも無ければ "0.0.0+unversioned"
[[nodiscard]] std::string resolve_service_version(const EnvLookup& env, const std::filesystem::path& server_dir);

}
