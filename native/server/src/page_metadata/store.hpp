// Domain: feed-ingestion
#pragma once
//page_metadata の表 (URL ごとの題名・説明・絵)
#include <optional>
#include <string>
#include <string_view>

#include "db/schema/schema.hpp"

namespace memoria::server::page_metadata {

//nullopt の項目は、いまの値を残す (error だけは消す)
struct Patch {
	std::optional<std::string> title;
	std::optional<std::string> meta_description;
	std::optional<std::string> og_title;
	std::optional<std::string> og_description;
	std::optional<std::string> og_image;
	std::optional<std::string> og_type;
	std::optional<std::string> content_type;
	std::optional<double> http_status;
	std::optional<std::string> summary;
	std::optional<std::string> kind;
	std::optional<std::string> status;
	std::optional<std::string> error;
};

//行が無ければ、取得待ちの行を作る。作ったら真
bool insert_pending(db::Database& db, std::string_view url);
//取得待ちのまま残っているもの。新しい順に limit 件まで
[[nodiscard]] std::vector<std::string> list_pending(db::Database& db, int limit);
void update(db::Database& db, std::string_view url, const Patch& patch);
void remove(db::Database& db, std::string_view url);

}
