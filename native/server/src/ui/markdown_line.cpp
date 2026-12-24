// Domain: web-frontend
#include "ui/links.hpp"
#include "ui/markdown.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace memoria::server::ui {

namespace {

constexpr std::size_t kNone = std::string_view::npos;

//次に出てくる場所。同じ所を何度も探さない (閉じの無い記号が続く長い文でも、手間が 2 乗にならない)
class Marker {
public:
	Marker(std::string_view text, std::string_view mark) : text_(text), mark_(mark) {}

	std::size_t after(std::size_t from) {
		if (from < searched_from_ || (found_ != kNone && found_ < from)) {
			searched_from_ = from;
			found_ = text_.find(mark_, from);
		}
		return found_;
	}

private:
	std::string_view text_;
	std::string_view mark_;
	std::size_t searched_from_ = kNone;
	std::size_t found_ = kNone;
};

class LineReader {
public:
	explicit LineReader(std::string_view text) : text_(text) {}

	Html read() {
		while (at_ < text_.size()) {
			if (!tag() && !code() && !bold() && !italic() && !link()) plain_ += text_[at_++];
		}
		flush();
		return std::move(out_);
	}

private:
	void flush() {
		if (plain_.empty()) return;
		out_ += html("{}", plain_);
		plain_.clear();
	}

	void put(const Html& part, std::size_t next) {
		flush();
		out_ += part;
		at_ = next;
	}

	[[nodiscard]] bool ahead(std::string_view mark) const { return text_.substr(at_).starts_with(mark); }
	[[nodiscard]] std::string_view between(std::size_t from, std::size_t to) const { return text_.substr(from, to - from); }

	//HTML らしいものの中の記号は、飾りとして読まない
	bool tag() {
		if (!ahead("<")) return false;
		const std::size_t end = tag_end_.after(at_);
		const std::size_t next = end == kNone ? text_.size() : end + 1;
		plain_ += between(at_, next);
		at_ = next;
		return true;
	}

	bool code() {
		if (!ahead("`")) return false;
		const std::size_t end = back_quote_.after(at_ + 1);
		if (end == kNone) return false;
		put(html(R"(<code>{}</code>)", between(at_ + 1, end)), end + 1);
		return true;
	}

	bool bold() {
		if (!ahead("**")) return false;
		const std::size_t end = double_star_.after(at_ + 2);
		if (end == kNone) return false;
		put(html(R"(<b>{}</b>)", markdown_line(between(at_ + 2, end))), end + 2);
		return true;
	}

	bool italic() {
		if (!ahead("*") || ahead("**")) return false;
		const std::size_t end = star_.after(at_ + 1);
		if (end == kNone) return false;
		put(html(R"(<i>{}</i>)", markdown_line(between(at_ + 1, end))), end + 1);
		return true;
	}

	bool link() {
		if (!ahead("[")) return false;
		const std::size_t close = bracket_.after(at_ + 1);
		if (close == kNone || !text_.substr(close + 1).starts_with("(")) return false;
		const std::size_t end = parenthesis_.after(close + 2);
		if (end == kNone) return false;
		const std::string_view label = between(at_ + 1, close);
		const std::string_view url = between(close + 2, end);
		if (web_link(url)) {
			put(outside_link(url, label), end + 1);
			return true;
		}
		const Link inside{ std::string(url) };
		if (inside.str() == "#") return false;
		put(html(R"(<a href="{}">{}</a>)", inside, label), end + 1);
		return true;
	}

	std::string_view text_;
	std::size_t at_ = 0;
	std::string plain_;
	Html out_;
	Marker tag_end_{ text_, ">" }, back_quote_{ text_, "`" }, double_star_{ text_, "**" }, star_{ text_, "*" }, bracket_{ text_, "]" }, parenthesis_{ text_, ")" };
};

}

Html markdown_line(std::string_view text) {
	return LineReader(text).read();
}

}
