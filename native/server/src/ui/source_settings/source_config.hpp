// Domain: web-frontend
#pragma once
//見に行く相手 (sources) を並べた設定 (更新の監視・買い物)。API は設定の全部をまとめて受けるので、1 つを直すときも全部を送る
#include <span>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::source_settings {

//API が見つけた間違いの、欄の名前ごとの言い方
struct IssueWord {
	std::string_view field;
	std::string_view text;
};

struct ConfigApi {
	const char* address;
	std::span<const IssueWord> words;
};

inline constexpr std::string_view kNewSource = "new";		//番地で、まだ無い相手を表す

//画面で開いている相手。kNewSource なら blank。無ければ null
[[nodiscard]] portus::Json opened_source(const portus::Json& config, std::string_view id, const portus::Json& blank);

//フォームの番地の id。kNewSource なら新しい id を作る
[[nodiscard]] std::string id_to_save(const std::string& id);

//同じ id の相手を置き換える。無ければ後ろへ足す
[[nodiscard]] portus::Json with_source(portus::Json config, const portus::Json& source);
//その id の相手がいなければ 404
[[nodiscard]] portus::Json without_source(portus::Json config, std::string_view id);

//間違いがあれば、どの相手のどの欄かを日本語で書いて断る
void save_config(const Visit& visit, const ConfigApi& api, const portus::Json& config);

}
