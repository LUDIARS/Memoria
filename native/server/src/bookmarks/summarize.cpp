// Domain: memo-and-diary
#include "bookmarks/summarize.hpp"

#include <stdexcept>

#include <portus/text.hpp>

#include "html/page_parts.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/reply_json.hpp"

namespace memoria::server::bookmarks {

using portus::Json;

namespace {

constexpr std::size_t kMaxPageText = 30'000;
constexpr std::size_t kMaxCategories = 5;
constexpr std::size_t kMaxShownReply = 300;
constexpr std::size_t kMaxLineBreaks = 2;

std::string prompt_for(const SummarySource& page) {
	return "あなたはブックマークの要約担当です。\n"
		"次の Web ページの内容を読み、以下を JSON 1 オブジェクトのみで出力してください。前後の説明文・コードフェンスは禁止です。\n"
		"\n"
		"スキーマ:\n"
		"{\n"
		"  \"summary\": \"日本語で 200〜400 文字の要約\",\n"
		"  \"categories\": [\"3〜5 個の短いカテゴリ名 (日本語、各 2〜10 文字)\"]\n"
		"}\n"
		"\n"
		"TITLE: " + page.title + "\n"
		"URL: " + page.url + "\n"
		"\n"
		"CONTENT:\n" + js::slice_units(page.text, kMaxPageText);
}

Json parse_reply(const std::string& reply) {
	try {
		return llm::parse_json(llm::json_part(reply));
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string("Failed to parse Claude output as JSON: ") + error.what()
			+ "\nRaw (first 300): " + js::slice_units(reply, kMaxShownReply));
	}
}

}

std::string page_text(std::string_view html) {
	const std::string text = html::visible_text(html::Document::parse(html, html::Document::ScriptText::drop));
	std::string out;
	std::size_t line_breaks = 0;
	bool after_space = false;
	for (const char c : text) {
		const bool is_space = c == ' ' || c == '\t';
		line_breaks = c == '\n' ? line_breaks + 1 : 0;
		if (line_breaks <= kMaxLineBreaks && !(is_space && after_space)) out += is_space ? ' ' : c;
		after_space = is_space;
	}
	return std::string(portus::ecma_trim(out));
}

Summary summarize(llm::Runner& llm, const SummarySource& page, const runtime::StopFlag& stop) {
	const Json reply = parse_reply(llm.run({ .task = llm::Task::summarize, .prompt = prompt_for(page), .tools = {}, .stop = stop }));
	Summary summary;
	summary.text = js::trimmed(reply.at("summary"));
	for (const Json& item : reply.at("categories").items()) {
		std::string category(portus::ecma_trim(js::to_string(item)));
		if (!category.empty() && summary.categories.size() < kMaxCategories) summary.categories.push_back(std::move(category));
	}
	if (summary.text.empty()) throw std::runtime_error("Claude output had empty summary");
	if (summary.categories.empty()) throw std::runtime_error("Claude output had no categories");
	return summary;
}

}
