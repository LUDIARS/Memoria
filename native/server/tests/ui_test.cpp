// Domain: web-frontend
//画面の土台。フォームを送ったあとの DB は native/parity/cases/ui-*.mjs で、画面の JS は native/parity/ui-script.mjs で確かめる。
//Markdown の期待値は、前の画面の renderMarkdownBlock が出したもの (そろえ方だけは style の代わりにクラス、リンクの属性の順は違う)
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/http.hpp>
#include <portus/json.hpp>

#include "error_log/routes.hpp"
#include "http/reply.hpp"
#include "test.hpp"
#include "ui/address.hpp"
#include "ui/api.hpp"
#include "ui/chart.hpp"
#include "ui/form.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/markdown.hpp"
#include "ui/notice.hpp"
#include "ui/parts.hpp"
#include "ui/screens.hpp"
#include "ui/tab_list.hpp"

using namespace memoria::server;
using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

RequestContext posted(std::string body, const char* type = "application/x-www-form-urlencoded") {
	RequestContext ctx;
	ctx.method = "POST";
	ctx.headers.add("content-type", type);
	ctx.body = std::move(body);
	return ctx;
}

std::string header(const Reply& reply, std::string_view name) {
	for (const auto& [key, value] : reply.headers) {
		if (key == name) return value;
	}
	return "";
}

//骨組みが読む 2 つの API と、試しの API
struct FakeApi {
	std::vector<std::string> received;
	std::vector<std::string> failures;

	std::shared_ptr<const ui::Api> make() {
		http::Routes routes;
		routes.emplace_back("GET", "/api/privacy/settings", [](RequestContext&) { return http::json_reply(Json::object({ { "settings", Json::object({ { "meals_visible", false } }) } })); });
		routes.emplace_back("GET", "/api/queue/items", [](RequestContext&) {
			return http::json_reply(Json::object({ { "dig", Json::object({ { "items", Json::array({ 1, 2 }) } }) } }));
		});
		routes.emplace_back("PATCH", "/api/things/{id}", [this](RequestContext& ctx) {
			received.push_back(ctx.params.at("id").as_string() + " " + ctx.query.at("q").as_string() + " " + ctx.headers.get("content-type") + " " + ctx.headers.get("host") + " " + ctx.body);
			return http::json_reply(Json::object({ { "ok", true } }));
		});
		routes.emplace_back("GET", "/api/refuses", [](RequestContext&) { return http::error_reply("だめ <b>", 409); });
		return std::make_shared<const ui::Api>(std::move(routes), [this](const std::string& method, std::string_view path, int status, const portus::Logger&) {
			failures.push_back(method + " " + std::string(path) + " " + std::to_string(status));
		});
	}
};

Reply run(http::Routes routes, RequestContext& ctx, const std::string& target) {
	const portus::Router router(std::move(routes));
	const auto found = router.match(ctx.method, target);
	ctx.target = target;
	ctx.path = target.substr(0, target.find('?'));
	ctx.params = found->params;
	return found->def->handler(ctx);
}

}

TEST(ui_form, "画面: フォームの改行は LF、+ は空白、同じ名前はいくつでも。空の欄は null") {
	const RequestContext ctx = posted("memo=1%0D%0A2%0D%0A&name=+a+b+&ids=3&ids=1&n=+2.5+&bad=x&none=");
	const ui::Form form(ctx);
	CHECK_STR(form.text("memo"), "1\n2\n");
	CHECK_STR(form.trimmed("name"), "a b");
	CHECK_EQ(form.all("ids").size(), std::size_t{ 2 });
	CHECK_EQ(form.number("n").value_or(0), 2.5);
	CHECK(!form.number("bad") && !form.number("none") && !form.number("missing"));
	CHECK(form.text_or_null("none").is_null() && form.number_or_null("n") == Json(2.5));
	CHECK(form.has("none") && !form.has("missing"));
	CHECK_STR(ui::comma_list(" a,, 日本 ,b c ").dump(), R"(["a","日本","b c"])");
	const RequestContext json = posted("{}", "application/json");
	CHECK_THROWS(ui::Form(json));
}

