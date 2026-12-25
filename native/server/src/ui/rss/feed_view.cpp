// Domain: web-frontend
#include "ui/rss/feed_view.hpp"

#include <algorithm>
#include <string_view>

#include <portus/util.hpp>

#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/rss/news_page.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;

namespace {

Html add_button(std::string_view label, const Json& feed, std::string_view category, std::string_view hint) {
	return html(R"(<form class="inline" method="post" action="/ui/rss/feeds/add" data-part="screen">{}{}{}<button class="ghost small" data-while="登録中…" title="{}">+ {}</button></form>)",
		hidden_field("url", feed.at("url").as_string()), hidden_field("kind", feed.at("kind").as_string()), hidden_field("category", category), hint, label);
}

Html preset_buttons(const Json& presets, const Json& feeds) {
	Html buttons;
	for (const Json& preset : presets.items()) {
		const bool is_registered = std::ranges::any_of(feeds.items(), [&](const Json& feed) { return feed.at("url") == preset.at("url"); });
		const std::string& label = preset.at("label").as_string();
		buttons += is_registered ? badge("✓ " + label, "good") : add_button(label, preset, preset.at("category").as_string(), preset.at("description").as_string());
	}
	return html(R"(<div class="kinds">{}</div>)", buttons);
}

Html found_list(const FoundFeeds& found) {
	if (!found.items) return {};
	Html rows;
	for (const Json& feed : found.items->items()) {
		const std::string& title = feed.at("title").as_string();
		const std::string& url = feed.at("url").as_string();
		rows += html(R"(<li><div class="toolbar"><span><strong>{}</strong> <span class="muted">{}</span></span><span class="grow"></span>{}</div></li>)",
			title.empty() ? url : title, title.empty() ? "" : url, feed.at("alreadyRegistered").as_bool() ? badge("登録済み", "good") : add_button("追加", feed, "", "このフィードを登録します"));
	}
	return rows.empty() ? html(R"(<p class="muted">「{}」に、RSS / Atom のフィードは見つかりませんでした。</p>)", found.site) : html(R"(<ul class="rows">{}</ul>)", rows);
}

Html feed_row(const Visit& visit, const Json& feed, std::int64_t now) {
	const std::string id = plain(feed.at("id"));
	const std::string part = "feed-" + id;
	const std::string action = std::string(kPath) + "/feeds/" + id;
	const bool is_enabled = feed.at("enabled").as_number() != 0;
	const std::string& title = feed.at("title").as_string();
	const std::string name = title.empty() ? feed.at("url").as_string() : title;
	const std::string& category = feed.at("category").as_string();
	const std::string& status = feed.at("last_status").as_string();
	const Html failure = status == "error" ? html(R"(<p class="failure">⚠ {}</p>)", feed.at("last_error").as_string()) : Html();
	//登録した直後は、裏で記事を取りに行っている
	const Following fetching = follow(visit, is_enabled && status.empty(), "rss-feed-refresh", id, "4");
	return html(R"(<li id="{}" data-refresh="{}" data-chain="{}"><div class="toolbar"><span class="feed-name"><strong>{}</strong> {} {}</span><span class="grow"></span>{}
<form class="inline" method="post" action="{}" data-part="{}"><button class="ghost small" data-while="取得中…">⟳ 今すぐ取得</button></form>{}</div><p class="muted">{} · {} 件 (未読 {}) · {}</p>{}</li>)",
		part, fetching.seconds, fetching.chains, name, badge(kind_label(feed.at("kind")), "plain"), is_enabled ? Html() : badge("休み", "busy"),
		action_button({ .action = action + "/enable", .label = is_enabled ? "休む" : "また取る", .style = "ghost small", .fields = { { "enabled", is_enabled ? "0" : "1" } }, .part = part }), Link(action + "/refresh"), part,
		action_button({ .action = action + "/delete", .label = "削除", .style = "danger small", .question = "「" + name + "」と、その記事を削除しますか？", .part = "screen" }),
		category.empty() ? "未分類" : category, plain(feed.at("article_count")), plain(feed.at("unread_count")), feed.at("last_fetched_at").as_string().empty() ? "未取得" : ago(feed.at("last_fetched_at"), now) + "に取得", failure);
}

}

Html feed_view(const Visit& visit, const Json& feeds, const Json& presets, const FoundFeeds& found) {
	const std::int64_t now = portus::now_ms();
	Html rows;
	for (const Json& feed : feeds.items()) rows += feed_row(visit, feed, now);
	return html(R"(<section class="panel"><h3>フィードを追加</h3><form class="toolbar" method="post" action="/ui/rss/feeds/add" data-part="screen"><input class="grow" type="url" name="url" placeholder="RSS / Atom フィードの URL" aria-label="フィードの URL" required>
<input type="text" name="category" maxlength="40" placeholder="カテゴリ・任意" aria-label="カテゴリ"><button data-while="登録中…">+ 追加</button></form><p class="muted">よく使うもの</p>{}</section>
<section class="panel" id="feed-search"><h3>サイトの URL からフィードを探す</h3><form class="toolbar" method="post" action="/ui/rss/feeds/find" data-part="feed-search"><input class="grow" type="url" name="site" value="{}" placeholder="https://example.com" aria-label="サイトの URL" required><button data-while="探しています…">探す</button></form>{}</section>
<h3>登録済みのフィード ({})</h3>{}<ul class="rows feeds">{}</ul>)",
		preset_buttons(presets, feeds), found.site, found_list(found), feeds.items().size(), rows.empty() ? empty_note("フィードがまだありません。上から追加するか、よく使うものを選んでください。") : Html(), rows);
}

}
