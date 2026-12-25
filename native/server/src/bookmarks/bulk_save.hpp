// Domain: memo-and-diary
#pragma once
//いくつかの URL をまとめて保存する (server/lib/bulk-save.ts)。履歴やディグの結果からの保存と、スマホの共有が使う
#include <portus/json.hpp>

#include "bookmarks/saver.hpp"
#include "chains/ledger.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::bookmarks {

struct BulkSaveDeps {
	db::SharedDatabase& database;
	const HtmlFiles& files;
	SummaryQueue summaries;
	PageFetcher fetch_page;
};

//1 件を取りに行って保存する。wanted は要求の本文から来た値。
//  戻り値は { url, status: queued | duplicate | skipped | error, id?, error? }。queued は新しく保存したもの (要約は、保存したら要約する設定のときだけ頼む)
[[nodiscard]] portus::Json save_url(const BulkSaveDeps& deps, const portus::Json& wanted, const runtime::StopFlag& stop);

//50 件までの URL を、5 件ずつの束で保存する 2 つの口 (履歴・見つけたページと、ディグの出典)
[[nodiscard]] http::Routes bulk_save_routes(const BulkSaveDeps& deps, chains::Ledger& ledger);

}
