// Domain: plugin-framework
#pragma once
//この端末と利用者の名前
#include <string>

namespace memoria::mcp::hooks {

[[nodiscard]] std::string host_name();
//分からなければ空
[[nodiscard]] std::string user_name();

}
