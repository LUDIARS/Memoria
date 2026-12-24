// Domain: discord-integration
#pragma once
//定期ブリーフィングを #briefing に 1 組だけ置く (server/discord/briefing-post.ts)。前のものを書き換え、できなければ消して送り直す
#include <string>
#include <vector>

#include "discord/posts.hpp"

namespace memoria::server::discord {

//1 通でも届いたか
bool post_briefing(const Desk& desk, const std::vector<std::string>& parts);

}