TEST(ui_form_file, "画面: ファイル付きのフォーム。選ばなかったファイルは無いものにする") {
	const std::string body = "--x\r\ncontent-disposition: form-data; name=\"note\"\r\n\r\na\r\nb\r\n--x\r\ncontent-disposition: form-data; name=\"file\"; filename=\"a.json\"\r\n\r\n{\r\n}\r\n"
		"--x\r\ncontent-disposition: form-data; name=\"empty\"; filename=\"\"\r\ncontent-type: application/octet-stream\r\n\r\n\r\n--x--\r\n";
	const RequestContext ctx = posted(body, "multipart/form-data; boundary=x");
	const ui::Form form(ctx);
	CHECK_STR(form.text("note"), "a\nb");
	CHECK_STR(form.file("file").value_or(""), "{\r\n}");
	CHECK(!form.file("empty") && !form.file("none"));
	const RequestContext broken = posted("x", "multipart/form-data; boundary=x");
	CHECK_THROWS(ui::Form(broken));
}

TEST(ui_address, "画面: 番地は、空でない値だけを付ける。戻り先は、同じサイトの /ui/ の下だけ") {
	CHECK_STR(ui::address("/ui/x", { { "q", "あ&b" }, { "sort", "" } }), "/ui/x?q=%E3%81%82%26b");
	CHECK_STR(ui::address("/ui/x", {}), "/ui/x");
	CHECK_STR(ui::with_query("/ui/x?a=1&b=%E3%81%82&a=2", "a", "3 4"), "/ui/x?b=%E3%81%82&a=3+4");
	CHECK_STR(ui::with_query("/ui/x", "a", "1"), "/ui/x?a=1");
	CHECK_STR(ui::ui_address_in("http://localhost:5180/ui/a?b=1#c", "localhost:5180"), "/ui/a?b=1");
	CHECK_STR(ui::ui_address_in("http://evil.test/ui/a", "localhost:5180"), "");
	CHECK_STR(ui::ui_address_in("http://localhost:5180/api/a", "localhost:5180"), "");
	CHECK_STR(ui::ui_address_in("", ""), "");
	CHECK_STR(ui::without_query("/ui/x?q=a&open=3", "open"), "/ui/x?q=a");
	CHECK_STR(ui::without_query("/ui/x?open=3", "open"), "/ui/x");
	CHECK_STR(ui::without_query("/ui/x", "open"), "/ui/x");
}

TEST(ui_links, "画面: 外の URL は http と https だけをリンクと画像にする") {
	CHECK_STR(ui::outside_link("https://a.test/?a=1&b=\"2\"", "<外>").str(), "<a href=\"https://a.test/?a=1&amp;b=&quot;2&quot;\" target=\"_blank\" rel=\"noopener noreferrer\">&lt;外&gt;</a>");
	CHECK_STR(ui::outside_link("HTTP://a.test/あ い", "x").str(), "<a href=\"HTTP://a.test/あ%20い\" target=\"_blank\" rel=\"noopener noreferrer\">x</a>");
	for (const char* bad : { "javascript:alert(1)", " https://a.test/", "data:text/html,x", "//a.test/", "/ui/x", "", "https:a", "http\n://a" }) {
		CHECK_STR(ui::outside_link(bad, "x").str(), "<span>x</span>");
		CHECK(ui::outside_image(bad, "x").empty());
	}
	CHECK(!ui::web_link("https://a.test/\x01"));
}

