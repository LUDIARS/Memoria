// Domain: github-access
#pragma once
//この PC の利用者の GitHub の鍵。MEMORIA_GH_TOKEN、GITHUB_TOKEN、`gh auth token` の順に探す
#include <string>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::github {

//見つからなければ空 (鍵なしで聞くと、非公開のリポは数に入らない)。停止は runtime::Stopped
[[nodiscard]] std::string find_cli_token(const EnvLookup& env, const runtime::StopFlag& stop);

}
