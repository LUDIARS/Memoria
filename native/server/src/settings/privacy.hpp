// Domain: http-api
#pragma once
//機能の入り切りと、プライバシーの設定 (server/lib/privacy.ts)
#include <string_view>

#include <portus/json.hpp>

#include "settings/store.hpp"

namespace memoria::server::settings {

//画面と API が読む形
[[nodiscard]] portus::Json privacy_view(const Values& values);

//画面から来た変更のうち、受け付けるものだけを設定の名前へ直す
[[nodiscard]] Patch privacy_patch(const portus::Json& body);

//name は privacy_view のキー ("meals_enabled" など)。知らない名前は std::invalid_argument
[[nodiscard]] bool feature_enabled(const Values& values, std::string_view name);

}
