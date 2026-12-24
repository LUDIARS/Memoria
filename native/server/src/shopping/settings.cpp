// Domain: shopping-search
#include "shopping/settings.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "shopping/config_check.hpp"

namespace memoria::server::shopping {

using portus::Json;

namespace {

constexpr const char* kConfigKey = "shopping.config";
constexpr const char* kDigestKey = "shopping.latest_digest";

Json source(const char* id, const char* name, const char* kind, const char* page_url, Json search_url, bool is_enabled) {
	return Json::object({
		{ "id", id }, { "name", name }, { "kind", kind }, { "pageUrl", page_url }, { "searchUrlTemplate", std::move(search_url) },
		{ "shippingMode", "page" }, { "flatShippingYen", nullptr }, { "enabled", is_enabled },
	});
}

struct DefaultSource {
	int since;			//この版から入れた。0 は、消した人に入れ直さない
	Json source;
};

std::vector<DefaultSource> default_sources() {
	return {
		{ 0, source("amazon-jp", "Amazon.co.jp タイムセール", "sale", "https://www.amazon.co.jp/deals", "https://www.amazon.co.jp/s?k={query}", true) },
		{ 0, source("rakuten-super-deal", "楽天市場 スーパーDEAL", "sale", "https://event.rakuten.co.jp/superdeal/campaign/superdealdays/", "https://search.rakuten.co.jp/search/mall/{query}/", true) },
		{ 1, source("yahoo-shopping", "Yahoo!ショッピング セール・クーポン", "sale", "https://shopping.yahoo.co.jp/promotion/coupon/everydayitems/", "https://shopping.yahoo.co.jp/search/{query}/0/", true) },
		{ 2, source("aeon-netsuper", "イオンネットスーパー（利用店舗URLを設定）", "online", "https://shop.aeon.com/netsuper/store/area", nullptr, false) },
		{ 2, source("maruetsu-online-delivery", "マルエツネットスーパー（公開見学店・要確認）", "online", "https://od.ignica.com/maruetsu", "https://od.ignica.com/search?keyword={query}", false) },
	};
}

Json default_config() {
	Json sources = Json::array();
	for (DefaultSource& entry : default_sources()) sources.push_back(std::move(entry.source));
	return Json::object({ { "defaultsVersion", kDefaultsVersion }, { "enabled", true }, { "refreshHour", 7 }, { "maxItemsPerSource", 6 }, { "sources", std::move(sources) } });
}

Json with_new_defaults(Json config) {
	const double version = config.at("defaultsVersion").as_number();
	if (version >= kDefaultsVersion) return config;
	Json sources = config.at("sources");
	for (const DefaultSource& entry : default_sources()) {
		const auto has_same_id = [&](const Json& one) { return one.at("id") == entry.source.at("id"); };
		if (entry.since <= version || sources.items().size() >= kMaxSources || std::ranges::any_of(sources.items(), has_same_id)) continue;
		sources.push_back(entry.source);
	}
	config.set("defaultsVersion", kDefaultsVersion);
	config.set("sources", std::move(sources));
	return config;
}

std::optional<Json> read(db::Database& db, const char* key) {
	const Json row = db::select_one(db, "SELECT value FROM app_settings WHERE key = ?", { key });
	if (!row.at("value").is_string()) return std::nullopt;
	try {
		return Json::parse(row.at("value").as_string());
	} catch (const portus::JsonError&) {
		throw std::runtime_error(std::string(key) + " is not valid JSON");
	}
}

void write(db::Database& db, const char* key, const Json& value) {
	db::execute(db, "INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", { key, value.dump() });
}

}

Json load_config(db::Database& db) {
	const std::optional<Json> stored = read(db, kConfigKey);
	if (!stored) return default_config();
	CheckedConfig checked = check_config(*stored);
	if (!checked.issues.items().empty()) throw std::runtime_error("shopping.config is invalid: " + checked.issues.dump());
	return with_new_defaults(std::move(checked.config));
}

Json save_config(db::Database& db, const Json& config) {
	Json current = with_new_defaults(config);
	write(db, kConfigKey, current);
	return current;
}

std::vector<Source> enabled_sources(const Json& config) {
	std::vector<Source> out;
	for (const Json& one : config.at("sources").items()) {
		if (!one.at("enabled").as_bool()) continue;
		const Json& flat = one.at("flatShippingYen");
		out.push_back({
			one.at("id").as_string(), one.at("name").as_string(), one.at("kind").as_string(), one.at("pageUrl").as_string(), js::string_only(one.at("searchUrlTemplate")),
			one.at("shippingMode").as_string(), flat.is_number() ? std::optional(flat.as_number()) : std::nullopt,
		});
	}
	return out;
}

Json load_digest(db::Database& db) {
	std::optional<Json> stored = read(db, kDigestKey);
	if (!stored) return {};
	if (!stored->at("date").is_string() || !stored->at("items").is_array() || !stored->at("failures").is_array()) throw std::runtime_error("shopping.latest_digest is invalid");
	return std::move(*stored);
}

void save_digest(db::Database& db, const Json& digest) {
	write(db, kDigestKey, digest);
}

}
