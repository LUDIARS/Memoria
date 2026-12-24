// Domain: clever-search
#pragma once
//当たった記録を、種類ごと・月ごとにまとめた報告 (server/clever-search/report.ts)
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::clever_search {

struct ReportOptions {
	std::int64_t now_ms = 0;
	double elapsed_ms = 0;
	std::function<std::size_t(std::size_t)> pick;		//0 から n-1 までのどれか。代表を選ぶときに使う
};

//hits は記録の行。新しい順に並べ直す
[[nodiscard]] portus::Json build_report(const std::string& query, const std::string& normalized_query, std::vector<portus::Json> hits, const ReportOptions& options);

//言葉の前後 110 文字ずつの抜き書き。JS と同じく、切れ目が絵文字の途中なら片割れを残す (JSON では \ud83d の形になる)
[[nodiscard]] std::string excerpt_of(const std::string& title, const std::string& content, const std::string& normalized_query);

}
