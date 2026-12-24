// Domain: web-frontend
#include "ui/source_settings/source_config.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <portus/http.hpp>
#include <portus/id.hpp>

namespace memoria::server::ui::source_settings {

using portus::Json;

namespace {

constexpr int kFirstFailure = 400;
constexpr int kNotFound = 404;

std::string source_name(const Json& config, const Json& path) {
	const auto& steps = path.items();
	if (steps.size() < 2 || steps[0].as_string() != "sources" || !steps[1].is_number()) return "";
	const auto index = static_cast<std::size_t>(steps[1].as_number());
	const auto& sources = config.at("sources").items();
	const std::string name = index < sources.size() ? sources[index].at("name").as_string() : "";
	return "「" + (name.empty() ? "(名前なし)" : name) + "」: ";
}

std::string issue_text(const ConfigApi& api, const Json& config, const Json& issue) {
	const Json& path = issue.at("path");
	const std::string field = path.items().empty() ? "" : path.items().back().as_string();
	const auto found = std::ranges::find(api.words, std::string_view(field), &IssueWord::field);
	return source_name(config, path) + (found == api.words.end() ? field + " が正しくありません" : std::string(found->text));
}

}

Json opened_source(const Json& config, std::string_view id, const Json& blank) {
	if (id == kNewSource) return blank;
	const auto& sources = config.at("sources").items();
	const auto found = std::ranges::find_if(sources, [&](const Json& source) { return source.at("id").as_string() == id; });
	return found == sources.end() ? Json() : *found;
}

std::string id_to_save(const std::string& id) {
	return id == kNewSource ? "source-" + portus::uuidv4() : id;
}

Json with_source(Json config, const Json& source) {
	Json sources = Json::array();
	bool is_placed = false;
	for (const Json& one : config.at("sources").items()) {
		const bool is_same = one.at("id") == source.at("id");
		sources.push_back(is_same ? source : one);
		is_placed = is_placed || is_same;
	}
	if (!is_placed) sources.push_back(source);
	config.set("sources", std::move(sources));
	return config;
}

Json without_source(Json config, std::string_view id) {
	Json kept = Json::array();
	for (const Json& one : config.at("sources").items()) {
		if (one.at("id").as_string() != id) kept.push_back(one);
	}
	if (kept.items().size() == config.at("sources").items().size()) throw Refused(kNotFound, "もう設定にありません");
	config.set("sources", std::move(kept));
	return config;
}

void save_config(const Visit& visit, const ConfigApi& api, const Json& config) {
	const portus::Reply reply = visit.call("PUT", api.address, config);
	if (reply.status < kFirstFailure) return;
	Json issues;
	try {
		issues = Json::parse(reply.body).at("issues");
	} catch (const portus::JsonError&) {
		//下で API の文をそのまま使う
	}
	if (issues.items().empty()) (void)accepted_json(reply);
	else throw Refused(reply.status, issue_text(api, config, issues.items().front()));
}

}
