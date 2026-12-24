// Domain: persistence
#include "db/open.hpp"

#include <memoria/shared/path_text.hpp>

namespace memoria::server::db {

Database open_database(const std::filesystem::path& data_dir) {
	std::filesystem::create_directories(data_dir);
	lapilli::sqlite::OpenOptions options;
	options.create = true;
	options.wal = true;
	return Database::open(shared::utf8_from_path(data_dir / kDatabaseFile), options);
}

}
