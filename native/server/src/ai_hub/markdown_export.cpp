// Domain: ai-hub
#include "ai_hub/markdown_export.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include <portus/text.hpp>

#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr std::size_t kMaxNameUnits = 60;

std::string yaml_string(std::string_view text) {
	std::string out = "\"";
	for (const char one : text) {
		if (one == '\\' || one == '"') out += '\\';
		out += one;
	}
	return out + "\"";
}

//頭の "2026-01-02"。無ければ空
std::string date_part(const Json& time) {
	constexpr std::size_t kDateLength = 10;
	const std::string_view date = portus::ecma_trim(time.as_string()).substr(0, kDateLength);
	return http::looks_like_date(date) ? std::string(date) : "";
}

//題名をファイルの名前に使える形にする。日本語はそのまま残す
std::string file_stem(std::string text) {
	constexpr std::string_view kForbidden = "\\/:*?\"<>|";
	constexpr char kDelete = 0x7F;
	for (char& one : text) {
		const bool is_control = (static_cast<unsigned char>(one) < 0x20) || one == kDelete;
		if (is_control || kForbidden.contains(one)) one = ' ';
	}
	std::string out;
	for (const char one : js::collapse_whitespace(text)) {
		const char written = one == ' ' ? '-' : one;
		if (written != '-' || !out.ends_with('-')) out += written;
	}
	if (out.starts_with('-')) out.erase(0, 1);
	if (out.ends_with('-')) out.pop_back();
	out = js::slice_units(out, kMaxNameUnits);
	while (out.ends_with('-')) out.pop_back();
	return out;
}

std::string source_line(const Json& source) {
	std::string out;
	for (const char* const key : { "repo", "kind", "ref" }) {
		const std::string part = js::trimmed(js::property(source, key));
		if (!part.empty()) out += (out.empty() ? "" : " · ") + part;
	}
	return "- " + (out.empty() ? "source" : out);
}

//3 つ以上続く改行を 2 つにする
std::string without_wide_gaps(std::string_view text) {
	std::string out;
	for (const char one : text) {
		if (one != '\n' || !out.ends_with("\n\n")) out += one;
	}
	return out;
}

}

MarkdownFile markdown_file(const Json& article) {
	const std::string& written_title = article.at("title").as_string();
	const std::string title = written_title.empty() ? "無題" : written_title;
	const std::string id = js::to_string(article.at("id"));
	const std::string work_date = date_part(article.at("for_date"));
	const std::string date = work_date.empty() ? date_part(article.at("created_at")) : work_date;
	const std::string& origin = article.at("origin").as_string();

	std::string text = "---\ntitle: " + yaml_string(title) + "\n";
	if (!date.empty()) text += "date: " + date + "\n";
	if (!origin.empty()) text += "origin: " + yaml_string(origin) + "\n";
	if (!article.at("tags").items().empty()) text += "tags:\n";
	for (const Json& tag : article.at("tags").items()) text += "  - " + yaml_string(tag.at("value").as_string()) + "\n";
	text += "source: " + yaml_string("Memoria AI記事 #" + id) + "\n---\n\n# " + title + "\n\n" + std::string(portus::ecma_trim(article.at("body_md").as_string()));
	if (!article.at("source_refs").items().empty()) text += "\n\n---\n\n## 出所\n";
	for (const Json& source : article.at("source_refs").items()) text += "\n" + source_line(source);

	const std::string stem = file_stem(written_title);
	return {
		(date.empty() ? "" : date + "-") + (stem.empty() ? "ai-article-" + id : stem) + ".md",
		std::string(portus::ecma_trim(without_wide_gaps(text))) + "\n",
	};
}

}
