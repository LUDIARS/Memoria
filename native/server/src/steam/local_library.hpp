// Domain: activity-tracking
#pragma once
//この PC の Steam のファイルから、最近遊んだゲームを読む (server/lib/steam-vdf.ts)。API の鍵が無いときに使う
#include <filesystem>
#include <optional>

#include "config.hpp"
#include "steam/web_api.hpp"

namespace memoria::server::steam {

//MEMORIA_STEAM_DIR か、OS ごとの決まった場所。無ければ nullopt
[[nodiscard]] std::optional<std::filesystem::path> find_steam_dir(const EnvLookup& env);

//この PC に入ったことのあるアカウントを全部合わせ、最後に遊んだ順に並べる。名前の分からないものは "appid:<番号>"
[[nodiscard]] PlayedGames played_on_this_machine(const std::optional<std::filesystem::path>& steam_dir);

}
