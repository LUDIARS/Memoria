#pragma once
#include <string>

#include <portus/json.hpp>

namespace memoria::server::js {

//JSON.stringify(value, null, 2)
[[nodiscard]] std::string indented_json(const portus::Json& value);

}
