// Domain: code-volume
#pragma once
//月ごとの変更行数の集計と、それを描いた 1 枚の HTML
#include <set>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "code_volume/commits.hpp"

namespace memoria::server::code_volume {

//{ generatedAt, authors, timeZone, months: [{ month, days, commits, … }], monthlyAvgChanged, … }。変更行 = 追加 + 削除
[[nodiscard]] portus::Json make_report(const std::vector<std::string>& months, const std::vector<Commit>& commits, const std::vector<Author>& authors, const std::string& generated_at);

struct RenderOptions {
	std::vector<std::string> overflow_days;
	std::set<std::string> private_repos;		//名前を出さず、まとめて「非公開リポ」とする
};
[[nodiscard]] std::string render_html(const portus::Json& report, const RenderOptions& options);

}
