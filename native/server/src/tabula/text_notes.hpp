// Domain: tabula-integration
#pragma once
//外の道具が書いた Markdown を Tabula の文書にする (server/tabula/text-note.ts)。同じ external_id なら、何度頼まれても 1 つの文書にする
#include <functional>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <variant>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "tabula/client.hpp"

namespace memoria::server::tabula {

struct TextNote {
	std::string external_id;
	std::string title;
	std::string markdown;
	std::string source;
};
//形が違えば、その理由の文
[[nodiscard]] std::variant<TextNote, std::string> read_text_note(const portus::Json& body);

//Thread-safety: thread-safe。import は鍵の外で呼ぶ。その中から同じ external_id で add を呼ばない
class TextNotes {
public:
	using Import = std::function<portus::Json(const Document& document)>;

	TextNotes(db::SharedDatabase& database, Import import) : database_(database), import_(std::move(import)) {}

	//{ note: { id }, url, external_id, created }。写したことは、Tabula が受け取ってから DB に残す。
	//同じ external_id の頼みが重なったら、先の 1 つの結果を待って使う
	[[nodiscard]] portus::Json add(const TextNote& note);

private:
	[[nodiscard]] std::optional<portus::Json> find(const std::string& external_id);
	[[nodiscard]] portus::Json import_new(const TextNote& note);

	db::SharedDatabase& database_;
	Import import_;
	std::mutex mutex_;
	std::map<std::string, std::shared_future<portus::Json>> running_;
};

}
