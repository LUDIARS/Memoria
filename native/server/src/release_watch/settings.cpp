// Domain: release-watch
#include "release_watch/settings.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "release_watch/config_check.hpp"

namespace memoria::server::release_watch {

using portus::Json;

namespace {

constexpr const char* kConfigKey = "release_watch.config";
constexpr const char* kDigestKey = "release_watch.latest_digest";

Json default_source(const char* id, const char* name, const char* kind, const char* url, Json notes_url, Json include_pattern) {
	return Json::object({
		{ "id", id }, { "name", name }, { "kind", kind }, { "url", url }, { "notesUrlTemplate", std::move(notes_url) }, { "includePattern", std::move(include_pattern) }, { "enabled", true },
	});
}

Json default_config() {
	return Json::object({
		{ "defaultsVersion", kDefaultsVersion }, { "enabled", true }, { "refreshHour", 6 }, { "versionsPerSource", 5 },
		{ "sources", Json::array({
			default_source("claude-code", "Claude Code", "github_releases", "https://github.com/anthropics/claude-code", nullptr, nullptr),
			default_source("codex-cli", "Codex CLI", "github_releases", "https://github.com/openai/codex", nullptr, R"(^rust-v\d+\.\d+\.\d+$)"),
			default_source("unity", "Unity (LTS)", "rss", "https://unity.com/releases/editor/lts-releases.xml", nullptr, nullptr),
			default_source("unreal-engine", "Unreal Engine", "html", "https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-release-notes", nullptr, nullptr),
			default_source("git", "Git", "github_tags", "https://github.com/git/git", "https://raw.githubusercontent.com/git/git/{tag}/Documentation/RelNotes/{version}.adoc", R"(^v\d+\.\d+\.\d+$)"),
		}) },
	});
}

std::optional<std::string> read(db::Database& db, const char* key) {
	return js::string_only(db::select_one(db, "SELECT value FROM app_settings WHERE key = ?", { key }).at("value"));
}

void write(db::Database& db, const char* key, const Json& value) {
	db::execute(db, "INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", { key, value.dump() });
}

}

Json load_config(db::Database& db) {
	const std::optional<std::string> stored = read(db, kConfigKey);
	if (!stored) return default_config();
	Json written;
	try {
		written = Json::parse(*stored);
	} catch (const portus::JsonError&) {
		throw std::runtime_error("release_watch.config is not valid JSON");
	}
	CheckedConfig checked = check_config(written);
	if (!checked.issues.items().empty()) throw std::runtime_error("release_watch.config is invalid: " + checked.issues.dump());
	return std::move(checked.config);
}

Json save_config(db::Database& db, const Json& config) {
	Json next = config;
	next.set("defaultsVersion", kDefaultsVersion);
	write(db, kConfigKey, next);
	return next;
}

Source read_source(const Json& written) {
	return {
		written.at("id").as_string(), written.at("name").as_string(), written.at("kind").as_string(), written.at("url").as_string(),
		js::string_only(written.at("notesUrlTemplate")), js::string_only(written.at("includePattern")),
	};
}

bool has_source(const Json& config, std::string_view id) {
	return std::ranges::any_of(config.at("sources").items(), [&](const Json& source) { return source.at("id").as_string() == id; });
}

Json load_digest(db::Database& db) {
	const std::optional<std::string> stored = read(db, kDigestKey);
	if (!stored) return {};
	try {
		return check_digest(Json::parse(*stored)).value_or(Json());
	} catch (const portus::JsonError&) {
		return {};
	}
}

void save_digest(db::Database& db, const Json& digest) {
	write(db, kDigestKey, digest);
}

}
