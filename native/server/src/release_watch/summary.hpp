// Domain: release-watch
#pragma once
//版の説明を、LLM に日本語の箇条書きへまとめさせる
#include <string>

#include "llm/runner.hpp"
#include "release_watch/release.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::release_watch {

//説明が無ければ LLM には頼まず、決まった文を返す。失敗は std::exception
[[nodiscard]] std::string summarize(llm::Runner& llm, const Source& source, const Release& release, const runtime::StopFlag& stop);

}
