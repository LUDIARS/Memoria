// Domain: release-watch
#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include <portus/text.hpp>

#include "html/document.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/fenced_reply.hpp"
#include "net/web_url.hpp"
#include "release_watch/fetch_releases.hpp"
#include "release_watch/text.hpp"

namespace memoria::server::release_watch {

using html::Document;
using portus::Json;

namespace {

constexpr std::size_t kMaxPageUnits = 40'000;
constexpr std::size_t kMinPageUnits = 200;		//これより少なければ、中身を JavaScript で描くページとみなす

//画面に出る文字。空白は 1 つに詰める
std::string page_text(std::string_view html) {
	static constexpr std::array<std::string_view, 9> kSkipped = { "script", "style", "noscript", "svg", "iframe", "link", "meta", "nav", "footer" };
	const Document page = Document::parse(html, Document::ScriptText::drop);
	const std::string text = page.text_without(Document::kRoot, [&](Document::NodeId id) {
		return std::ranges::any_of(kSkipped, [&](std::string_view name) { return page.is_named(id, name); });
	});
	const auto is_blank = [](char c) { return c == ' ' || c == '\t'; };
	std::string out;
	for (std::size_t i = 0; i < text.size(); ++i) {
		if (!is_blank(text[i])) out += text[i];
		else if (i == 0 || !is_blank(text[i - 1])) out += ' ';
	}
	return close_up_lines(out);
}

std::string extract_prompt(const Source& source, const std::string& text, std::size_t limit) {
	return "次のテキストは「" + source.name + "」の公式更新履歴ページ (" + source.url + ") の本文です。\n"
		"新しい順に最大 " + std::to_string(limit) + " 件のバージョンを抜き出し、 JSON 配列だけを出力してください。\n"
		"各要素: {\"version\": \"バージョン名\", \"url\": \"そのバージョンの URL (不明なら null)\", \"publishedAt\": \"YYYY-MM-DD または null\", \"body\": \"そのバージョンの変更点を原文のまま 1500 文字以内\"}\n"
		"バージョンが見つからなければ [] を返してください。 説明文やコードフェンスは不要です。\n"
		"\n---\n" + js::slice_units(text, kMaxPageUnits);
}

std::string trimmed_text(const Json& value) {
	return std::string(portus::ecma_trim(value.as_string()));
}

//LLM の書いた番地。ページから見た場所でもよい。http(s) でなければページそのもの
std::string address_of(const Json& written, const Source& source) {
	const std::optional<net::WebUrl> page = net::parse_web_url(source.url);
	if (!written.is_string() || !page) return source.url;
	const std::optional<net::WebUrl> url = net::resolve_web_url(written.as_string(), *page);
	return url && net::is_http(*url) ? url->href() : source.url;
}

}

std::vector<Release> fetch_page_releases(const FetchDeps& deps, const Source& source, std::size_t limit) {
	net::PublicFetchOptions options;
	options.cancel = deps.stop;
	const std::string text = page_text(net::fetch_public_text(source.url, options, deps.network).text);
	if (portus::utf16_length(text) < kMinPageUnits) {
		throw std::runtime_error("ページ本文が取得できません (JavaScript 描画ページの可能性)。 RSS か GitHub の URL に変えてください");
	}
	const std::string reply = deps.llm.run({ .task = llm::Task::release_extract, .prompt = extract_prompt(source, text, limit), .tools = {}, .stop = deps.stop });
	const Json found = llm::array_in_reply(reply);
	const VersionFilter filter(source);
	std::vector<Release> out;
	for (const Json& item : found.items()) {
		const std::string version = trimmed_text(item.at("version"));
		if (version.empty() || !filter.accepts(version)) continue;
		const std::string published = trimmed_text(item.at("publishedAt"));
		out.push_back({ version, address_of(item.at("url"), source), published.empty() ? std::nullopt : std::optional(published), item.at("body").as_string() });
		if (out.size() == limit) break;
	}
	return out;
}

}
