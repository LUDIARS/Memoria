#include "static_ui/routes.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/http_static.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"

namespace memoria::server::static_ui {

namespace {

constexpr std::size_t kMaxFileBytes = 32 * 1024 * 1024;
constexpr const char* kIndex = "index.html";

//public/ の直下だけを配る。public/src (TypeScript の元) や試験のファイルは、画面が読まないので出さない
std::vector<portus::StaticFile> list_files(const std::filesystem::path& public_dir) {
	std::vector<portus::StaticFile> files;
	std::error_code error;
	for (const auto& entry : std::filesystem::directory_iterator(public_dir, error)) {
		if (!entry.is_regular_file(error)) continue;
		const std::string name = shared::utf8_from_path(entry.path().filename());
		if (!portus::starts_with(name, ".") && portus::static_content_type(name)) files.push_back({ name, {} });
	}
	std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
	return files;
}

//古い app.js を掴まれて新しい機能が出ない事故を防ぐ
void set_ui_cache(portus::Reply& reply, const std::string& path) {
	const bool is_page_part = path == "/" || portus::ends_with(path, ".html") || portus::ends_with(path, ".js") || portus::ends_with(path, ".css");
	if (is_page_part) http::set_header(reply, "cache-control", "no-cache, must-revalidate");
}

}

http::Routes routes(const std::filesystem::path& public_dir) {
	portus::StaticFilesOptions options;
	options.root = public_dir;
	options.files = list_files(public_dir);
	options.max_file_bytes = kMaxFileBytes;
	options.index_at_root = std::any_of(options.files.begin(), options.files.end(), [](const auto& file) { return file.path == kIndex; });

	http::Routes table;
	if (!options.files.empty()) table = portus::static_file_routes(options);
	for (const char* method : { "GET", "POST", "PUT", "PATCH", "DELETE", "OPTIONS" }) {
		table.emplace_back(method, "/{path:*}", [](portus::RequestContext&) { return http::not_found_reply(); });
	}
	for (portus::RouteDef& route : table) {
		route.handler = [inner = std::move(route.handler)](portus::RequestContext& ctx) {
			portus::Reply reply = inner(ctx);
			set_ui_cache(reply, ctx.path);
			return reply;
		};
	}
	return table;
}

}
