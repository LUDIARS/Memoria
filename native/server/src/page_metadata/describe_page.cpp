// Domain: feed-ingestion
#include "page_metadata/describe_page.hpp"

#include <chrono>
#include <exception>
#include <stdexcept>

#include "html/page_parts.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"
#include "llm/reply_json.hpp"
#include "net/browser_page.hpp"

namespace memoria::server::page_metadata {

using portus::Json;

namespace {

constexpr std::chrono::seconds kFetchTimeout{ 20 };
constexpr int kReplyTimeoutMs = 60'000;
constexpr std::size_t kMaxTitle = 300;
constexpr std::size_t kMaxMeta = 500;
constexpr std::size_t kMaxBodySample = 2000;
constexpr std::size_t kMaxSummary = 400;
constexpr std::size_t kMaxKind = 40;
constexpr int kNotFound = 404;
constexpr int kFirstServerError = 500;

std::string shown(const std::string& text) {
	return text.empty() ? "(none)" : text;
}

std::string prompt_for(const std::string& url, const Patch& page, const std::string& headers, const std::string& body_sample) {
	return "あなたは Web ページのメタ情報をもとに、「このページは何か」を 1〜2 文の日本語で説明する係です。\n"
		"JSON 1 オブジェクトのみで出力してください。前置き不要、コードフェンス禁止。\n"
		"\n"
		"スキーマ:\n"
		"{\n"
		"  \"summary\": \"1〜2 文の説明 (40〜120 文字)\",\n"
		"  \"kind\": \"短いカテゴリ (例: 記事, ドキュメント, 検索結果, ダッシュボード, リポジトリ, SNS投稿, 動画, 商品ページ, etc.)\"\n"
		"}\n"
		"\n"
		"URL: " + url + "\n"
		"Title: " + shown(*page.title) + "\n"
		"Meta Description: " + shown(*page.meta_description) + "\n"
		"OG Title: " + shown(*page.og_title) + "\n"
		"OG Description: " + shown(*page.og_description) + "\n"
		"OG Type: " + shown(*page.og_type) + "\n"
		"HTTP Headers (selected): " + headers + "\n"
		"\n"
		"Body sample:\n" + body_sample;
}

std::string meta(const html::Document& page, const html::MetaKey& key) {
	return js::slice_units(js::collapse_whitespace(html::meta_content(page, key)), kMaxMeta);
}

std::string description(const html::Document& page) {
	//name の値は大文字と小文字を区別するので、よくある 2 通りを見る
	std::string found = html::meta_content(page, { "name", "description" });
	if (found.empty()) found = html::meta_content(page, { "name", "Description" });
	return js::slice_units(js::collapse_whitespace(found), kMaxMeta);
}

void ask_what_it_is(const std::string& prompt, llm::Runner& llm, Patch& patch) {
	const std::string reply = llm.run({ .task = llm::Task::page_summary, .prompt = prompt, .tools = {}, .timeout_ms = kReplyTimeoutMs });
	Json answer;
	try {
		answer = llm::parse_json(llm::json_part(reply));
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string("json parse: ") + error.what());
	}
	patch.summary = js::slice_units(js::trimmed(answer.at("summary")), kMaxSummary);
	patch.kind = js::slice_units(js::trimmed(answer.at("kind")), kMaxKind);
}

Description gone(std::string reason) {
	Description out;
	out.is_gone = true;
	out.patch.error = std::move(reason);
	return out;
}

Description describe(const std::string& url, const net::BrowserPage& page, llm::Runner& llm) {
	if (page.status == kNotFound || page.status >= kFirstServerError) return gone("HTTP " + std::to_string(page.status));
	Description out;
	Patch& patch = out.patch;
	patch.http_status = page.status;
	patch.status = "error";
	if (!page.is_ok()) {
		//ほかの 4xx は、開くたびに取りに行かないように印を残す
		patch.error = "HTTP " + std::to_string(page.status);
		return out;
	}
	patch.content_type = page.content_type;
	if (!page.is_html) {
		patch.title = "";
		patch.summary = "HTML 以外のレスポンス (" + page.content_type + ")";
		patch.kind = "asset";
		patch.status = "done";
		return out;
	}
	const html::Document document = html::Document::parse(page.html);
	patch.title = js::slice_units(html::title_text(document), kMaxTitle);
	patch.meta_description = description(document);
	patch.og_title = meta(document, { "property", "og:title" });
	patch.og_description = meta(document, { "property", "og:description" });
	patch.og_image = meta(document, { "property", "og:image" });
	patch.og_type = meta(document, { "property", "og:type" });
	const std::string headers = "content-type: " + page.content_type + " | server: " + page.header("server") + " | x-frame-options: " + page.header("x-frame-options");
	const std::string body_sample = js::slice_units(js::collapse_whitespace(html::visible_text(document)), kMaxBodySample);
	try {
		ask_what_it_is(prompt_for(url, patch, headers, body_sample), llm, patch);
		patch.status = "done";
	} catch (const std::exception& error) {
		patch.error = std::string("claude: ") + error.what();
	}
	return out;
}

}

Description describe_page(const std::string& url, llm::Runner& llm, const net::CancelFlag& cancel, const net::PublicNetwork& network) {
	std::optional<net::BrowserPage> page;
	try {
		page = net::fetch_browser_page(url, kFetchTimeout, cancel, network);
	} catch (const std::exception& error) {
		return gone(std::string("fetch: ") + error.what());
	}
	return describe(url, *page, llm);
}

}
