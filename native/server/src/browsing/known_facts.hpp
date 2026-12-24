// Domain: browsing-history
#pragma once
//閲覧の一覧に添える、サイトの辞書 (domain_catalog) とページの情報 (page_metadata)
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::browsing {

//ドメイン名・URL → その行。まだ無いものは入らない
using Facts = std::unordered_map<std::string, portus::Json>;

[[nodiscard]] Facts sites(db::Database& db, const std::vector<std::string>& domains);
[[nodiscard]] Facts pages(db::Database& db, const std::vector<std::string>& urls);

[[nodiscard]] const portus::Json* find_fact(const Facts& facts, const std::optional<std::string>& key);

//行から、名前を挙げた列だけを抜く。行が無ければ null
struct Pick {
	const char* name;
	const char* column;
};
[[nodiscard]] portus::Json pick(const portus::Json* row, std::initializer_list<Pick> columns);

}
