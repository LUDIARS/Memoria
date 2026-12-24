// Domain: discord-integration
#pragma once
//Discord に登録するスラッシュコマンドの一覧
#include <portus/json.hpp>

namespace memoria::server::discord {

[[nodiscard]] portus::Json command_list();

}
