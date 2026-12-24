// Domain: feed-ingestion
#pragma once
//Yahoo! の「運行情報 関東」のページを読む (server/rail-status/parser.ts)
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::rail_status {

inline constexpr const char* kSourceSite = "https://transit.yahoo.co.jp";
inline constexpr const char* kSourcePath = "/diainfo/area/4";

struct Line {
	std::string id;			//"/diainfo/21/0"
	std::string name;
	std::string company;
	std::string status;		//"平常運転"・"運転見合わせ" など
	std::string detail;

	bool operator==(const Line&) const = default;
	[[nodiscard]] bool is_disrupted() const { return status != "平常運転"; }
};

//画面へ返す形
[[nodiscard]] portus::Json to_json(const Line& line);

struct KantoPage {
	std::string updated_at;			//ページに書かれた「9月24日 13時24分更新」
	std::vector<Line> lines;		//ページの順。同じ路線は 1 つ
};

//形が 1 つでも違えば std::exception。欠けたページを「全線が平常」と読まないため
[[nodiscard]] KantoPage parse_kanto_page(std::string_view html);

}
