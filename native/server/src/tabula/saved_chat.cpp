// Domain: tabula-integration
//LLM のサービスの、保存した会話のページ (server/parsers/chat.ts)
#include <functional>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "html/document.hpp"
#include "js/utf8.hpp"
#include "net/web_url.hpp"
#include "tabula/saved_page.hpp"

namespace memoria::server::tabula {

using html::Document;
using portus::Json;
using NodeId = Document::NodeId;

namespace {

std::string attribute_or_empty(const Document& page, NodeId element, std::string_view name) {
	return page.attribute(element, name).value_or("");
}

//行の終わりの空白を除き、続く空白とタブを 1 つにする
std::string message_text(const Document& page, NodeId element) {
	const std::string text = page.text(element);
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		std::size_t end = at;		//続く空白の終わり
		std::size_t after_break = at;		//その中の、最後の改行の次
		while (const std::size_t space = js::whitespace_at(text, end)) {
			end += space;
			if (text[end - 1] == '\n') after_break = end;
		}
		if (end == at) {
			const std::size_t bytes = js::char_at(text, at).bytes;
			out.append(text, at, bytes);
			at += bytes;
			continue;
		}
		if (after_break > at) out += '\n';
		for (; after_break < end; ++after_break) {
			const bool is_blank = text[after_break] == ' ' || text[after_break] == '\t';
			if (!is_blank) out += text[after_break];
			else if (!out.ends_with(' ')) out += ' ';
		}
		at = end;
	}
	return std::string(portus::ecma_trim(out));
}

struct Speaker {
	std::function<bool(NodeId)> matches;
	std::function<std::string(NodeId)> role;
};

Json messages_by(const Document& page, const Speaker& speaker) {
	Json out = Json::array();
	for (const NodeId element : page.find_all(speaker.matches)) {
		const std::string text = message_text(page, element);
		if (!text.empty()) out.push_back(Json::object({ { "role", speaker.role(element) }, { "text", text } }));
	}
	return out;
}

const char* user_if(bool is_user) {
	return is_user ? "user" : "assistant";
}

bool mentions_user(const std::string& text) {
	return portus::to_lower(text).contains("user");
}

Json chatgpt_messages(const Document& page) {
	constexpr const char* kRole = "data-message-author-role";
	return messages_by(page, {
		[&](NodeId element) { return page.attribute(element, kRole) && page.attribute(element, "data-message-id"); },
		[&](NodeId element) {
			const std::string role = attribute_or_empty(page, element, kRole);
			return role == "assistant" || role == "system" ? role : std::string("user");
		},
	});
}

Json claude_messages(const Document& page) {
	const auto test_id = [&](NodeId element) { return attribute_or_empty(page, element, "data-testid"); };
	const Speaker by_test_id{
		[&](NodeId element) { return test_id(element) == "user-message" || test_id(element) == "message-content"; },
		[&](NodeId element) { return user_if(test_id(element) == "user-message"); },
	};
	if (page.find_element(by_test_id.matches) != Document::kNone) return messages_by(page, by_test_id);
	return messages_by(page, {
		[&](NodeId element) { return page.has_class(element, "font-claude-message") || page.has_class(element, "font-user-message"); },
		[&](NodeId element) { return user_if(mentions_user(attribute_or_empty(page, element, "class"))); },
	});
}

Json gemini_messages(const Document& page) {
	const Json by_name = messages_by(page, {
		[&](NodeId element) { return page.is_named(element, "user-query") || page.is_named(element, "model-response"); },
		[&](NodeId element) { return user_if(page.is_named(element, "user-query")); },
	});
	if (!by_name.items().empty()) return by_name;
	const auto test_id = [&](NodeId element) { return attribute_or_empty(page, element, "data-test-id"); };
	return messages_by(page, {
		[&](NodeId element) {
			const std::string id = test_id(element);
			return id.contains("response") || id.contains("user") || page.has_class(element, "conversation-turn");
		},
		[&](NodeId element) { return user_if(mentions_user(test_id(element)) || mentions_user(attribute_or_empty(page, element, "class"))); },
	});
}

}

std::optional<std::string> chat_source_of(std::string_view url) {
	const std::string host = net::host_name_of(url);
	if (host.ends_with("chatgpt.com") || host.ends_with("chat.openai.com")) return "chatgpt";
	if (host.ends_with("claude.ai")) return "claude";
	if (host.ends_with("gemini.google.com")) return "gemini";
	return std::nullopt;
}

SavedPage read_chat_page(std::string_view html, std::string_view source) {
	const Document page = Document::parse(html);
	SavedPage out;
	const NodeId title = page.find_element([&](NodeId element) { return page.is_named(element, "title"); });
	if (title != Document::kNone) out.title = portus::ecma_trim(page.text(title));
	if (source == "chatgpt") out.parts = chatgpt_messages(page);
	else if (source == "claude") out.parts = claude_messages(page);
	else if (source == "gemini") out.parts = gemini_messages(page);
	return out;
}

}
