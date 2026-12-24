// Domain: native-foundation
//タグの並びから木を組む。閉じ忘れの直し方は node-html-parser の base_parse と parse に合わせる
#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "html/document.hpp"
#include "html/tag_scanner.hpp"
#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

//Node 版と同じく、全体を 1 つのタグで包んでから読む (書きかけのタグで終わる HTML の読み方が決まる)
constexpr std::string_view kFrameName = "documentfragmentcontainer";

struct Closing {
	std::string_view open;					//開いている要素
	std::vector<std::string_view> tags;		//これが来たら閉じる
};

const std::vector<Closing>& closed_by_opening() {
	static const std::vector<Closing> rules = {
		{ "li", { "li" } }, { "p", { "p", "div" } }, { "b", { "div" } }, { "td", { "td", "th" } }, { "th", { "td", "th" } },
		{ "h1", { "h1" } }, { "h2", { "h2" } }, { "h3", { "h3" } }, { "h4", { "h4" } }, { "h5", { "h5" } }, { "h6", { "h6" } },
	};
	return rules;
}

const std::vector<Closing>& closed_by_closing() {
	static const std::vector<Closing> rules = {
		{ "li", { "ul", "ol" } }, { "a", { "div" } }, { "b", { "div" } }, { "i", { "div" } }, { "p", { "div" } },
		{ "td", { "tr", "table" } }, { "th", { "tr", "table" } },
	};
	return rules;
}

constexpr std::string_view kVoidNames[] = {
	"area", "base", "br", "col", "embed", "hr", "img", "input", "link", "meta", "param", "source", "track", "wbr",
};
constexpr std::string_view kScriptNames[] = { "script", "noscript", "style" };
constexpr std::string_view kPreformatted = "pre";

char lower(char c) {
	return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool same_ignoring_case(std::string_view a, std::string_view b) {
	return std::ranges::equal(a, b, [](char x, char y) { return lower(x) == lower(y); });
}

//全部小文字か、全部大文字で書かれた名前だけを当てる (Node 版の表はその 2 つしか持たない)
bool same_single_case(std::string_view written, std::string_view name) {
	if (written == name) return true;
	return written.size() == name.size() && same_ignoring_case(written, name)
		&& std::ranges::none_of(written, [](char c) { return c >= 'a' && c <= 'z'; });
}

template <class Names>
bool contains_single_case(const Names& names, std::string_view written) {
	return std::ranges::any_of(names, [&](std::string_view name) { return same_single_case(written, name); });
}

bool closes(const std::vector<Closing>& rules, bool open_any_case, std::string_view open, std::string_view tag) {
	return std::ranges::any_of(rules, [&](const Closing& rule) {
		return (open_any_case ? same_ignoring_case(open, rule.open) : same_single_case(open, rule.open)) && contains_single_case(rule.tags, tag);
	});
}

bool has_visible_char(std::string_view text) {
	for (std::size_t at = 0; at < text.size();) {
		const std::size_t space = js::whitespace_at(text, at);
		if (space == 0) return true;
		at += space;
	}
	return false;
}

}

class TreeBuilder {
public:
	TreeBuilder(std::string_view html, Document::ScriptText script_text) : script_text_(script_text) {
		document_.source_.reserve(html.size() + kFrameName.size() * 2 + 5);
		document_.source_.append("<").append(kFrameName).append(">").append(html).append("</").append(kFrameName).append(">");
		source_ = document_.source_;
		content_end_ = source_.size() - kFrameName.size() - 2;		//Node 版と同じ数え方 ("</" と ">" の 3 文字ではなく 2 文字)
		document_.nodes_.push_back({ .is_element = true });
		open_ = { Document::kRoot };
	}

	Document build() {
		MarkupScanner scanner(source_);
		std::optional<std::size_t> text_start;
		while (const std::optional<Markup> markup = scanner.next()) {
			if (text_start && *text_start < markup->start) add_text(*text_start, markup->start);
			text_start = markup->end;
			if (markup->comment || markup->name == kFrameName) continue;
			bool ended = markup->closing || markup->self_closing || contains_single_case(kVoidNames, markup->name);
			if (!markup->closing) {
				open_element(*markup);
				const bool is_script = std::ranges::any_of(kScriptNames, [&](std::string_view name) { return same_ignoring_case(name, markup->name); });
				if (is_script || same_ignoring_case(kPreformatted, markup->name)) {
					const std::optional<std::size_t> after = take_plain_text(*markup, !is_script || script_text_ == Document::ScriptText::keep);
					//閉じるタグが無ければ、残りは全部この要素の中身
					scanner.seek(after.value_or(source_.size()));
					text_start = after;
					ended = ended || after.has_value();
				}
			}
			if (ended) close_element(markup->name);
		}
		dissolve_unclosed();
		link_parents();
		return std::move(document_);
	}

private:
	using NodeId = Document::NodeId;

