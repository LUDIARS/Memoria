// Domain: release-watch
#include "release_watch/config_check.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "http/request.hpp"
#include "input_check/checker.hpp"
#include "js/regexp.hpp"
#include "release_watch/release.hpp"

namespace memoria::server::release_watch {

using portus::Json;
using input_check::Checker;
using input_check::child;
using input_check::Path;

namespace {

constexpr std::size_t kMaxSources = 40;
constexpr std::size_t kMaxNameChars = 80;
constexpr std::size_t kMaxPatternChars = 200;
constexpr std::initializer_list<const char*> kKinds = { "github_releases", "github_tags", "rss", "html" };

bool is_regular_expression(const std::string& text) {
	try {
		(void)js::RegExp(text);
		return true;
	} catch (const std::invalid_argument&) {
		return false;
	}
}

Json notes_url(Checker& checker, const Json* value, const Path& path) {
	if (!value || checker.is_neither_string_nor_null(value, path) || value->is_null()) return {};
	return checker.web_url(value, path);
}

Json include_pattern(Checker& checker, const Json* value, const Path& path) {
	if (!value || checker.is_neither_string_nor_null(value, path) || value->is_null()) return {};
	if (input_check::character_count(value->as_string()) > kMaxPatternChars) checker.add_too_big("string", kMaxPatternChars, "characters", path);
	if (!is_regular_expression(value->as_string())) checker.add_custom(path, "invalid regular expression");
	return *value;
}

Json source(Checker& checker, const Json& written, const Path& path) {
	if (!written.is_object()) {
		checker.add_wrong_type("object", &written, path);
		return {};
	}
	const int fatal_before = checker.fatal_count();
	const auto at = [&](const char* key) { return child(path, key); };
	Json out = Json::object();
	out.set("id", checker.name(written.find("id"), at("id"), kMaxNameChars, true));
	out.set("name", checker.name(written.find("name"), at("name"), kMaxNameChars, false));
	out.set("kind", checker.choice(written.find("kind"), at("kind"), kKinds));
	out.set("url", checker.web_url(written.find("url"), at("url")));
	out.set("notesUrlTemplate", notes_url(checker, written.find("notesUrlTemplate"), at("notesUrlTemplate")));
	out.set("includePattern", include_pattern(checker, written.find("includePattern"), at("includePattern")));
	out.set("enabled", checker.boolean(written.find("enabled"), at("enabled")));
	const bool is_github = out.at("kind").as_string().starts_with("github_");
	if (checker.fatal_count() == fatal_before && is_github && !parse_github_repo(out.at("url").as_string())) {
		checker.add_custom(at("url"), "https://github.com/<owner>/<repo> required");
	}
	return out;
}

Json sources(Checker& checker, const Json* value, const Path& path) {
	if (!value || !value->is_array()) {
		checker.add_wrong_type("array", value, path);
		return {};
	}
	Json out = Json::array();
	for (std::size_t i = 0; i < value->items().size(); ++i) out.push_back(source(checker, value->items()[i], child(path, i)));
	if (value->items().size() > kMaxSources) checker.add_too_big("array", kMaxSources, "items", path);
	return out;
}

void check_unique_ids(Checker& checker, const Json& sources) {
	std::set<std::string> ids;
	for (std::size_t i = 0; i < sources.items().size(); ++i) {
		if (!ids.insert(sources.items()[i].at("id").as_string()).second) checker.add_custom({ "sources", i, "id" }, "duplicate source id");
	}
}

Json check(Checker& checker, const Json& written) {
	if (!written.is_object()) {
		checker.add_wrong_type("object", &written, {});
		return {};
	}
	Json out = Json::object();
	const Json* const version = written.find("defaultsVersion");
	out.set("defaultsVersion", version ? checker.integer(version, { "defaultsVersion" }, 0, kDefaultsVersion) : Json(0));
	out.set("enabled", checker.boolean(written.find("enabled"), { "enabled" }));
	out.set("refreshHour", checker.integer(written.find("refreshHour"), { "refreshHour" }, 0, 23));
	out.set("versionsPerSource", checker.integer(written.find("versionsPerSource"), { "versionsPerSource" }, 1, static_cast<double>(kMaxVersionsPerSource)));
	out.set("sources", sources(checker, written.find("sources"), { "sources" }));
	if (checker.fatal_count() == 0) check_unique_ids(checker, out.at("sources"));
	return out;
}

//形の違うものを見つけたら is_valid を false にしながら、決まった項目だけを写す
class DigestReader {
public:
	explicit DigestReader(const Json& stored) : digest_(read(stored)) {}

	std::optional<Json> take() { return is_valid_ ? std::optional(std::move(digest_)) : std::nullopt; }

private:
	void require(bool condition) { is_valid_ = is_valid_ && condition; }

	Json text(const Json& value, std::size_t min_characters, std::size_t max_characters) {
		const std::size_t length = input_check::character_count(value.as_string());
		require(value.is_string() && length >= min_characters && length <= max_characters);
		return value;
	}
	Json text_or_null(const Json& owner, const char* key, std::size_t max_characters) {
		const Json* const value = owner.find(key);
		require(value != nullptr);
		return value && !value->is_null() ? text(*value, 0, max_characters) : Json();
	}
	Json web_url(const Json& value) {
		Checker checker;
		Json url = checker.web_url(&value, {});
		require(checker.take_issues().items().empty());
		return url;
	}
	Json entry(const Json& stored) {
		return Json::object({
			{ "version", text(stored.at("version"), 1, 120) }, { "url", web_url(stored.at("url")) }, { "publishedAt", text_or_null(stored, "publishedAt", SIZE_MAX) },
			{ "summaryJa", text(stored.at("summaryJa"), 0, 4'000) }, { "summarizedAt", text(stored.at("summarizedAt"), 0, SIZE_MAX) },
		});
	}
	Json each(const Json& stored, std::size_t max_count, Json (DigestReader::*read_one)(const Json&)) {
		require(stored.is_array() && stored.items().size() <= max_count);
		Json out = Json::array();
		for (const Json& one : stored.items()) out.push_back((this->*read_one)(one));
		return out;
	}
	Json source(const Json& stored) {
		const Json& kind = stored.at("sourceKind");
		require(kind.is_string() && std::ranges::any_of(kKinds, [&](const char* known) { return kind.as_string() == known; }));
		return Json::object({
			{ "sourceId", text(stored.at("sourceId"), 1, kMaxNameChars) }, { "sourceName", text(stored.at("sourceName"), 1, kMaxNameChars) }, { "sourceKind", kind },
			{ "url", web_url(stored.at("url")) }, { "entries", each(stored.at("entries"), kMaxVersionsPerSource, &DigestReader::entry) },
			{ "fetchedAt", text(stored.at("fetchedAt"), 0, SIZE_MAX) }, { "error", text_or_null(stored, "error", 400) },
		});
	}
	Json read(const Json& stored) {
		Json date = text_or_null(stored, "date", SIZE_MAX);
		require(date.is_null() || http::looks_like_date(date.as_string()));
		return Json::object({ { "date", std::move(date) }, { "generatedAt", text(stored.at("generatedAt"), 0, SIZE_MAX) }, { "sources", each(stored.at("sources"), kMaxSources, &DigestReader::source) } });
	}

	bool is_valid_ = true;
	Json digest_;
};

}

CheckedConfig check_config(const Json& written) {
	Checker checker;
	Json config = check(checker, written);
	return { std::move(config), checker.take_issues() };
}

std::optional<Json> check_digest(const Json& stored) {
	return DigestReader(stored).take();
}

}
