// Domain: web-frontend
//画面の入り口: / と前の画面の番地の案内、/ の直下のファイル
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/http.hpp>
#include <portus/log.hpp>
#include <portus/util.hpp>

#include "test.hpp"
#include "ui/api.hpp"
#include "ui/entry_screens.hpp"
#include "ui/screens.hpp"
#include "ui/site_files.hpp"
#include "unknown_addresses.hpp"

using namespace memoria::server;
using portus::Reply;
using portus::RequestContext;

namespace {

std::string header(const Reply& reply, std::string_view name) {
	for (const auto& [key, value] : reply.headers) {
		if (portus::to_lower(key) == name) return value;
	}
	return "";
}

std::optional<Reply> get(const http::Routes& routes, const std::string& target) {
	const portus::Router router(routes);
	RequestContext ctx;
	ctx.method = "GET";
	ctx.target = target;
	const std::size_t question = target.find('?');
	ctx.path = target.substr(0, question);
	if (question != std::string::npos) {
		ctx.raw_query = target.substr(question + 1);
		ctx.query = portus::parse_query_string(ctx.raw_query);
	}
	const auto found = router.match("GET", ctx.path);
	if (!found) return std::nullopt;
	ctx.params = found->params;
	return found->def->handler(ctx);
}

http::Routes entry_routes() {
	ui::Screens screens(std::make_shared<const ui::Api>(http::Routes{}, [](const std::string&, std::string_view, int, const portus::Logger&) {}));
	ui::add_entry_screens(screens);
	return screens.take();
}

void write(const std::filesystem::path& path, std::string_view text) {
	std::filesystem::create_directories(path.parent_path());
	std::ofstream(path, std::ios::binary) << text;
}

}

TEST(ui_entry_old_addresses, "画面: / と前の画面の番地は、新しい画面へ移す。知らせの url は、その知らせの中身を開く") {
	const http::Routes routes = entry_routes();
	const std::vector<std::pair<std::string, std::string>> expected = {
		{ "/", "/ui/database/bookmarks" }, { "/index.html", "/ui/database/bookmarks" }, { "/ui", "/ui/database/bookmarks" }, { "/ui/", "/ui/database/bookmarks" },
		{ "/?tab=bookmarks", "/ui/database/bookmarks" }, { "/?tab=weather", "/ui/database/weather" }, { "/?tab=rss", "/ui/rss/discover" },
		{ "/?tab=dig&dig=12", "/ui/dig?open=12" }, { "/?tab=dig", "/ui/dig" }, { "/?tab=diary&date=2026-12-24", "/ui/diary?date=2026-12-24" },
		{ "/?tab=worklog", "/ui/worklog/errors" }, { "/?tab=tasks", "/ui/tasks" }, { "/?tab=settings", "/ui/settings/ai" },
		{ "/?tab=none", "/ui/database/bookmarks" }, { "/?tab=%2F%2Fevil.example", "/ui/database/bookmarks" }, { "/?tab=dig&dig=1%0D%0Ax%3A1", "/ui/dig?open=1%0D%0Ax%3A1" },
		{ "/ui/settings", "/ui/settings/ai" },
	};
	for (const auto& [asked, opened] : expected) {
		const std::optional<Reply> reply = get(routes, asked);
		CHECK(reply.has_value());
		CHECK_EQ(reply->status, 303);
		CHECK_STR(header(*reply, "location"), opened);
		CHECK_STR(header(*reply, "set-cookie"), "");
	}
}

TEST(ui_entry_share, "画面: スマホの共有の結果は、ひと言を添えて最初の画面へ") {
	const std::optional<Reply> saved = get(entry_routes(), "/?share=ok&u=https%3A%2F%2Fa.test%2F");
	CHECK_STR(header(*saved, "location"), "/ui/database/bookmarks");
	CHECK(header(*saved, "set-cookie").contains(portus::percent_encode_component("https://a.test/")));
	CHECK(!header(*get(entry_routes(), "/?share=invalid"), "set-cookie").empty());
}

TEST(ui_site_files, "画面のファイル: ui/assets/ は /ui/assets/ に、ui/site/ は / の直下に。ほかは出さない") {
	const testing::TempPath folder;
	const std::filesystem::path program = folder.str();
	write(program / "ui/assets/base.css", "a{}");
	write(program / "ui/site/sw.js", "self");
	write(program / "ui/site/manifest.webmanifest", "{}");
	write(program / "ui/site/.hidden.js", "no");
	write(program / "secret.json", "{}");
	http::Routes routes = ui::file_routes(program, portus::Logger());
	CHECK_STR(get(routes, "/ui/assets/base.css")->body, "a{}");
	CHECK_STR(header(*get(routes, "/sw.js"), "cache-control"), "no-cache, must-revalidate");
	CHECK_STR(header(*get(routes, "/manifest.webmanifest"), "cache-control"), "");
	for (const char* const hidden : { "/secret.json", "/ui/site/sw.js", "/.hidden.js", "/base.css" }) CHECK(!get(routes, hidden).has_value());

	http::append(routes, unknown_address_routes());
	CHECK_EQ(get(routes, "/style.css")->status, 404);
}
