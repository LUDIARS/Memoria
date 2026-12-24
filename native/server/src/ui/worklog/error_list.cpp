// Domain: web-frontend
#include "ui/worklog/error_list.hpp"

#include <string_view>

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui::worklog_screen {

using portus::Json;

namespace {

constexpr double kFirstServerFault = 500;

Html failure_row(const Json& failure) {
	const Json& status = failure.at("status");
	return html(R"(<li><span class="time">{}</span> {} <b>{}</b> <code>{}</code></li>)", date_time(failure.at("occurred_at")), badge("HTTP " + plain(status), status.as_number() >= kFirstServerFault ? "bad" : "busy"),
		failure.at("method").as_string(), failure.at("path").as_string());
}

Html server_failures(const Visit& visit) {
	Json failures;
	try {
		failures = visit.get("/api/error-log").at("items");
	} catch (const Refused&) {
		return empty_note("サーバの記録は、Memoria を動かしている PC からだけ見られます。");
	}
	Html rows;
	for (const Json& failure : failures.items()) rows += failure_row(failure);
	return rows.empty() ? empty_note("記録されたエラーはありません。") : html(R"(<p class="muted">新しいものから 200 件までです。</p><ul class="rows">{}</ul>)", rows);
}

}

portus::Reply show_errors(Visit& visit) {
	Page page = plain_page("errors", html(R"(<section id="page-errors" class="panel" hidden><h3>このブラウザの画面で起きたこと</h3><ul class="rows"></ul></section>
<section class="panel"><div class="toolbar"><h3>サーバが断った要求と、失敗した要求</h3><span class="grow"></span><a class="button ghost" href="{}" data-part="screen">更新</a></div>{}</section>)", Link(path_of("errors")), server_failures(visit)));
	page.scripts = { "worklog-errors.js" };
	return visit.show(page);
}

}
