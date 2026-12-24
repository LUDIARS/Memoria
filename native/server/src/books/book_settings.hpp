// Domain: books
#pragma once
//本の設定 (app_settings の books.config)
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::books {

//使う書誌の相手
struct Sources {
	bool google_books = true;
	bool openbd = true;
	bool ndl = true;
	bool rakuten = true;
};

inline constexpr int kDefaultsVersion = 1;

struct Config {
	int defaults_version = kDefaultsVersion;
	bool is_enabled = true;
	int weekly_day = 1;					//0 = 日曜
	int weekly_hour = 8;
	int watch_min_rating = 4;			//この評価からを「良かった本」とする
	int max_watch_targets = 30;
	int lookback_days = 60;				//新刊とみなす発売日の、前と後の幅
	int lookahead_days = 120;
	int suggestion_count = 12;
	std::string rakuten_application_id;
	Sources sources;

	//楽天は、アプリの ID が無ければ使えない
	[[nodiscard]] Sources usable_sources() const;
};

//保存したものが無い・壊れているときは、始めの設定
[[nodiscard]] Config load_config(db::Database& db);
//書いたものを返す
Config save_config(db::Database& db, Config config);

struct CheckedConfig {
	Config config;			//issues が空のときだけ使う
	portus::Json issues;
};
[[nodiscard]] CheckedConfig check_config(const portus::Json& written);

//画面に見せる形。楽天の ID は終わりの 4 文字だけ
[[nodiscard]] portus::Json shown_config(Config config);
//画面から届いた楽天の ID が空か、伏せたままのものなら、今の値を保つ
[[nodiscard]] Config keep_rakuten_id(const Config& current, Config incoming);

}
