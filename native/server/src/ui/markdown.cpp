// Domain: web-frontend
#include "ui/markdown.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/utf8.hpp"

namespace memoria::server::ui {

namespace {

constexpr std::string_view kFence = "```";

std::size_t skip_blanks(std::string_view text, std::size_t at = 0) {
	while (at < text.size()) {
		const std::size_t bytes = js::whitespace_at(text, at);
		if (bytes == 0) break;
		at += bytes;
	}
	return at;
}

bool is_blank(std::string_view text) {
	return skip_blanks(text) == text.size();
}

bool is_digit(char one) {
	return one >= '0' && one <= '9';
}

//記号の後ろの空白 (1 つ以上) の終わり。空白が無ければ nullopt
std::optional<std::size_t> after_blanks(std::string_view line, std::size_t at) {
	const std::size_t end = skip_blanks(line, at);
	return end > at ? std::optional(end) : std::nullopt;
}

//"- 中身"・"* 中身"・"+ 中身" の中身
std::optional<std::string_view> bullet_item(std::string_view line) {
	const std::size_t mark = skip_blanks(line);
	if (mark == line.size() || !std::string_view("-*+").contains(line[mark])) return std::nullopt;
	const std::optional<std::size_t> from = after_blanks(line, mark + 1);
	return from ? std::optional(line.substr(*from)) : std::nullopt;
}

//"1. 中身" の中身
std::optional<std::string_view> numbered_item(std::string_view line) {
	const std::size_t first = skip_blanks(line);
	std::size_t end = first;
	while (end < line.size() && is_digit(line[end])) ++end;
	if (end == first || end == line.size() || line[end] != '.') return std::nullopt;
	const std::optional<std::size_t> from = after_blanks(line, end + 1);
	return from ? std::optional(line.substr(*from)) : std::nullopt;
}

struct Heading {
	std::size_t level = 0;
	std::string_view text;
};

//"## 題 ##" の深さと題。後ろの # は飾り
std::optional<Heading> heading_of(std::string_view line) {
	constexpr std::size_t kDeepest = 6;
	const std::size_t level = std::min(line.find_first_not_of('#'), line.size());
	if (level == 0 || level > kDeepest) return std::nullopt;
	const std::optional<std::size_t> from = after_blanks(line, level);
	if (!from || *from == line.size()) return std::nullopt;
	const std::string_view whole = line.substr(*from);
	const std::size_t last = whole.find_last_not_of('#');
	const std::string_view text = last == std::string_view::npos ? std::string_view() : portus::ecma_trim(whole.substr(0, last + 1));
	return Heading{ level, text.empty() ? whole.substr(0, 1) : text };
}

//--- *** ___ (間の空白は可)
bool is_rule(std::string_view line) {
	constexpr std::size_t kFewest = 3;
	std::string marks;
	for (std::size_t at = 0; at < line.size();) {
		if (const std::size_t blank = js::whitespace_at(line, at); blank > 0) {
			at += blank;
			continue;
		}
		if (!std::string_view("-*_").contains(line[at])) return false;
		marks += line[at++];
	}
	return marks.size() >= kFewest && marks[1] == marks[0] && marks[2] == marks[0];
}

std::string_view inside_pipes(std::string_view line) {
	std::string_view inner = portus::ecma_trim(line);
	if (inner.starts_with('|')) inner.remove_prefix(1);
	if (inner.ends_with('|')) inner.remove_suffix(1);
	return inner;
}

bool is_table_row(std::string_view line) {
	return line.contains('|') && inside_pipes(line).contains('|');
}

std::vector<std::string> table_cells(std::string_view line) {
	std::vector<std::string> cells = portus::split(inside_pipes(line), '|');
	for (std::string& cell : cells) cell = std::string(portus::ecma_trim(cell));
	return cells;
}

//":---:" の形なら、そろえ方のクラス
std::optional<std::string_view> alignment_of(std::string_view cell) {
	const bool is_left = cell.starts_with(':');
	if (is_left) cell.remove_prefix(1);
	const bool is_right = cell.ends_with(':');
	if (is_right) cell.remove_suffix(1);
	if (cell.empty() || cell.find_first_not_of('-') != std::string_view::npos) return std::nullopt;
	return is_left && is_right ? "md-center" : is_right ? "md-right" : "md-left";
}

std::optional<std::vector<std::string_view>> table_alignments(std::string_view line) {
	if (!is_table_row(line)) return std::nullopt;
	std::vector<std::string_view> out;
	for (const std::string& cell : table_cells(line)) {
		const std::optional<std::string_view> alignment = alignment_of(cell);
		if (!alignment) return std::nullopt;
		out.push_back(*alignment);
	}
	return out;
}

Html heading_html(const Heading& heading) {
	const Html text = markdown_line(heading.text);
	switch (heading.level) {
	case 1: return html(R"(<h1 class="md-h1">{}</h1>)", text);
	case 2: return html(R"(<h2 class="md-h2">{}</h2>)", text);
	case 3: return html(R"(<h3 class="md-h3">{}</h3>)", text);
	case 4: return html(R"(<h4 class="md-h4">{}</h4>)", text);
	case 5: return html(R"(<h5 class="md-h5">{}</h5>)", text);
	default: return html(R"(<h6 class="md-h6">{}</h6>)", text);
	}
}

class BlockReader {
public:
	explicit BlockReader(std::vector<std::string> lines) : lines_(std::move(lines)) {}

