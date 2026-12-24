// Domain: activity-tracking
#pragma once
//使ったアプリの控え (app_samples)。決まった間隔で、最前面のアプリを 1 行ずつ入れる
#include <string>

#include <portus/json.hpp>

#include "activity/foreground_app.hpp"
#include "db/schema/schema.hpp"

namespace memoria::server::activity {

//interval_sec は、この 1 行が表す秒数
void add_app_sample(db::Database& db, const ForegroundApp& app, double interval_sec);

//新しい順
[[nodiscard]] portus::Json recent_app_samples(db::Database& db, double limit);
//date はこの PC の時間帯の日付。長く使った順に 50 個
[[nodiscard]] portus::Json app_totals_on(db::Database& db, const std::string& date);

//{ date, work_total_sec, work_total_min, work_samples, by_kind }。分類の済んだアプリだけを数える
[[nodiscard]] portus::Json work_time_on(db::Database& db, const std::string& date);

}
