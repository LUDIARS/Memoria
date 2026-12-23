#include "ui/entry_screens.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include <portus/http.hpp>

#include "ui/frame.hpp"
#include "ui/parts.hpp"
#include "ui/tab_list.hpp"

namespace memoria::server::ui {

using portus::Reply;

namespace {

constexpr int kNotFound = 404;

//スマホの共有 (/share) は、ここへ ?share=ok&u=<URL> で戻ってくる
std::string share_notice(const Visit& visit) {
	const std::string result = visit.query("share");
	if (result.empty()) return "";
	return result == "ok" ? "📌 「" + visit.query("u") + "」を保存しました" : "⚠ 共有された URL を解釈できませんでした";
}

Reply open_first(Visit& visit) {
	return visit.go(home_of(*find_tab(kFirstTab)), share_notice(visit));
}

Reply show_activity(Visit& visit) {
	return portus::html(activity_badge(visit).str());
}

const SubTab* find_sub(const Tab& tab, std::string_view id) {
	const auto found = std::ranges::find(tab.subs, id, &SubTab::id);
	return found == tab.subs.end() ? nullptr : &*found;
}

//ほかのどの画面にも当たらなかった番地
Reply show_rest(Visit& visit) {
	const std::string path = visit.variable("path");
	if (path.empty()) return open_first(visit);
	const std::string_view tab_id = std::string_view(path).substr(0, path.find('/'));
	const Tab* const tab = find_tab(tab_id);
	if (tab && !tab->subs.empty() && path == tab->id) return visit.go(home_of(*tab));

	const SubTab* const sub = tab && path.size() > tab_id.size() ? find_sub(*tab, std::string_view(path).substr(tab_id.size() + 1)) : nullptr;
	if (tab && (sub || path == tab->id)) {
		return visit.show({
			.tab = tab->id, .sub = sub ? sub->id : "",
			.body = html(R"(<section class="panel"><p>この画面は、まだ新しい形にしていません。</p><p><a class="button" href="/">前の画面で開く</a></p></section>)"),
		});
	}
	return visit.show({ .title = "ありません", .body = empty_note("この番地の画面はありません。"), .status = kNotFound });
}

}

void add_entry_screens(Screens& screens) {
	screens.show("/ui/", open_first);
	screens.show("/ui/parts/activity", show_activity);
	screens.show("/ui/{path:*}", show_rest);
}

}
