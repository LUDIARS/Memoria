// Domain: memo-and-diary
#pragma once
//ページを 1 つ保存する流れ: HTML をファイルへ書き、行を作る
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "bookmarks/html_files.hpp"
#include "db/shared_database.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::bookmarks {

struct SavedPage {
	std::int64_t id = 0;
	std::string title;			//500 文字までに詰めたもの
	bool duplicate = false;		//同じ URL がもうあった (新しくは作っていない)
};

//同じ URL があれば何も書かずに、その番号を返す
[[nodiscard]] std::optional<std::int64_t> find_saved(db::SharedDatabase& database, const std::string& url);
[[nodiscard]] SavedPage save_page(db::SharedDatabase& database, const HtmlFiles& files, const std::string& url, const std::string& title, const std::string& html);

//要約の待ち行列への口
struct SummaryQueue {
	std::function<void(std::int64_t bookmark_id)> enqueue;
	std::function<std::size_t()> depth;
};
//保存したら要約する設定のときだけ、保存したばかりのページの要約を頼む。頼んだら true
bool summarize_if_automatic(db::SharedDatabase& database, const SummaryQueue& summaries, std::int64_t bookmark_id);
[[nodiscard]] bool is_summary_automatic(db::SharedDatabase& database);

struct FetchedPage {
	std::string html;
	std::string title;		//<title>。無ければ空
};
//URL の先を取る。取れなければ例外 (文面は利用者に見せる)、stop で打ち切れば runtime::Stopped
using PageFetcher = std::function<FetchedPage(const std::string& url, const runtime::StopFlag& stop)>;

}
