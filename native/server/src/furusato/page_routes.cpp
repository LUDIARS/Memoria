#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <memoria/shared/file_text.hpp>

#include "furusato/routes.hpp"
#include "http/reply.hpp"

namespace memoria::server::furusato {

namespace {

constexpr std::size_t kMaxFileBytes = 4 * 1024 * 1024;

//置き換えても効くよう、要求のたびに読む
std::string read_ui(const std::filesystem::path& path) {
	std::optional<std::string> text = shared::read_file(path, kMaxFileBytes);
	if (!text) throw std::runtime_error("ふるさと納税の画面のファイルがありません (server/plugins/memoria-plugin)");
	return std::move(*text);
}

portus::Reply show_page(const std::filesystem::path& ui_dir) {
	constexpr std::string_view kBaseMark = "__BASE_PATH__";
	std::string html = read_ui(ui_dir / "index.html");
	for (std::size_t at = html.find(kBaseMark); at != std::string::npos; at = html.find(kBaseMark, at)) html.replace(at, kBaseMark.size(), kBasePath);
	portus::Reply reply = http::text_reply(std::move(html));
	http::set_header(reply, "content-type", "text/html; charset=UTF-8");
	return reply;
}

portus::Reply show_script(const std::filesystem::path& ui_dir) {
	portus::Reply reply = http::text_reply(read_ui(ui_dir / "app.js"));
	http::set_header(reply, "content-type", "text/javascript; charset=utf-8");
	return reply;
}

}

http::Routes page_routes(const GiftAppDeps& deps) {
	const auto page = [ui_dir = deps.ui_dir](portus::RequestContext&) { return show_page(ui_dir); };
	return {
		portus::RouteDef("GET", "", page), portus::RouteDef("GET", "/", page),
		portus::RouteDef("GET", "/app.js", [ui_dir = deps.ui_dir](portus::RequestContext&) { return show_script(ui_dir); }),
	};
}

}
