// Domain: plugin-framework
#include "extension_rules/rules.hpp"

#include <optional>
#include <string>
#include <utility>

#include "http/reply.hpp"
#include "http/request.hpp"

namespace memoria::server::extension_rules {

using portus::Json;

namespace {

constexpr const char* kSettingKey = "extension_rules_json";

constexpr const char* kDefaults = R"json({
	"chat_domains": [
		{ "host": "chatgpt.com", "source": "chatgpt", "enabled": true },
		{ "host": "chat.openai.com", "source": "chatgpt", "enabled": true },
		{ "host": "claude.ai", "source": "claude", "enabled": true },
		{ "host": "gemini.google.com", "source": "gemini", "enabled": true }
	],
	"impl_rules": [
		{ "label": "LUDIARS GitHub", "host_pattern": "github.com", "keywords": ["LUDIARS"], "enabled": true }
	],
	"shopping_domains": [
		{ "host": "amazon.co.jp", "label": "Amazon (JP)", "enabled": true },
		{ "host": "amazon.com", "label": "Amazon (US)", "enabled": true },
		{ "host": "rakuten.co.jp", "label": "楽天市場", "enabled": true }
	],
	"notion_domains": [
		{ "host": "notion.so", "enabled": true },
		{ "host": "www.notion.so", "enabled": true },
		{ "host": "notion.site", "enabled": true }
	],
	"furusato_domains": [
		{ "host": "satofull.jp", "label": "さとふる", "enabled": true },
		{ "host": "furunavi.jp", "label": "ふるなび", "enabled": true },
		{ "host": "furusato-tax.jp", "label": "ふるさとチョイス", "enabled": true },
		{ "host": "furusato.au.com", "label": "au PAY ふるさと納税", "enabled": true },
		{ "host": "furusato.ana.co.jp", "label": "ANAのふるさと納税", "enabled": true }
	]
})json";

bool has_host(const Json& item) {
	return item.at("host").is_string();
}

bool is_chat_domain(const Json& item) {
	const std::string& source = item.at("source").as_string();
	return has_host(item) && (source == "chatgpt" || source == "claude" || source == "gemini");
}

bool is_impl_rule(const Json& item) {
	return item.at("host_pattern").is_string() && item.at("keywords").is_array();
}

struct Group {
	const char* name;
	bool (*accepts)(const Json& item);
};

constexpr Group kGroups[] = {
	{ "chat_domains", is_chat_domain },
	{ "impl_rules", is_impl_rule },
	{ "shopping_domains", has_host },
	{ "notion_domains", has_host },
	{ "furusato_domains", has_host },
};

const Json& defaults() {
	static const Json value = Json::parse(kDefaults);
	return value;
}

}

Json load(db::Database& db) {
	const std::string stored = db.prepare("SELECT value FROM app_settings WHERE key = ?").bind_all(kSettingKey)
		.first([](const auto& row) { return row.column_text(0); }).value_or("");
	if (stored.empty()) {
		save(db, defaults());
		return defaults();
	}
	Json parsed;
	try {
		parsed = Json::parse(stored);
	} catch (const portus::JsonError&) {
		return defaults();	//壊れた値は直さずに、既定で動かす
	}
	Json out = Json::object();
	for (const Group& group : kGroups) {
		const Json& items = parsed.at(group.name);
		out.set(group.name, items.is_null() ? defaults().at(group.name) : items);
	}
	return out;
}

void save(db::Database& db, const Json& rules) {
	db.prepare("INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value")
		.bind_all(kSettingKey, rules.dump()).run();
}

Json merge(const Json& current, const Json& body) {
	Json out = Json::object();
	for (const Group& group : kGroups) {
		const Json& given = body.at(group.name);
		if (!given.is_array()) {
			out.set(group.name, current.at(group.name));
			continue;
		}
		Json kept = Json::array();
		for (const Json& item : given.items()) {
			if (group.accepts(item)) kept.push_back(item);
		}
		out.set(group.name, std::move(kept));
	}
	return out;
}

http::Routes routes(db::SharedDatabase& database) {
	return {
		portus::RouteDef("GET", "/api/extension/rules", [&database](portus::RequestContext&) { return http::json_reply(database.with(load)); }),
		portus::RouteDef("PUT", "/api/extension/rules", [&database](portus::RequestContext& ctx) {
			const Json body = http::read_json_object(ctx);
			return http::json_reply(database.with([&](db::Database& db) {
				Json next = merge(load(db), body);
				save(db, next);
				return next;
			}));
		}),
	};
}

}
