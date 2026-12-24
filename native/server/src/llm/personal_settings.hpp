// Domain: ai-hub
#pragma once
//LLM の設定の画面が一緒に扱う、日記の覚え書きと利用者の体の情報 (適正カロリーの計算に使う)
#include <portus/json.hpp>

#include "settings/store.hpp"

namespace memoria::server::llm {

//view へ diary_global_memo と user_profile を足す
void add_personal_view(portus::Json& view, const settings::Values& values);
//PATCH の本文のうち、受け付けるものだけを patch へ足す
void add_personal_patch(settings::Patch& patch, const portus::Json& body);

}
