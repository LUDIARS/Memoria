// Domain: plugin-packages
#pragma once
//ユーザーアプリが残す傾向 (グラフにする数の並び)。表は db/schema/plugins.cpp
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::user_apps {

void record_trend(db::Database& db, const std::string& app_id, const std::string& series, double value);

struct TrendQuery {
	std::string app_id;
	std::optional<std::string> series;
	std::optional<std::string> since;		//この時刻 (ISO) から
	double limit = 500;
};

//古い順
[[nodiscard]] portus::Json list_trends(db::Database& db, const TrendQuery& query);
//["furusato_donation_yen", …]
[[nodiscard]] portus::Json list_series(db::Database& db, const std::string& app_id);

}