TEST(ui_format, "画面: 時刻はこの PC の時間帯、数は JS と同じ書き方") {
	const Json at("2026-01-02 03:04:05");
	CHECK_STR(ui::date_time(at), ui::date_time(Json("2026-01-02T03:04:05.000Z")));
	CHECK_STR(ui::date_time(Json()), "—");
	CHECK_STR(ui::date_time(Json("昨日")), "昨日");
	CHECK_STR(ui::plain(Json(3)), "3");
	CHECK_STR(ui::plain(Json(2.5)), "2.5");
	CHECK_STR(ui::plain(Json()), "");
	CHECK_STR(ui::grouped(1234567.4), "1,234,567");
	CHECK_STR(ui::grouped(-1000), "-1,000");
	CHECK_STR(ui::grouped(-0.2), "0");
	CHECK_STR(ui::grouped(999), "999");
	CHECK_STR(ui::fixed(std::numeric_limits<double>::infinity(), 1), "—");
	CHECK_STR(ui::fixed(3.25, 1), "3.3");		//toFixed と同じ。半分は大きいほうへ
	CHECK_STR(ui::minutes(59.4), "59分");
	CHECK_STR(ui::minutes(60), "1時間");
	CHECK_STR(ui::minutes(95), "1時間35分");
	CHECK_STR(ui::elapsed(1234), "1.2s");
	CHECK_STR(ui::elapsed(123400), "2m 3s");
	CHECK_STR(ui::calendar_day("2026-01-02"), "2026/1/2 (金)");
	CHECK_STR(ui::calendar_day("2026-02-30"), "2026-02-30");
	CHECK_STR(ui::shifted_day("2026-03-01", -1), "2026-02-28");
}

