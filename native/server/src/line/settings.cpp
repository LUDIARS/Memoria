// Domain: line-integration
#include "line/settings.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include <portus/text.hpp>

#include "settings/store.hpp"

namespace memoria::server::line {

namespace {

constexpr const char* kTokenKey = "features.line.channel_access_token";
constexpr const char* kToKey = "features.line.to";
constexpr std::size_t kTargetIdLength = 33;

std::string trimmed(const std::string& text) {
	return std::string(portus::ecma_trim(text));
}

//U / C / R と、小文字の 16 進 32 桁
bool is_target_id(std::string_view id) {
	return id.size() == kTargetIdLength && (id.front() == 'U' || id.front() == 'C' || id.front() == 'R')
		&& std::ranges::all_of(id.substr(1), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

}

Settings load_settings(db::Database& db) {
	const settings::Values values = settings::load(db);
	return { trimmed(values.text(kTokenKey)), trimmed(values.text(kToKey)) };
}

portus::Json settings_view(const Settings& settings) {
	return portus::Json::object({ { "token_set", !settings.token.empty() }, { "to", settings.to } });
}

std::optional<std::string> save_settings(db::Database& db, const portus::Json& patch) {
	settings::Patch next;
	if (patch.at("clearToken").as_bool()) next[kTokenKey] = "";
	else if (std::string token = trimmed(patch.at("token").as_string()); !token.empty()) next[kTokenKey] = std::move(token);
	if (patch.at("to").is_string()) {
		std::string to = trimmed(patch.at("to").as_string());
		if (!to.empty() && !is_target_id(to)) return "送り先 ID は U / C / R で始まる 33 文字の ID を入れてください";
		next[kToKey] = std::move(to);
	}
	if (!next.empty()) settings::save(db, next);
	return std::nullopt;
}

}
