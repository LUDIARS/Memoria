// Domain: web-frontend
#include "ui/entry_screens.hpp"

#include <string>

#include <portus/http.hpp>

#include "ui/frame.hpp"
#include "ui/old_addresses.hpp"
#include "ui/parts.hpp"
#include "ui/tab_list.hpp"

namespace memoria::server::ui {

using portus::Reply;

namespace {

constexpr int kNotFound = 404;

//スマホの共有 (/share) は、/?share=ok&u=<URL> へ戻ってくる
std::string share_notice(const Visit& visit) {
	const std::string result = visit.query("share");
	if (result.empty()) return "";
	return result == "ok" ? "📌 「" + visit.query("u") + "」を受け付けました。取り込みに失敗したら通知します" : "⚠ 共有された URL を解釈できませんでした";
}

Reply open_entry(Visit& visit) {
	return visit.go(screen_for_old_address(visit), share_notice(visit));
}

Reply show_activity(Visit& visit) {
	return portus::html(activity_badge(visit).str());
}

//ほかのどの画面にも当たらなかった番地。中のタブだけを省いた番地 (/ui/settings) は、最初のものへ
Reply show_rest(Visit& visit) {
	const std::string path = visit.variable("path");
	if (path.empty()) return open_entry(visit);
	const Tab* const tab = find_tab(path);
	if (tab && !tab->subs.empty()) return visit.go(home_of(*tab));
	return visit.show({ .title = "ありません", .body = empty_note("この番地の画面はありません。"), .status = kNotFound });
}

}

void add_entry_screens(Screens& screens) {
	for (const char* const entry : { "/", "/index.html", "/ui", "/ui/" }) screens.show(entry, open_entry);
	screens.show("/ui/parts/activity", show_activity);
	screens.show("/ui/{path:*}", show_rest);
}

}