	Html read() {
		while (at_ < lines_.size()) {
			const std::string_view line = lines_[at_];
			if (is_fence(line)) out_ += code();
			else if (const std::optional<Heading> heading = heading_of(line)) {
				out_ += heading_html(*heading);
				++at_;
			}
			else if (is_rule(line)) {
				out_ += html(R"(<hr class="md-hr">)");
				++at_;
			}
			else if (table_starts_at(at_)) out_ += table();
			else if (line.starts_with('>')) out_ += quote();
			else if (bullet_item(line)) out_ += html(R"(<ul class="md-ul">{}</ul>)", items(bullet_item));
			else if (numbered_item(line)) out_ += html(R"(<ol class="md-ol">{}</ol>)", items(numbered_item));
			else if (is_blank(line)) ++at_;
			else out_ += paragraph();
		}
		return std::move(out_);
	}

private:
	//"```lang" の行 (言葉は空白を含まない)
	static bool is_fence(std::string_view line) {
		if (!line.starts_with(kFence)) return false;
		const std::string_view name = portus::ecma_trim(line.substr(kFence.size()));
		if (!name.empty() && skip_blanks(line, kFence.size()) != kFence.size()) return false;
		for (std::size_t at = 0; at < name.size(); ++at) {
			if (js::whitespace_at(name, at) > 0) return false;
		}
		return true;
	}

	static bool is_fence_end(std::string_view line) {
		return line.starts_with(kFence) && is_blank(line.substr(kFence.size()));
	}

	[[nodiscard]] bool table_starts_at(std::size_t at) const {
		return at + 1 < lines_.size() && is_table_row(lines_[at]) && table_alignments(lines_[at + 1]).has_value();
	}

	Html code() {
		std::string text;
		for (++at_; at_ < lines_.size() && !is_fence_end(lines_[at_]); ++at_) text += lines_[at_] + "\n";
		if (at_ < lines_.size()) ++at_;
		if (!text.empty()) text.pop_back();
		return html(R"(<pre class="md-code"><code>{}</code></pre>)", text);
	}

	Html table() {
		const std::vector<std::string> names = table_cells(lines_[at_]);
		std::vector<std::string_view> alignments = *table_alignments(lines_[at_ + 1]);
		alignments.resize(names.size(), "md-left");
		Html head;
		for (std::size_t column = 0; column < names.size(); ++column) head += html(R"(<th class="{}">{}</th>)", alignments[column], markdown_line(names[column]));
		Html body;
		for (at_ += 2; at_ < lines_.size() && is_table_row(lines_[at_]); ++at_) {
			std::vector<std::string> cells = table_cells(lines_[at_]);
			cells.resize(names.size());
			Html row;
			for (std::size_t column = 0; column < cells.size(); ++column) row += html(R"(<td class="{}">{}</td>)", alignments[column], markdown_line(cells[column]));
			body += html(R"(<tr>{}</tr>)", row);
		}
		return html(R"(<table class="md-table"><thead><tr>{}</tr></thead><tbody>{}</tbody></table>)", head, body);
	}

	Html quote() {
		Html text;
		for (bool is_first = true; at_ < lines_.size() && lines_[at_].starts_with('>'); ++at_, is_first = false) {
			std::string_view line = std::string_view(lines_[at_]).substr(1);
			if (!line.empty()) line.remove_prefix(js::whitespace_at(line, 0));
			if (!is_first) text += html("<br>");
			text += markdown_line(line);
		}
		return html(R"(<blockquote class="md-blockquote">{}</blockquote>)", text);
	}

	Html items(std::optional<std::string_view> (*item_of)(std::string_view)) {
		Html out;
		for (; at_ < lines_.size(); ++at_) {
			const std::optional<std::string_view> item = item_of(lines_[at_]);
			if (!item) break;
			out += html(R"(<li>{}</li>)", markdown_line(*item));
		}
		return out;
	}

	[[nodiscard]] bool paragraph_ends_at(std::size_t at) const {
		const std::string_view line = lines_[at];
		return is_blank(line) || heading_of(line) || line.starts_with(kFence) || line.starts_with('>') || bullet_item(line) || numbered_item(line) || table_starts_at(at);
	}

	Html paragraph() {
		std::string text = lines_[at_++];
		while (at_ < lines_.size() && !paragraph_ends_at(at_)) text += " " + lines_[at_++];
		return html(R"(<p class="md-p">{}</p>)", markdown_line(text));
	}

	std::vector<std::string> lines_;
	std::size_t at_ = 0;
	Html out_;
};

}

Html markdown(std::string_view text) {
	std::vector<std::string> lines = portus::split(text, '\n');
	for (std::string& line : lines) {
		if (line.ends_with('\r')) line.pop_back();
	}
	return BlockReader(std::move(lines)).read();
}

}
