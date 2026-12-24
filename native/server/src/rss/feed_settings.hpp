// Domain: feed-ingestion
#pragma once
//RSS の設定 (app_settings の rss.*。server/rss/store.ts の RssConfig)
#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "settings/store.hpp"

namespace memoria::server::rss {

constexpr double kMinIntervalMinutes = 5;

struct FeedSettings {
	bool is_enabled = true;			//決まった間隔で取りに行くか
	double interval_minutes = 30;
	bool auto_score = true;
	double min_score_to_notify = 0.75;
	bool notify_enabled = false;
	bool auto_summarize = false;	//点の高い新着を、取り込んだときに要約する

	[[nodiscard]] portus::Json to_json() const;
};

[[nodiscard]] FeedSettings feed_settings(db::Database& db);
//画面から送られた本文を、保存する値にする。形の違う項目は無視する
[[nodiscard]] settings::Patch read_settings_patch(const portus::Json& body);

}
