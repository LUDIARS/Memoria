// Domain: native-foundation
#pragma once
#include <string>

#include <portus/json.hpp>

namespace memoria::server::js {

//JSON.stringify(value, null, 2)
[[nodiscard]] std::string pretty_json(const portus::Json& value);

}
