#include "error_log/store.hpp"

#include <cstddef>

namespace memoria::server::error_log {

namespace {

constexpr std::size_t kMaxPathUnits = 500;		//UTF-16 の単位 (JS の slice と同じ数え方)
constexpr std::size_t kTokenLength = 40;
constexpr std::size_t kMaxMethodLength = 12;

bool is_token_char(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

//先頭から kMaxPathUnits 単位まで。文字の途中では切らない (サロゲートの片割れを作らない)
std::string_view cut_path(std::string_view path) {
	std::size_t units = 0;
	std::size_t i = 0;
	while (i < path.size()) {
		const auto lead = static_cast<unsigned char>(path[i]);
		const std::size_t bytes = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
		units += bytes == 4 ? 2 : 1;
		if (units > kMaxPathUnits) return path.substr(0, i);
		i += bytes;
	}
	return path;
}

}

std::string safe_path(std::string_view path) {
	path = cut_path(path.substr(0, path.find_first_of("?#")));
	std::string out;
	std::size_t i = 0;
	while (i < path.size()) {
		std::size_t end = i;
		while (end < path.size() && is_token_char(path[end])) ++end;
		if (end == i) {
			out += path[i++];
			continue;
		}
		if (end - i >= kTokenLength) out += ":id";
		else out += path.substr(i, end - i);
		i = end;
	}
	return out;
}

void Store::record(std::string_view method, std::string_view path, int status, const std::string& occurred_at) {
	database_.with([&](db::Database& db) {
		lapilli::sqlite::Transaction tx(db);
		db.prepare("INSERT INTO app_http_errors (occurred_at,method,path,status) VALUES (?,?,?,?)")
			.bind_all(occurred_at, method.substr(0, kMaxMethodLength), safe_path(path), status).run();
		db.prepare("DELETE FROM app_http_errors WHERE id NOT IN (SELECT id FROM app_http_errors ORDER BY id DESC LIMIT 500)").run();
		tx.commit();
	});
}

std::vector<Entry> Store::list() {
	return database_.with([](db::Database& db) {
		std::vector<Entry> out;
		db.prepare("SELECT id,occurred_at,method,path,status FROM app_http_errors ORDER BY id DESC LIMIT 200").for_each([&](const auto& row) {
			out.push_back({ row.column_int64(0), row.column_text(1), row.column_text(2), row.column_text(3), row.column_int64(4) });
		});
		return out;
	});
}

}
