// Domain: web-frontend
#include "ui/rss/news_page.hpp"

#include <array>

#include "ui/parts.hpp"

namespace memoria::server::ui::rss_screen {

namespace {

constexpr std::array kViews = std::to_array<Choice>({
	{ "", "📰 ダイジェスト" }, { "discover", "✨ ディスカバー" }, { "latest", "🕐 新着" }, { "starred", "⭐ スター" }, { "feeds", "📡 フィード" }, { "interests", "🎯 興味テーマ" }, { "settings", "⚙ 設定" },
});

Html view_bar(std::string_view chosen) {
	Html links;
	for (const Choice& view : kViews) links += html(R"(<a class="{}" href="{}">{}</a>)", view.value == chosen ? "sub-tab active" : "sub-tab", Link(view_address(view.value)), view.label);
	return html(R"(<nav class="sub-tabs">{}</nav>)", links);
}

}

std::string view_address(std::string_view view) {
	return view.empty() ? kPath : std::string(kPath) + "/" + std::string(view);
}

portus::Reply show_view(const Visit& visit, std::string_view view, const Html& body) {
	return visit.show({
		.tab = "rss",
		.body = html(R"({}<div class="toolbar"><span class="grow"></span><form class="inline" method="post" action="{}"><button class="ghost" data-while="取得中…" title="全部のフィードを今すぐ取りに行きます">⟳ 全部のフィードを更新</button></form></div>{})",
			view_bar(view), Link(view_address("refresh")), body),
		.styles = { "rss.css" }, .scripts = { "rss.js" },
	});
}

std::string_view kind_label(const portus::Json& kind) {
	const std::string& name = kind.as_string();
	if (name == "google_trends") return "📈 トレンド";
	return name == "hatena" ? "🔖 はてブ" : "📰 RSS";
}

}
