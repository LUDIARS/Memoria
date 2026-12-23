//memoria-server: Memoria の本体 (server/index.ts) の C++ 版。
//いまは DB の用意だけができる: memoria-server migrate --data <data ディレクトリ>
#include <cstdio>
#include <exception>
#include <string_view>

#include <memoria/shared/path_text.hpp>

#include "db/open.hpp"

namespace {

int usage() {
	std::fputs("usage: memoria-server migrate --data <dir>\n", stderr);
	return 2;
}

int migrate(std::string_view data_dir) {
	namespace db = memoria::server::db;
	db::Database database = db::open_database(memoria::shared::path_from_utf8(data_dir));
	db::ensure_all_schemas(database);
	std::puts("[migrate] schema is up to date");
	return 0;
}

}

int main(int argc, char** argv) {
	try {
		if (argc == 4 && std::string_view(argv[1]) == "migrate" && std::string_view(argv[2]) == "--data") return migrate(argv[3]);
		return usage();
	} catch (const std::exception& error) {
		std::fprintf(stderr, "[memoria-server] %s\n", error.what());
		return 1;
	}
}
