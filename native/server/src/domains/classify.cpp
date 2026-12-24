// Domain: browsing-history
#include "domains/classify.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <stdexcept>

#include <portus/text.hpp>

#include "html/page_parts.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"
#include "llm/reply_json.hpp"
#include "net/browser_page.hpp"

namespace memoria::server::domains {

using portus::Json;

namespace {

constexpr std::chrono::seconds kFetchTimeout{ 15 };
constexpr int kReplyTimeoutMs = 60'000;
constexpr std::size_t kMaxTitle = 200;
constexpr std::size_t kMaxDescription = 400;
constexpr std::size_t kMaxBodySample = 2000;
constexpr std::size_t kMaxSiteName = 120;
constexpr std::size_t kMaxCanDo = 600;
constexpr std::size_t kMaxKind = 40;
constexpr std::string_view kTitleSeparators[] = { "|", "·", "–", "—", ":", "-" };

struct Home {
	std::string title;
	std::string description;
	std::string body_sample;
};

std::string prompt_for(const std::string& domain, const Home& home) {
	return "あなたは Web サイトを辞書化する係です。次の情報からこのドメインを JSON 1 オブジェクトのみで出力してください (前置き不要、コードフェンス禁止)。\n"
		"\n"
		"**4 つのフィールドはすべて必須**。情報が乏しくても推測で埋めること (空文字列・null・\"unknown\" 禁止)。\n"
		"\n"
		"スキーマ:\n"
		"{\n"
		"  \"site_name\": \"サービス名 / プロダクト名 (例: GitHub, Notion, Cloudflare Dashboard)。タイトルから判断できるならそれを使う。\",\n"
		"  \"description\": \"1〜2 文の概要 (50〜120 文字)\",\n"
		"  \"can_do\": \"このドメインで何ができるかを箇条書き 2〜4 個 (- で始める)。改行は \\n。実際の操作 (作成/閲覧/管理 等) を動詞で書く。\",\n"
		"  \"kind\": \"短いカテゴリ (例: ドキュメント, ブログ, SaaS, ニュース, ツール, 企業サイト, 個人サイト)\"\n"
		"}\n"
		"\n"
		"Domain: " + domain + "\n"
		"Title: " + home.title + "\n"
		"Meta Description: " + home.description + "\n"
		"\n"
		"Body sample:\n" + home.body_sample;
}

Home read_home(const std::string& html) {
	const html::Document page = html::Document::parse(html);
	std::string description = html::meta_content(page, { "name", "description" });
	if (description.empty()) description = html::meta_content(page, { "property", "og:description" });
	return {
		.title = js::slice_units(html::title_text(page), kMaxTitle),
		.description = js::slice_units(js::collapse_whitespace(description), kMaxDescription),
		.body_sample = js::slice_units(js::collapse_whitespace(html::visible_text(page)), kMaxBodySample),
	};
}

//LLM が site_name を書かなかったとき: 題名の、最初の区切りの前まで
std::string name_from_title(const std::string& title, const std::string& domain) {
	std::size_t end = title.size();
	for (const std::string_view separator : kTitleSeparators) end = std::min(end, title.find(separator));
	return js::slice_units(portus::ecma_trim(end == 0 ? domain : title.substr(0, end)), kMaxSiteName);
}

std::string text_or(std::string text, const std::string& fallback) {
	return text.empty() ? fallback : text;
}

Json parse_reply(const std::string& reply) {
	try {
		return llm::parse_json(llm::json_part(reply));
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string("json parse: ") + error.what());
	}
}

Patch classified(const std::string& domain, const Home& home, llm::Runner& llm) {
	const Json answer = parse_reply(llm.run({ .task = llm::Task::domain_classify, .prompt = prompt_for(domain, home), .tools = {}, .timeout_ms = kReplyTimeoutMs }));
	const auto field = [&](std::string_view key, std::size_t limit) { return js::slice_units(js::trimmed(answer.at(key)), limit); };
	Patch patch;
	patch.title = home.title;
	patch.site_name = text_or(field("site_name", kMaxSiteName), name_from_title(home.title, domain));
	patch.description = text_or(field("description", kMaxDescription), text_or(home.description, domain + " のサイト"));
	patch.can_do = text_or(field("can_do", kMaxCanDo), "- " + domain + " のコンテンツを閲覧する");
	patch.kind = text_or(field("kind", kMaxKind), "Webサイト");
	patch.status = "done";
	return patch;
}

Patch failed(std::string reason) {
	Patch patch;
	patch.status = "error";
	patch.error = std::move(reason);
	return patch;
}

}

Patch classify(const std::string& domain, llm::Runner& llm, const net::CancelFlag& cancel, const net::PublicNetwork& network) {
	std::optional<net::BrowserPage> page;
	try {
		page = net::fetch_browser_page("https://" + domain + "/", kFetchTimeout, cancel, network);
	} catch (const std::exception& error) {
		return failed(std::string("fetch: ") + error.what());
	}
	if (!page->is_ok()) return failed("HTTP " + std::to_string(page->status));
	if (!page->is_html) return failed("non-html (" + page->content_type + ")");
	const Home home = read_home(page->html);
	try {
		return classified(domain, home, llm);
	} catch (const std::exception& error) {
		Patch patch = failed(std::string("claude: ") + error.what());
		patch.title = home.title;
		patch.description = home.description;
		return patch;
	}
}

}
