// Domain: word-clouds
#pragma once
//クラウドの元になったページの一覧。画面で、語の出どころを開けるようにする
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::word_clouds {

//ほかの領域の表を読む口。DB の鍵の中で呼ぶ
struct SourceReader {
	//新しい順のブックマーク。category が無ければ全部から、limit 件まで
	std::function<portus::Json(db::Database&, const std::optional<std::string>& category, int limit)> bookmarks;
	//1 件。無ければ null
	std::function<portus::Json(db::Database&, double id)> bookmark;
	std::function<portus::Json(db::Database&, double id)> dig_session;
};

//[{ url, title, snippet, kind }]。cloud は store の find の形 (null でもよい)
[[nodiscard]] portus::Json related_pages(db::Database& db, const SourceReader& sources, const portus::Json& cloud);

}
