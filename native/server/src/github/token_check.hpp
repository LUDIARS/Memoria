// Domain: github-access
#pragma once
//GitHub の鍵が使えるかを確かめ、だめなら理由の見当を付ける (server/diary.ts の pingGithub)
#include <string>

#include <portus/json.hpp>

#include "chains/work.hpp"

namespace memoria::server::github {

//{ ok, login?, scopes?, status?, hint?, token_format, probes }。鍵そのものは含めない。
//問い合わせは step の下に 1 つずつ足して、並べて聞く。user が空なら、公開の名前は聞かない。停止は runtime::Stopped
[[nodiscard]] portus::Json check_token(const std::string& api_base, const std::string& token, const std::string& user, chains::Step& step);

}
