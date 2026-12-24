// Domain: hub-ai-article-sharing
#include "outbound_check/project_mentions.hpp"

#include <algorithm>
#include <utility>

#include <portus/json.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/pattern_case.hpp"

namespace memoria::server::outbound_check {

using portus::Json;

namespace {

constexpr const char* kSourceField = "source_refs";

//正規表現の . に当たらない文字
bool has_line_break(std::string_view text) {
	return text.find_first_of("\n\r") != std::string_view::npos || text.contains("\u2028") || text.contains("\u2029");
}

//URL のクエリと # の後ろを落とす
std::string_view without_query(std::string_view text) {
	for (std::size_t at = text.find_first_of("?#"); at != std::string_view::npos; at = text.find_first_of("?#", at + 1)) {
		if (!has_line_break(text.substr(at))) return text.substr(0, at);
	}
	return text;
}

bool is_text_or_missing(const Json* value) {
	return !value || value->is_null() || value->is_string();
}

bool is_source(const Json& one) {
	return one.is_object() && one.at("kind").is_string() && one.at("ref").is_string() && is_text_or_missing(one.find("repo"));
}

//出所の並び。形が違うものが 1 つでもあれば nullopt
std::optional<Json> read_sources(const std::string& source_refs) {
	try {
		Json sources = Json::parse(source_refs);
		if (sources.is_array() && std::ranges::all_of(sources.items(), is_source)) return sources;
	} catch (const portus::JsonError&) {
		//読めない出所は、形が違うものと同じに扱う
	}
	return std::nullopt;
}

}

std::string project_name_of(std::string_view repository) {
	constexpr std::string_view kGitSuffix = ".git";
	std::string_view path = without_query(repository);
	path = path.substr(0, path.find_last_not_of("/\\") + 1);
	std::string_view name = path.substr(path.find_last_of("/\\") + 1);
	if (name.size() >= kGitSuffix.size() && portus::to_lower(name.substr(name.size() - kGitSuffix.size())) == kGitSuffix) name.remove_suffix(kGitSuffix.size());
	return std::string(portus::ecma_trim(name));
}

void ProjectNames::collect(const std::string& source_refs) {
	const std::optional<Json> sources = read_sources(source_refs);
	if (!sources) return;
	for (const Json& source : sources->items()) {
		std::string name = project_name_of(source.at("repo").as_string());
		if (name.empty() || std::ranges::find(names_, name) != names_.end()) continue;
		folded_.push_back(ScanText(name).folded());
		names_.push_back(std::move(name));
	}
}

std::optional<std::size_t> ProjectNames::find_in(const ScanText& text) const {
	const std::u32string& all = text.folded();
	for (const std::u32string& name : folded_) {
		for (std::size_t at = all.find(name); at != std::u32string::npos; at = all.find(name, at + 1)) {
			if ((at == 0 || !js::is_letter_or_digit(text.at(at - 1))) && !js::is_letter_or_digit(text.at(at + name.size()))) return at;
		}
	}
	return std::nullopt;
}

std::vector<Finding> find_project_material(const Fields& fields, const std::optional<std::string>& source_refs, const ProjectNames& names) {
	std::vector<Finding> findings;
	for (const auto& [field, value] : fields) {
		const ScanText text(value);
		if (const std::optional<std::size_t> found = names.find_in(text)) findings.push_back({ std::string(field), rules::kProjectMention, text.units_before(*found) });
	}
	if (!source_refs) return findings;
	const std::optional<Json> sources = read_sources(*source_refs);
	if (!sources) findings.push_back({ kSourceField, rules::kUnreadableSource, 0 });
	else if (std::ranges::any_of(sources->items(), [](const Json& one) { return !project_name_of(one.at("repo").as_string()).empty(); })) {
		findings.push_back({ kSourceField, rules::kProjectSource, 0 });
	}
	return findings;
}

}
