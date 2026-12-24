// Domain: memo-and-diary
#pragma once
//いくつかの URL をまとめて保存する (server/lib/bulk-save.ts)。履歴やディグの結果からの保存と、スマホの共有が使う
#include <portus/json.hpp>

#include "bookmarks/saver.hpp"

namespace memoria::server::bookmarks {

struct BulkSaveDeps {
	db::SharedDatabase& database;
	const HtmlFiles& files;
	SummaryQueue summaries;
	PageFetcher fetch_page;
};

//urls は要求の本文から来た配列。1 件ずつ取りに行くので、終わるまで時間が掛かる
//  戻り値は [{ url, status: queued | duplicate | skipped | error, id?, error? }]。queued は新しく保存したもの (要約は、保存したら要約する設定のときだけ頼む)
[[nodiscard]] portus::Json save_urls(const BulkSaveDeps& deps, const portus::Json& urls);

}
