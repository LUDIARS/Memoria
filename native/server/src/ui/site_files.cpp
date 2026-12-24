// Domain: web-frontend
#include "ui/site_files.hpp"

#include <cstddef>
#include <string>
#include <system_error>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/http_static.hpp>
#include <portus/util.hpp>

namespace memoria::server::ui {

namespace {

constexpr std::size_t kMaxFileBytes = 4 * 1024 * 1024;

bool is_program(const std::string& name) {
	return portus::ends_with(name, ".js") || portus::ends_with(name, ".css");
}

//root の folder ("ui/assets/" か、root そのものなら空) のファイルを、root からの番地で配る
http::Routes serve_folder(const std::filesystem::path& root, const std::string& folder) {
	portus::StaticFilesOptions options;
	options.root = root;
	options.max_file_bytes = kMaxFileBytes;
	std::error_code error;
	for (const auto& entry : std::filesystem::directory_iterator(root / shared::path_from_utf8(folder), error)) {
		const std::string file = shared::utf8_from_path(entry.path().filename());
		if (!entry.is_regular_file(error) || portus::starts_with(file, ".") || !portus::static_content_type(file)) continue;
		const std::string name = folder + file;
		//古い画面の部品や Service Worker を掴ませない
		options.files.push_back({ name, is_program(name) ? portus::HeaderList{ { "cache-control", "no-cache, must-revalidate" } } : portus::HeaderList{} });
	}
	return options.files.empty() ? http::Routes{} : portus::static_file_routes(options);
}

}

http::Routes file_routes(const std::filesystem::path& files_dir, const portus::Logger& log) {
	http::Routes table = serve_folder(files_dir, "ui/assets/");
	if (table.empty()) log.warn("the UI files are missing next to the program (ui/assets/). The pages under /ui/ will have no styles");
	http::Routes site = serve_folder(files_dir / "ui" / "site", "");
	if (site.empty()) log.warn("the UI files are missing next to the program (ui/site/). Notifications and the home screen icon will not work");
	http::append(table, std::move(site));
	return table;
}

}