TEST(ui_markdown, "画面: Markdown は前の画面と同じ。HTML は文字のまま") {
	const auto check = [](std::string_view text, const std::string& expected) { CHECK_STR(ui::markdown(text).str(), expected); };
	check("# 題 ##\n本文 **太字** と *斜体* と `a<b` \n続き\n\n## #\n####### 七",
		"<h1 class=\"md-h1\">題</h1><p class=\"md-p\">本文 <b>太字</b> と <i>斜体</i> と <code>a&lt;b</code>  続き</p><h2 class=\"md-h2\">#</h2><p class=\"md-p\">####### 七</p>");
	check("- 一\n* 二 [外](https://a.test/?a=1&b=2) [危](javascript:alert(1))\n\n1. 番\n 12. 号\n- \n---\n- - -",
		"<ul class=\"md-ul\"><li>一</li><li>二 <a href=\"https://a.test/?a=1&amp;b=2\" target=\"_blank\" rel=\"noopener noreferrer\">外</a> [危](javascript:alert(1))</li></ul>"
		"<ol class=\"md-ol\"><li>番</li><li>号</li></ol><ul class=\"md-ul\"><li></li></ul><hr class=\"md-hr\"><hr class=\"md-hr\">");
	check("|名|数|\n|:-|-:|\n|a\\||1|\n|b|\n\n|x|\n|-|",
		"<table class=\"md-table\"><thead><tr><th class=\"md-left\">名</th><th class=\"md-right\">数</th></tr></thead><tbody><tr><td class=\"md-left\">a\\</td><td class=\"md-right\"></td></tr></tbody></table>"
		"<p class=\"md-p\">|b|</p><p class=\"md-p\">|x| |-|</p>");
	check("```js\n\nconst a = '<b>';\n```\n> 引用\n>続き\n```a b\n",
		"<pre class=\"md-code\"><code>\nconst a = &#39;&lt;b&gt;&#39;;</code></pre><blockquote class=\"md-blockquote\">引用<br>続き</blockquote><p class=\"md-p\"><code></code>`a b</p>");
	check("<b>そのまま</b> <a *x* **閉じない `も [x](/y) [z](#q) [z", "<p class=\"md-p\">&lt;b&gt;そのまま&lt;/b&gt; &lt;a *x* **閉じない `も [x](/y) [z](#q) [z</p>");
	check("**a *b* c** ***d***　全角\r\n\r\n　 \r\n１", "<p class=\"md-p\"><b>a <i>b</i> c</b> <b>*d</b>*　全角</p><p class=\"md-p\">１</p>");
	//閉じの無い記号が続いても、手間が 2 乗にならない
	const std::string many(400'000, '[');
	CHECK(ui::markdown(many).str().size() > many.size());
	CHECK(ui::markdown("x" + std::string(400'000, '`') + "]").str().size() > many.size());
}

TEST(ui_api, "画面: API は同じプロセスの中で呼ぶ。だれからの要求かは引き継ぎ、本文は渡したものにする") {
	FakeApi fake;
	const auto api = fake.make();
	RequestContext from = posted("memo=x");
	from.headers.add("host", "localhost");
	const ui::Visit visit(*api, from);
	CHECK(visit.send("PATCH", "/api/things/a%2Fb?q=1", Json::object({ { "x", 1 } })).at("ok").as_bool());
	CHECK_STR(fake.received.at(0), "a/b 1 application/json localhost {\"x\":1}");
	CHECK_THROWS(visit.get("/api/refuses"));
	CHECK_STR(fake.failures.at(0), "GET /api/refuses 409");
	CHECK_THROWS(visit.get("/api/nothing"));
}

TEST(ui_screens, "画面: 断られたら理由の画面と同じ状態コード。確かめの欄があれば、先に聞いて何もしない") {
	FakeApi fake;
	int runs = 0;
	ui::Screens screens(fake.make());
	screens.act("/ui/dig/run", [&](ui::Visit& visit) {
		++runs;
		(void)visit.get("/api/refuses");
		return visit.go("/ui/dig");
	});
	screens.act("/ui/dig/ok", [&](ui::Visit& visit) { return visit.back("/ui/dig", "できた 100%"); });
	const http::Routes routes = screens.take();

	RequestContext asked = posted("confirm=%E6%9C%AC%E5%BD%93%3F&id=%3Cb%3E");
	const Reply question = run(routes, asked, "/ui/dig/run");
	CHECK_EQ(question.status, 200);
	CHECK_EQ(runs, 0);
	CHECK(question.body.contains("<p>本当?</p>") && question.body.contains("name=\"id\" value=\"&lt;b&gt;\"") && !question.body.contains("name=\"confirm\""));

	RequestContext sent = posted("id=1");
	const Reply refused = run(routes, sent, "/ui/dig/run");
	CHECK_EQ(refused.status, 409);
	CHECK(refused.body.contains("id=\"failure\" class=\"failure\">だめ &lt;b&gt;</p>"));
	CHECK(sent.state.at(error_log::kAlreadyRecorded).as_bool());

	RequestContext done = posted("");
	done.headers.add("host", "localhost");
	done.headers.add("referer", "http://localhost/ui/dig/3?x=1");
	const Reply moved = run(routes, done, "/ui/dig/ok");
	CHECK_EQ(moved.status, 303);
	CHECK_STR(header(moved, "location"), "/ui/dig/3?x=1");
	CHECK(header(moved, "set-cookie").contains("HttpOnly") && !header(moved, "set-cookie").contains(' ' + std::string("100")));

	//確かめの画面を挟んでも、その前の画面へ戻る。よその番地は受けない
	asked.headers.add("host", "localhost");
	asked.headers.add("referer", "http://localhost/ui/dig/3?x=1");
	CHECK(run(routes, asked, "/ui/dig/ok").body.contains("name=\"opened_from\" value=\"/ui/dig/3?x=1\""));
	for (const auto& [kept, opened] : { std::pair("%2Fui%2Fdig%2F3%3Fx%3D1", "/ui/dig/3?x=1"), std::pair("%40evil.test%2Fui%2F", "/ui/dig"), std::pair("%2Fapi%2Fx", "/ui/dig") }) {
		RequestContext agreed = posted("opened_from=" + std::string(kept));
		agreed.headers.add("host", "localhost");
		agreed.headers.add("referer", "http://localhost/ui/dig/ok");
		CHECK_STR(header(run(routes, agreed, "/ui/dig/ok"), "location"), opened);
	}
}

TEST(ui_frame, "画面: 骨組みは、隠すと決めたタブと作業の数を映し、ひと言を 1 度だけ出す。スクリプトは自分のものだけ") {
	FakeApi fake;
	const auto api = fake.make();
	RequestContext ctx;
	ctx.headers.add("cookie", "a=b; " + ui::notice_cookie({ "保存 <b>; 済み" }).substr(0, ui::notice_cookie({ "保存 <b>; 済み" }).find(';')));
	const Reply page = ui::Visit(*api, ctx).show({ .tab = "database", .sub = "dict", .body = ui::empty_note("中身"), .scripts = { "dict.js" } });
	CHECK(page.body.contains("作業中 <b>2</b>") && !page.body.contains("data-tab=\"meals\"") && page.body.contains("data-tab=\"dig\""));
	CHECK(page.body.contains("<title>📖 辞書 — Memoria</title>") && page.body.contains("src=\"/ui/assets/dict.js\""));
	CHECK(page.body.contains("<p class=\"notice\">保存 &lt;b&gt;; 済み</p>"));
	CHECK(header(page, "set-cookie").contains("Max-Age=0"));
	CHECK(header(page, "content-security-policy").starts_with("default-src 'self'; script-src 'self'; style-src 'self';"));

	ctx.headers.add("x-memoria-refresh", "1");
	const Reply refreshed = ui::Visit(*api, ctx).show({ .tab = "database" });
	CHECK(!refreshed.body.contains("class=\"notice\"") && header(refreshed, "set-cookie").empty());
}

TEST(ui_parts, "画面: ページ送りと日付の並び") {
	const std::string more = ui::more_bar({ .list = "cards", .next = "/ui/x?offset=50", .shown = 50, .total = 63 }).str();
	CHECK(more.contains("id=\"cards-more\"") && more.contains("data-append=\"cards\">もっと表示 (残り 13 件)</a>"));
	CHECK(!ui::more_bar({ .list = "cards", .next = "/ui/x", .shown = 70, .total = 63 }).str().contains("<a"));
	const std::string days = ui::day_bar("/ui/diary", "2026-03-01").str();
	CHECK(days.contains("date=2026-02-28") && days.contains("date=2026-03-02"));
}

TEST(ui_chart, "画面: 折れ線は、値の無い日で切れる。0 だけ・1 点だけでも描ける") {
	const std::vector<std::string> labels = { "1/1", "1/2", "1/3" };
	const std::vector<ui::Line> lines = { { "保存", { 1.0, std::nullopt, 7.0 } } };
	const std::string drawn = ui::line_chart(labels, lines, "件").str();
	CHECK(drawn.contains("1/3 保存: 7件</title>"));
	CHECK(!drawn.contains('L'));
	CHECK(ui::line_chart(labels, std::vector<ui::Line>{ { "x", { 0.0, 0.0, 0.0 } } }).str().contains('L'));
	CHECK(!ui::line_chart(std::vector<std::string>{ "1" }, std::vector<ui::Line>{ { "x", { 5.0 } } }).str().contains("nan"));
	CHECK(ui::bar_list(std::vector<ui::Bar>{ { "<a>", 0, "0" } }).str().contains("max=\"1\" value=\"0\""));
}

TEST(ui_tabs, "画面: タブの id は重ならず、番地に使える形") {
	for (const ui::Tab& tab : ui::tabs()) {
		CHECK(ui::find_tab(tab.id) == &tab);
		CHECK_STR(ui::path_part(tab.id), std::string(tab.id));
	}
	CHECK(ui::find_tab("none") == nullptr);
	CHECK_STR(ui::home_of(*ui::find_tab(ui::kFirstTab)), "/ui/database/bookmarks");
}
