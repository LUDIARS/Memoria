// Domain: web-frontend
#include "ui/ai/recommend_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string_view>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;

namespace {

constexpr double kMinuteMs = 60'000;

constexpr std::array kAnalysts = std::to_array<Choice>({
	{ "browser_history", "ブラウザ" }, { "bookmarks", "ブクマ" }, { "git_commits", "git" }, { "claude_prompts", "Claude" },
	{ "games_apps", "ゲーム/アプリ" }, { "notes_digs", "Dig" }, { "news", "ニュース" }, { "ai_articles", "AI記事" },
});

std::string_view analyst_name(std::string_view kind) {
	const auto found = std::ranges::find(kAnalysts, kind, &Choice::value);
	return found == kAnalysts.end() ? kind : found->label;
}

Html axis_badge(std::string_view axis) {
	if (axis == "stagnation") return badge("停滞打開", "busy");
	return axis == "news_antenna" ? badge("不足補間", "good") : Html();
}

Html labelled(std::string_view label, const std::string& text) {
	return text.empty() ? Html() : html(R"(<p class="why"><strong>{}:</strong> {}</p>)", label, text);
}

Html card(const Json& item, bool is_saved) {
	const std::string& url = item.at("url").as_string();
	const std::string& title = item.at("title").as_string();
	Html kinds;
	for (const Json& kind : item.at("agent_kinds").items()) kinds += badge(analyst_name(kind.as_string()), "plain");
	const Html save = is_saved ? badge("✓ ブックマークに保存済み", "good") : action_button({ .action = std::string(kRecommendPath) + "/save", .label = "保存", .style = "small", .fields = { { "url", url } }, .part = "recommendations" });
	return html(R"(<article class="card"><h3>{} {}</h3><p class="url">{}</p>{}{}<div class="kinds">{}</div><div class="actions">{}<a class="button ghost small" href="{}" data-part="popup">参考にならない</a></div></article>)",
		axis_badge(item.at("axis").as_string()), outside_link(url, title.empty() ? url : title), url, labelled("なぜ", item.at("why").as_string()), labelled("得られるもの", item.at("expected_value").as_string()), kinds,
		save, Link(address(std::string(kRecommendPath) + "/not-useful", { { "url", url } })));
}

//"最終: 2026-01-02 03:04 / 12 分 / 8 件"
Html run_line(const Json& run) {
	if (run.is_null()) return {};
	const Json& finished = run.at("finished_at");
	const double took = run.at("duration_ms").as_number();
	const std::string minutes_taken = took > 0 ? " / " + fixed(std::round(took / kMinuteMs), 0) + " 分" : "";
	const std::string count = run.at("result_count").is_number() ? " / " + plain(run.at("result_count")) + " 件" : "";
	return html(R"(<span class="muted">最終: {}{}{}</span>)", date_time(finished.as_string().empty() ? run.at("started_at") : finished), minutes_taken, count);
}

Html run_button(bool is_running) {
	return action_button({
		.action = std::string(kRecommendPath) + "/run", .label = is_running ? "↻ 再実行 (いまの分析をやめる)" : "いま生成 (5〜30 分)", .style = is_running ? "ghost" : "",
		.question = is_running ? "いま動いている分析をやめて、始めからやり直しますか？" : "", .fields = { { "force", is_running ? "1" : "" } }, .part = "recommendations",
	});
}

Html not_useful_list(const Json& items) {
	Html rows;
	for (const Json& item : items.items()) {
		rows += html(R"(<li><strong>{}</strong><div class="muted">{}</div><p class="why"><strong>今後採用しない判断基準:</strong> {}</p></li>)", item.at("title").as_string(), item.at("url").as_string(), item.at("reason").as_string());
	}
	return html(R"(<section class="panel not-useful"><h3>参考にならないリスト</h3><p class="muted">ここに記録した内容と判断基準は、次回以降のおすすめで採用しません。</p>{}</section>)",
		rows.empty() ? html(R"(<p class="muted">まだ登録されていません。</p>)") : html(R"(<ul class="rows">{}</ul>)", rows));
}

Html unavailable_note(const std::string& reason) {
	return html(R"(<section class="panel"><h3>AI が設定されていません</h3><p>おすすめは AI が作ります。<a href="/ui/settings/ai">設定 → AI / モデル</a> で <code>recommendation_agent</code> (Sonnet がおすすめ) と <code>recommendation_synthesize</code> (Opus がおすすめ) を選んでください。</p><p class="muted">{}</p></section>)", reason);
}

Html item_list(const Json& state, const std::set<std::string>& saved) {
	const bool is_running = state.at("running").as_bool();
	Html cards;
	const Json items = open_items(state);
	for (const Json& item : items.items()) cards += card(item, saved.contains(item.at("url").as_string()));
	const Html running = !is_running ? Html() : html(R"(<section class="panel"><p class="pulse">AI が分析しています… (ふつう 5〜30 分)</p><p class="muted">終わると、自動でここに並びます。詰まったときは「再実行」で始めからやり直せます。</p></section>)");
	const Html nothing = cards.empty() && !is_running ? empty_note(state.at("run").is_null() ? "まだ AI の分析結果がありません。「いま生成」を押して始めてください。" : "いま出せるおすすめはありません。") : Html();
	const Html count = items.items().empty() ? Html() : html(R"(<p class="muted">{} 件</p>)", items.items().size());
	return html(R"(<div class="toolbar">{}<span class="grow"></span>{}</div>{}{}{}<div class="cards recommendations">{}</div>)", run_line(state.at("run")), run_button(is_running), running, nothing, count, cards);
}

}

