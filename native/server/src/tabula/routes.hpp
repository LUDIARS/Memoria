// Domain: tabula-integration
#pragma once
//Tabula への取り次ぎ (server/tabula/)
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"
#include "tabula/client.hpp"
#include "tabula/text_notes.hpp"

namespace memoria::server::tabula {

//画面の中で Tabula の編集画面を開く口 (/tabula/*)。決まったファイルと文書の API だけを、同じ端末の Tabula へ渡す
[[nodiscard]] http::Routes browser_routes(const EnvLookup& env, const runtime::StopFlag& stop);

//文書の一覧と中身を読む口 (/api/tabula*)
[[nodiscard]] http::Routes reader_routes(const EnvLookup& env, const runtime::StopFlag& stop);

struct ChatMessage {
	std::string source;
	portus::Json conversation_id;
	portus::Json role;
	std::string text;
	portus::Json metadata;
};

struct NoteRouteDeps {
	db::SharedDatabase& database;
	const Client& client;
	TextNotes& text_notes;
	EnvLookup env;
	std::function<void(db::Database& db, const ChatMessage& message)> keep_message;		//会話の控えに 1 件足す
	//ブックマーク
	std::function<portus::Json(db::Database& db, double id)> find_bookmark;			//無ければ null
	std::function<std::int64_t(db::Database& db, const std::string& url, const std::string& title)> ensure_bookmark;		//同じ URL のものがあれば、その番号
	std::function<std::optional<std::string>(const std::string& name)> read_snapshot;		//保存した HTML。無い・読めないときは nullopt
};
//会話・Notion・Markdown・保存したページから文書を作る口 (/api/notes/* と /api/bookmarks/:id/reparse)
[[nodiscard]] http::Routes note_routes(const NoteRouteDeps& deps);

//失敗を、理由を付けた 502 にする
[[nodiscard]] http::Routes failures_to_502(http::Routes routes);

}
