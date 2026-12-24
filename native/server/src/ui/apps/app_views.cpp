// Domain: web-frontend
#include "ui/apps/app_views.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::app_screen {

using portus::Json;

namespace {

constexpr std::array kKinds = std::to_array<Choice>({
	{ "", "--" }, { "game", "🎮 ゲーム" }, { "work", "💼 仕事" }, { "browser", "🌐 ブラウザ" }, { "messaging", "💬 メッセージ" },
	{ "media", "🎬 メディア" }, { "creative", "🎨 クリエイティブ" }, { "other", "❓ その他" },
});

std::string_view kind_label(const std::string& kind) {
	const auto found = std::ranges::find(kKinds, std::string_view(kind), &Choice::value);
	return found == kKinds.end() ? std::string_view(kind) : found->label;
}

bool has_words(const Json& app, const std::string& lower_search) {
	return std::ranges::any_of(std::array{ "process_name", "name", "description" }, [&](const char* key) { return portus::to_lower(app.at(key).as_string()).contains(lower_search); });
}

std::string shown_name(const Json& app) {
	const std::string name(portus::ecma_trim(app.at("name").as_string()));
	return name.empty() ? app.at("process_name").as_string() : name;
}

Html labels(const Json& app) {
	const std::string& kind = app.at("kind").as_string();
	const std::string& status = app.at("status").as_string();
	Html out = kind.empty() ? Html() : badge(kind_label(kind), "");
	if (status == "error") out += badge("分類失敗", "bad");
	else if (status != "done") out += badge("分類待ち", "busy");
	if (app.at("user_edited").as_number() != 0) out += badge("✎ 編集済み");
	return out;
}

Html card(const Json& app, const AppPlace& place) {
	const std::string& process = app.at("process_name").as_string();
	const std::string& description = app.at("description").as_string();
	return html(R"(<article class="card"><h3><a class="cover" href="{}" data-part="detail">{}</a></h3><div class="labels">{}</div><p class="app-note">{}</p><div class="foot"><code>{}</code></div></article>)",
		Link(AppPlace{ place.search, process }.address()), shown_name(app), labels(app), description.empty() ? "(未分類)" : description, process);
}

std::string status_text(const Json& app) {
	const std::string& status = app.at("status").as_string();
	const std::string label = status == "done" ? "分類済み" : status == "error" ? "分類失敗" : "分類待ち";
	const std::string& error = app.at("error").as_string();
	return error.empty() ? label : label + " (" + error + ")";
}

}

std::string AppPlace::address() const {
	return ui::address(kPath, { { "q", search }, { "open", opened } });
}

Html list_view(const Json& apps, const AppPlace& place) {
	const std::string search = portus::to_lower(portus::ecma_trim(place.search));
	Html cards;
	std::size_t shown = 0;
	for (const Json& app : apps.items()) {
		if (!has_words(app, search)) continue;
		cards += card(app, place);
		shown += 1;
	}
	const Html nothing = shown > 0 ? Html() : empty_note(search.empty() ? "まだアプリがありません。設定で「PC アプリ使用統計」を入れると、使ったアプリを AI が分類して、ここに並びます。" : "当てはまるアプリはありません。");
	return html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="apps"><input type="search" name="q" value="{}" placeholder="プロセス名・表示名・説明で検索" aria-label="検索"></form>
<div id="apps"><p class="muted">{} 件</p>{}<div class="cards">{}</div></div>)", Link(kPath), place.search, shown, nothing, cards);
}

Html detail_view(const Json& apps, const AppPlace& place) {
	const std::vector<Json>& items = apps.items();
	const auto found = std::ranges::find_if(items, [&](const Json& app) { return app.at("process_name").as_string() == place.opened; });
	if (place.opened.empty() || found == items.end()) return {};
	const std::string& process = place.opened;
	return detail_panel(shown_name(*found), AppPlace{ place.search, "" }.address(), html(R"(<dl class="facts"><dt>プロセス</dt><dd><code>{}</code></dd><dt>状態</dt><dd>{}</dd><dt>分類した日時</dt><dd>{}</dd><dt>自分で編集</dt><dd>{}</dd></dl>
<form class="foundation-form" method="post" action="{}">{}<label class="field">表示名<input type="text" name="name" value="{}" placeholder="未分類"></label>
<label class="field">種類<select name="kind">{}</select></label><label class="field">説明<textarea name="description" rows="3" placeholder="このアプリの 1〜2 文の説明">
{}</textarea></label><div class="actions"><button data-while="保存中…">保存</button></div></form>
<form class="actions" method="post" action="{}">{}<button class="ghost" title="AI に分類させる" data-while="分類しています…">↻ 再分類</button></form>)",
		process, status_text(*found), date_time(found->at("classified_at")), found->at("user_edited").as_number() != 0 ? "✓" : kNothing,
		Link(std::string(kPath) + "/save"), hidden_field("process_name", process), found->at("name").as_string(), choices(kKinds, found->at("kind").as_string()), found->at("description").as_string(),
		Link(std::string(kPath) + "/classify"), hidden_field("process_name", process)));
}

}