Json open_items(const Json& state) {
	std::set<std::string> refused;
	for (const Json& item : state.at("not_useful_items").items()) refused.insert(item.at("url").as_string());
	Json items = Json::array();
	for (const Json& item : state.at("items").items()) {
		if (!refused.contains(item.at("url").as_string())) items.push_back(item);
	}
	return items;
}

Html recommend_view(const Json& state, const std::set<std::string>& saved, const Following& making) {
	const Html list = state.at("available").as_bool() ? item_list(state, saved) : unavailable_note(state.at("reason").as_string());
	return html(R"(<p class="muted">直近 1 週間の作業ログ・ブラウザの履歴・ブックマーク・git のコミット・Claude へのプロンプト・ゲーム・ノートとディグを、分野ごとの AI が並べて分析し、もう 1 つの AI がまとめて「いま打開につながる」ものを出します。</p>
<div id="recommendations" data-refresh="{}" data-chain="{}">{}{}</div>)", making.seconds, making.chains, list, not_useful_list(state.at("not_useful_items")));
}

Html not_useful_form(const std::string& title, const std::string& url) {
	return html(R"(<form class="foundation-form" method="post" action="{}" data-part="recommendations">{}{}<p><strong>{}</strong></p>
<label class="field">同じ内容・考え方を次回以降おすすめしないための判断基準<textarea name="reason" maxlength="1000" required>この提案は参考にならないため、同じ趣旨の提案は不要。</textarea></label>
<div class="actions"><button data-while="登録中…">参考にならないリストへ</button></div></form>)", Link(std::string(kRecommendPath) + "/not-useful"), hidden_field("title", title), hidden_field("url", url), title);
}

Html recommend_help() {
	return html(R"(<h3>✨ おすすめ</h3><h4>このタブで何ができるか</h4>
<p>過去のブックマークや訪問の傾向から「次に読むと面白そうなもの」を AI が提案します。</p>
<h4>使い方</h4><ul><li>「いま生成」で作り直す</li><li>気に入ったものは「保存」でブックマークへ</li><li>「これは違う」と思ったら「参考にならない」で断る (書いた判断基準は、次からの提案に効きます)</li></ul>)");
}

}
