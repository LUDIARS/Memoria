// Domain: memo-and-diary
#include "diary/github_access.hpp"

#include <lapilli/sqlite.hpp>

#include "db/json_row.hpp"
#include "github/watched_repos.hpp"

namespace memoria::server::diary {

namespace {

constexpr const char* kToken = "github_token";
constexpr const char* kUser = "github_user";

std::string saved_or(db::Database& db, const char* key, const std::optional<std::string>& fallback) {
	const std::string saved = db::select_one(db, "SELECT value FROM diary_settings WHERE key = ?", { key }).at("value").as_string();
	return saved.empty() ? fallback.value_or("") : saved;
}

void save(db::Database& db, const char* key, const std::optional<std::string>& value) {
	if (!value) return;
	if (value->empty()) {
		db::execute(db, "DELETE FROM diary_settings WHERE key = ?", { key });
		return;
	}
	db::execute(db, "INSERT INTO diary_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", { key, *value });
}

}

GithubAccess github_access(db::Database& db, const EnvLookup& env) {
	return { .token = saved_or(db, kToken, env("MEMORIA_GH_TOKEN")), .user = saved_or(db, kUser, env("MEMORIA_GH_USER")), .repos = github::watched_repos(db) };
}

void save_github_access(db::Database& db, const std::optional<std::string>& token, const std::optional<std::string>& user) {
	lapilli::sqlite::Transaction transaction(db);
	save(db, kToken, token);
	save(db, kUser, user);
	transaction.commit();
}

}
