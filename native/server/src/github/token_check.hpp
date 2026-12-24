// Domain: github-access
#pragma once
//GitHub の鍵が使えるかを確かめ、だめなら理由の見当を付ける (server/diary.ts の pingGithub)
#include <string>

#include <portus/json.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::github {

//{ ok, login?, scopes?, status?, hint?, token_format, probes }。鍵そのものは含めない。停止は runtime::Stopped
[[nodiscard]] portus::Json check_token(const std::string& api_base, const std::string& token, const std::string& user, runtime::StopFlag stop);

}
