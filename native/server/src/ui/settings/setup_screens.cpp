// Domain: web-frontend
#include "ui/settings/setup_screens.hpp"

#include <algorithm>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/settings/setup";
constexpr const char* kApi = "/api/setup-docs";

Html doc_links(const Json& docs, const std::string& opened) {
	Html out;
	for (const Json& doc : docs.items()) {
		const std::string& key = doc.at("key").as_string();
		out += html(R"(<li><a class="{}" href="{}" data-part="setup-docs">{}</a></li>)", key == opened ? "active" : "", Link(address(kPath, { { "open", key } })), doc.at("title").as_string());
	}
	return html(R"(<ul class="side-list">{}</ul>)", out);
}

Reply show(Visit& visit) {
	const Json docs = visit.get(kApi).at("docs");
	std::string opened = visit.query("open");
	if (opened.empty() && !docs.items().empty()) opened = docs.items().front().at("key").as_string();
	const bool is_known = std::ranges::any_of(docs.items(), [&](const Json& doc) { return doc.at("key").as_string() == opened; });
	const Html text = is_known ? markdown(visit.get(std::string(kApi) + "/" + path_part(opened)).at("body").as_string()) : empty_note("この手引きはありません。");
	return visit.show({
		.tab = "settings", .sub = "setup",
		.body = html(R"(<section class="panel"><h2>🎓 はじめての Memoria</h2><p>はじめに決めておくことと、できることの案内 (6 枚) です。決めてあることは、そのまま残ります。</p>{}</section>
<section id="setup-docs" class="with-side"><details class="side" open><summary>📚 手引き</summary>{}</details><article class="main panel">{}</article></section>)",
			action_button({ .action = "/ui/tutorial/restart", .label = "🎓 はじめての Memoria を開く" }), doc_links(docs, opened), text),
		.styles = { "settings.css" },
	});
}

}

void add_setup_screens(Screens& screens) {
	screens.show(kPath, show);
}

}
