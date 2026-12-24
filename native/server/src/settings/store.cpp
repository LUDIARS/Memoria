// Domain: http-api
#include "settings/store.hpp"

#include <algorithm>
#include <iterator>
#include <limits>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::settings {

namespace {

constexpr std::string_view kDeleteWhenEmpty[] = {
	"multi_jwt", "multi_user_id", "multi_user_name", "multi_role", "multi_connected_at", "multi_url", "llm.openai.api_key", "github_token",
};

bool should_delete(const std::string& key, const std::optional<std::string>& value) {
	return !value || (value->empty() && std::find(std::begin(kDeleteWhenEmpty), std::end(kDeleteWhenEmpty), key) != std::end(kDeleteWhenEmpty));
}

}

std::optional<std::string> Values::find(std::string_view key) const {
	const auto found = values_.find(key);
	if (found == values_.end()) return std::nullopt;
	return found->second;
}

std::string Values::text(std::string_view key) const {
	return find(key).value_or("");
}

bool Values::flag(std::string_view key, bool fallback) const {
	const std::string value = portus::to_lower(text(key));
	if (value.empty()) return fallback;
	return value != "0" && value != "false" && value != "off" && value != "no";
}

double Values::number(std::string_view key, double fallback) const {
	const std::optional<std::string> value = find(key);
	return value ? portus::js_number(*value).value_or(std::numeric_limits<double>::quiet_NaN()) : fallback;
}

Values load(db::Database& db) {
	std::map<std::string, std::string, std::less<>> values;
	db.prepare("SELECT key, value FROM app_settings WHERE value IS NOT NULL").for_each([&](const auto& row) {
		values.insert_or_assign(row.column_text(0), row.column_text(1));
	});
	return Values(std::move(values));
}

void save(db::Database& db, const Patch& patch) {
	lapilli::sqlite::Transaction tx(db);
	auto remove = db.prepare("DELETE FROM app_settings WHERE key = ?");
	auto upsert = db.prepare("INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value");
	for (const auto& [key, value] : patch) {
		if (should_delete(key, value)) remove.bind_all(key).run();
		else upsert.bind_all(key, *value).run();
	}
	tx.commit();
}

}
