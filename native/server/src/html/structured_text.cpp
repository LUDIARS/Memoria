// Domain: native-foundation
//改行と段落を残した文字 (node-html-parser の structuredText)
#include <algorithm>
#include <string_view>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "html/document.hpp"
#include "html/entities.hpp"
#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

constexpr std::string_view kBlockNames[] = {
	"h1", "h2", "h3", "h4", "h5", "h6", "header", "hgroup", "details", "dialog", "dd", "div", "dt", "fieldset", "figcaption", "figure", "footer", "form", "table", "td", "tr",
	"address", "article", "aside", "blockquote", "br", "hr", "li", "main", "nav", "ol", "p", "pre", "section", "ul",
};

//全部が小文字か、全部が大文字の名前だけ
bool is_block(std::string_view name) {
	const std::string lower = portus::to_lower(name);
	if (std::ranges::find(kBlockNames, lower) == std::ranges::end(kBlockNames)) return false;
	return lower == name || std::ranges::none_of(name, [](char c) { return c >= 'a' && c <= 'z'; });
}

//空白と &nbsp; だけか
bool is_blank(std::string_view raw) {
	constexpr std::string_view kSpaceEntity = "&nbsp;";
	for (std::size_t at = 0; at < raw.size();) {
		const std::size_t bytes = raw.substr(at).starts_with(kSpaceEntity) ? kSpaceEntity.size() : js::whitespace_at(raw, at);
		if (bytes == 0) return false;
		at += bytes;
	}
	return true;
}

//前後の空白を除く。改行でない空白に接していた側には、空白を 1 つ残す
std::string trimmed_to_one_space(const std::string& text) {
	const std::string_view inside = portus::ecma_trim(text);
	if (inside.empty()) return text;		//実体参照で書いた空白だけのとき
	const auto start = static_cast<std::size_t>(inside.data() - text.data());
	const std::size_t end = start + inside.size();
	const auto is_line_break = [&](std::size_t at) { return text[at] == '\n' || text[at] == '\r'; };
	const bool has_space_before = start > 0 && !is_line_break(start - 1);
	const bool has_space_after = end < text.size() && !is_line_break(end);
	return (has_space_before ? " " : "") + std::string(inside) + (has_space_after ? " " : "");
}

//2 つ以上続く空白を 1 つにする
std::string without_wide_spaces(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		std::size_t end = at;
		std::size_t count = 0;
		while (const std::size_t space = js::whitespace_at(text, end)) {
			end += space;
			++count;
		}
		if (count == 0) end = at + js::char_at(text, at).bytes;
		if (count >= 2) out += ' ';
		else out.append(text.substr(at, end - at));
		at = end;
	}
	return out;
}

//段落ごとの文字
class Paragraphs {
public:
	void begin() {
		if (paragraphs_.back().empty()) return;		//空のままの段落は、覚えている空白ごと使い回す
		paragraphs_.emplace_back();
		has_space_ = false;
	}
	void add_space() { has_space_ = true; }
	void add(const std::string& text) {
		paragraphs_.back() += (has_space_ ? " " : "") + text;
		has_space_ = false;
	}
	[[nodiscard]] std::string joined() const {
		std::string out;
		for (const std::string& one : paragraphs_) out += (&one == &paragraphs_.front() ? "" : "\n") + without_wide_spaces(one);
		return out;
	}

private:
	std::vector<std::string> paragraphs_ = { "" };
	bool has_space_ = false;		//次の文字の前に、空白が要る
};

}

std::string Document::structured_text(NodeId element, const std::function<bool(NodeId)>& is_skipped) const {
	struct Step {
		NodeId id;
		bool is_leaving;
	};
	Paragraphs paragraphs;
	std::vector<Step> pending = { { element, false } };
	std::vector<NodeId> children;
	while (!pending.empty()) {
		const Step step = pending.back();
		pending.pop_back();
		const Node& node = nodes_[step.id];
		if (!node.is_element) {
			const std::string_view raw = view(node.content);
			if (is_blank(raw)) paragraphs.add_space();
			else paragraphs.add(trimmed_to_one_space(decode_entities(raw)));
			continue;
		}
		if (step.is_leaving) {
			paragraphs.begin();
			continue;
		}
		if (step.id != element && is_skipped(step.id)) continue;
		if (is_block(view(node.name))) {
			paragraphs.begin();
			pending.push_back({ step.id, true });
		}
		children.clear();
		for (NodeId child = node.first_child; child != kNone; child = nodes_[child].next_sibling) children.push_back(child);
		for (auto child = children.rbegin(); child != children.rend(); ++child) pending.push_back({ *child, false });
	}
	const std::string text = paragraphs.joined();
	return std::string(portus::ecma_trim(text));
}

}
