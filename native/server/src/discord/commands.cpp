// Domain: discord-integration
#include "discord/commands.hpp"

#include <utility>

namespace memoria::server::discord {

using portus::Json;

namespace {

enum OptionType { kString = 3, kInteger = 4, kBoolean = 5 };

Json option(OptionType type, const char* name, const char* description, bool is_required = false) {
	return Json::object({ { "type", static_cast<int>(type) }, { "name", name }, { "description", description }, { "required", is_required } });
}

Json limited_text(const char* name, const char* description, int max_length, bool is_required = false) {
	Json made = option(kString, name, description, is_required);
	made.set("max_length", max_length);
	return made;
}

Json command(const char* name, const char* description, Json options = Json::array()) {
	return Json::object({ { "name", name }, { "description", description }, { "options", std::move(options) }, { "type", 1 } });
}

}

Json command_list() {
	constexpr int kMaxTitle = 300;
	constexpr int kMaxAuthor = 120;
	constexpr int kMaxMemo = 4000;
	constexpr int kMaxQuery = 200;
	Json rating = option(kInteger, "rating", "評価 (1〜5)");
	rating.set("min_value", 1);
	rating.set("max_value", 5);
	return Json::array({
		command("recommend", "おすすめを生成して投稿する"),
		command("task", "タスクを登録 (リマインダー付き)", Json::array({ option(kString, "text", "内容", true), option(kString, "due", "期日 (ISO8601)") })),
		command("memo", "メモを登録 (リマインダー無し)", Json::array({ option(kString, "text", "内容", true) })),
		command("mmtask", "タスク残作業検索 (引数なし=今日期限)", Json::array({ option(kString, "query", "プロジェクトコード / カテゴリ / キーワード") })),
		command("book", "良かった本を登録する", Json::array({
			limited_text("title", "タイトル", kMaxTitle, true), limited_text("author", "著者", kMaxAuthor), std::move(rating), limited_text("memo", "感想", kMaxMemo),
		})),
		command("books", "本棚を見る (引数なし = お気に入り)", Json::array({ limited_text("query", "タイトル / 著者 / タグ", kMaxQuery) })),
		command("book-new", "新刊チェックを今すぐ実行する"),
		command("book-suggest", "人気の本サジェスト", Json::array({ option(kBoolean, "refresh", "生成し直す (時間がかかります)") })),
	});
}

}
