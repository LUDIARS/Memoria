// Domain: line-integration
#pragma once
//LINE へ送るための設定 (app_settings)。トークンは画面にも記録にも出さない
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::line {

struct Settings {
	std::string token;		//チャネルアクセストークン。未設定なら空
	std::string to;			//送り先の ID (利用者 U…・グループ C…・ルーム R…)
};

[[nodiscard]] Settings load_settings(db::Database& db);

//{ token_set, to }
[[nodiscard]] portus::Json settings_view(const Settings& settings);

//本文 { token?, clearToken?, to? } を確かめて保存する。形が違えば理由を返して、何も保存しない
[[nodiscard]] std::optional<std::string> save_settings(db::Database& db, const portus::Json& patch);

}