	Document::Node& node(NodeId id) { return document_.nodes_[id]; }
	std::string_view open_name() { return document_.view(node(open_.back()).name); }
	Document::Range range_of(std::string_view part) const { return { static_cast<std::size_t>(part.data() - source_.data()), part.size() }; }

	NodeId append(Document::Node added) {
		const auto id = static_cast<NodeId>(document_.nodes_.size());
		document_.nodes_.push_back(added);
		Document::Node& parent = node(open_.back());
		if (parent.last_child == Document::kNone) parent.first_child = id;
		else node(parent.last_child).next_sibling = id;
		parent.last_child = id;
		return id;
	}

	void add_text(std::size_t start, std::size_t end) {
		append({ .content = { start, end - start } });
	}

	void open_element(const Markup& tag) {
		if (!tag.self_closing && closes(closed_by_opening(), false, open_name(), tag.name)) open_.pop_back();
		open_.push_back(append({ .is_element = true, .name = range_of(tag.name), .content = range_of(tag.attributes) }));
	}

	//閉じるタグまでを 1 つの文字列にする。閉じるタグが無ければ残り全部を入れて nullopt
	std::optional<std::size_t> take_plain_text(const Markup& tag, bool is_kept) {
		const std::string close = "</" + std::string(tag.name) + ">";
		const std::size_t found = source_.find(close, tag.end);
		const std::size_t end = found == std::string_view::npos ? std::max(content_end_, tag.end) : found;
		if (is_kept && has_visible_char(source_.substr(tag.end, end - tag.end))) add_text(tag.end, end);
		if (found == std::string_view::npos) return std::nullopt;
		return found + close.size();
	}

	void close_element(std::string_view name) {
		while (open_.size() > 1) {
			if (open_name() == name) {
				open_.pop_back();
				return;
			}
			if (!closes(closed_by_closing(), true, open_name(), name)) return;
			open_.pop_back();
		}
	}

	//最後まで閉じなかった要素は木から外し、子だけを残す
	void dissolve_unclosed() {
		while (open_.size() > 2) {
			const NodeId last = open_.back();
			open_.pop_back();
			const bool same_as_parent = same_ignoring_case(document_.view(node(last).name), open_name());
			remove_last_child(open_.back(), last);
			//同じ名前が続くとき (<h3> … <h3>) は閉じるタグの書き間違いとみて、子を親の後ろへ移す
			if (same_as_parent) open_.pop_back();
			move_children(last, open_.back());
		}
	}

	void remove_last_child(NodeId parent, NodeId child) {
		NodeId before = Document::kNone;
		for (NodeId id = node(parent).first_child; id != child; id = node(id).next_sibling) before = id;
		if (before == Document::kNone) node(parent).first_child = Document::kNone;
		else node(before).next_sibling = Document::kNone;
		node(parent).last_child = before;
	}

	void move_children(NodeId from, NodeId to) {
		const NodeId first = node(from).first_child;
		if (first == Document::kNone) return;
		if (node(to).last_child == Document::kNone) node(to).first_child = first;
		else node(node(to).last_child).next_sibling = first;
		node(to).last_child = node(from).last_child;
		node(from).first_child = node(from).last_child = Document::kNone;
	}

	//途中では付け替えが重なるので、形が決まってから 1 度だけ書く
	void link_parents() {
		for (NodeId id = 0; id < document_.nodes_.size(); ++id) {
			for (NodeId child = node(id).first_child; child != Document::kNone; child = node(child).next_sibling) node(child).parent = id;
		}
	}

	Document document_;
	const Document::ScriptText script_text_;
	std::string_view source_;
	std::size_t content_end_ = 0;
	std::vector<NodeId> open_;		//開いている要素。先頭は根
};

Document Document::parse(std::string_view html, ScriptText script_text) {
	return TreeBuilder(html, script_text).build();
}

}
