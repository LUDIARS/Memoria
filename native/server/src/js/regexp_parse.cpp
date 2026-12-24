// Domain: native-foundation
#include <algorithm>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

#include "js/regexp_syntax.hpp"

namespace memoria::server::js::regexp {

namespace {

constexpr std::size_t kMaxNesting = 250;
constexpr char16_t kBackslash = u'\\';

bool is_digit(char16_t unit) { return unit >= u'0' && unit <= u'9'; }
bool is_octal(char16_t unit) { return unit >= u'0' && unit <= u'7'; }
bool is_letter(char16_t unit) { return (unit >= u'a' && unit <= u'z') || (unit >= u'A' && unit <= u'Z'); }
bool is_quantifier(char16_t unit) { return unit == u'*' || unit == u'+' || unit == u'?'; }
bool is_set_name(char16_t unit) { return std::u16string_view(u"dDsSwW").find(unit) != std::u16string_view::npos; }

std::optional<unsigned> hex_value(char16_t unit) {
	if (is_digit(unit)) return static_cast<unsigned>(unit - u'0');
	if (unit >= u'a' && unit <= u'f') return static_cast<unsigned>(unit - u'a') + 10;
	if (unit >= u'A' && unit <= u'F') return static_cast<unsigned>(unit - u'A') + 10;
	return std::nullopt;
}

Node of_kind(Node::Kind kind) {
	Node node;
	node.kind = kind;
	return node;
}

Node literal(char16_t unit) {
	Node node = of_kind(Node::Kind::unit);
	node.unit = unit;
	return node;
}

class Parser {
public:
	explicit Parser(std::string_view source) : source_(source), text_(to_units(source)) { count_groups(); }

	Syntax run() {
		Node root = choice(0);
		if (!at_end()) fail("Unmatched ')'");
		if (has_duplicate_name_) fail("Duplicate capture group name");		//ほかの間違いが先に知らされる
		resolve_names(root);
		return { std::move(root), groups_started_ };
	}

private:
	[[noreturn]] void fail(const char* reason) const {
		throw std::invalid_argument("Invalid regular expression: /" + source_ + "/: " + reason);
	}
	[[nodiscard]] bool at_end() const { return at_ >= text_.size(); }
	//終わりの先は 0 (文の中の 0 とは at_end で見分ける)
	[[nodiscard]] char16_t peek(std::size_t ahead = 0) const { return at_ + ahead < text_.size() ? text_[at_ + ahead] : u'\0'; }
	bool take(std::u16string_view expected) {
		if (std::u16string_view(text_).substr(at_, expected.size()) != expected) return false;
		at_ += expected.size();
		return true;
	}

	void count_groups();
	Node choice(std::size_t depth);
	Node sequence(std::size_t depth);
	//後ろに * などを付けられないもの (^ や後読み) は is_repeatable が偽
	struct Term {
		Node node;
		bool is_repeatable = true;
	};
	Term term(std::size_t depth);
	Term escaped_term();
	Term group(std::size_t depth);
	std::string group_name();
	Node set();
	std::optional<char16_t> set_member(UnitSet& out);
	std::optional<std::uint32_t> group_number();
	char16_t escaped_unit(bool is_in_set);
	char16_t octal();
	std::optional<char16_t> hex_units(std::size_t digits);
	std::optional<std::pair<std::uint32_t, std::uint32_t>> interval();
	Node with_quantifier(Node atom, std::uint32_t first_group);
	void resolve_names(Node& node);

	const std::string source_;
	const std::u16string text_;
	std::size_t at_ = 0;
	std::uint32_t groups_started_ = 0;
	std::uint32_t group_total_ = 0;
	bool has_names_ = false;
	bool has_duplicate_name_ = false;
	std::map<std::string, std::uint32_t> names_;
	std::vector<std::string> wanted_names_;		//\k<名前>。same_as_group の unit がこの並びの番号 + 1
};

//後ろにある組も \1 で指せるので、先に数えておく
void Parser::count_groups() {
	for (std::size_t i = 0; i < text_.size(); ++i) {
		if (text_[i] == kBackslash) {
			++i;
		} else if (text_[i] == u'[') {
			for (++i; i < text_.size() && text_[i] != u']'; ++i) {
				if (text_[i] == kBackslash) ++i;
			}
		} else if (text_[i] == u'(') {
			const std::u16string_view rest = std::u16string_view(text_).substr(i + 1);
			const bool is_named = rest.starts_with(u"?<") && !rest.starts_with(u"?<=") && !rest.starts_with(u"?<!");
			if (is_named) has_names_ = true;
			if (is_named || !rest.starts_with(u"?")) ++group_total_;
		}
	}
}

Node Parser::choice(std::size_t depth) {
	if (depth > kMaxNesting) fail("Regular expression too large");
	Node first = sequence(depth);
	if (peek() != u'|' || at_end()) return first;
	Node out = of_kind(Node::Kind::choice);
	out.children.push_back(std::move(first));
	while (take(u"|")) out.children.push_back(sequence(depth));
	return out;
}

Node Parser::sequence(std::size_t depth) {
	Node out = of_kind(Node::Kind::sequence);
	while (!at_end() && peek() != u'|' && peek() != u')') {
		const std::uint32_t first_group = groups_started_ + 1;
		Term next = term(depth);
		out.children.push_back(next.is_repeatable ? with_quantifier(std::move(next.node), first_group) : std::move(next.node));
	}
	return out;
}

Parser::Term Parser::term(std::size_t depth) {
	if (peek() == u'(') return group(depth);
	if (peek() == u'[') return { set() };
	if (peek() == kBackslash) return escaped_term();
	if (is_quantifier(peek()) || interval()) fail("Nothing to repeat");
	const char16_t unit = text_[at_++];
	if (unit == u'^') return { of_kind(Node::Kind::line_start), false };
	if (unit == u'$') return { of_kind(Node::Kind::line_end), false };
	if (unit == u'.') return { of_kind(Node::Kind::any) };
	return { literal(unit) };
}

Parser::Term Parser::group(std::size_t depth) {
	++at_;
	bool is_repeatable = true;
	Node out = of_kind(Node::Kind::group);
	if (take(u"?=") || take(u"?!")) {
		out = of_kind(Node::Kind::ahead);
		out.is_negative = text_[at_ - 1] == u'!';
	} else if (take(u"?<=") || take(u"?<!")) {
		out = of_kind(Node::Kind::behind);
		out.is_negative = text_[at_ - 1] == u'!';
		is_repeatable = false;
	} else if (!take(u"?:")) {
		const bool is_named = take(u"?<");
		if (!is_named && peek() == u'?') fail("Invalid group");
		out.group = ++groups_started_;
		if (is_named && !names_.emplace(group_name(), out.group).second) has_duplicate_name_ = true;
	}
	out.children.push_back(choice(depth + 1));
	if (!take(u")")) fail("Unterminated group");
	if (!is_repeatable && (is_quantifier(peek()) || interval())) fail("Invalid quantifier");
	return { std::move(out), is_repeatable };
}

//名前> を読む
std::string Parser::group_name() {
	std::u16string units;
	while (!at_end() && peek() != u'>') {
		if (take(u"\\u")) {
			const std::optional<char16_t> unit = hex_units(4);
			if (!unit) fail("Invalid Unicode escape");
			units += *unit;
		} else {
			units += text_[at_++];
		}
	}
	//英字のほかは、2 単位の文字も含めて名前に使えるものとみなす
	const auto is_name_unit = [](char16_t unit) { return is_letter(unit) || is_digit(unit) || unit == u'$' || unit == u'_' || unit >= 0x80; };
	if (!take(u">") || units.empty() || is_digit(units.front()) || !std::ranges::all_of(units, is_name_unit)) fail("Invalid capture group name");
	std::string name;
	for (const char16_t unit : units) name += std::to_string(static_cast<unsigned>(unit)) + ",";		//見分けるためだけに使う
	return name;
}

Parser::Term Parser::escaped_term() {
	++at_;
	if (at_end()) fail("\\ at end of pattern");
	if (take(u"b")) return { of_kind(Node::Kind::word_edge), false };
	if (take(u"B")) return { of_kind(Node::Kind::no_word_edge), false };
	if (is_set_name(peek())) {
		Node out = of_kind(Node::Kind::set);
		out.set.add_named(text_[at_++]);
		return { std::move(out) };
	}
	if (has_names_ && take(u"k")) {
		if (!take(u"<")) fail("Invalid named reference");
		Node out = of_kind(Node::Kind::same_as_group);
		wanted_names_.push_back(group_name());
		out.unit = static_cast<char16_t>(wanted_names_.size());
		return { std::move(out) };
	}
	if (const std::optional<std::uint32_t> number = group_number()) {
		Node out = of_kind(Node::Kind::same_as_group);
		out.group = *number;
		return { std::move(out) };
	}
	return { literal(escaped_unit(false)) };
}

//\1 など。その番号の組が無ければ、8 進の番号か文字そのもの
std::optional<std::uint32_t> Parser::group_number() {
	if (!is_digit(peek()) || peek() == u'0') return std::nullopt;
	const std::size_t start = at_;
	std::uint32_t number = 0;
	while (is_digit(peek()) && number <= group_total_) number = number * 10 + static_cast<std::uint32_t>(text_[at_++] - u'0');
	if (number <= group_total_) return number;
	at_ = start;
	return std::nullopt;
}

//\ の後ろ。文字 1 つを表すもの
char16_t Parser::escaped_unit(bool is_in_set) {
	if (is_octal(peek())) return octal();
	const char16_t unit = text_[at_++];
	switch (unit) {
	case u'f': return u'\f';
	case u'n': return u'\n';
	case u'r': return u'\r';
	case u't': return u'\t';
	case u'v': return u'\v';
	case u'x': return hex_units(2).value_or(unit);
	case u'u': return hex_units(4).value_or(unit);
	case u'c':
		if (is_letter(peek()) || (is_in_set && (is_digit(peek()) || peek() == u'_'))) return static_cast<char16_t>(text_[at_++] & 0x1F);
		--at_;
		return kBackslash;
	case u'k':
		if (has_names_) fail("Invalid escape");
		return unit;
	default: return unit;
	}
}

char16_t Parser::octal() {
	unsigned value = static_cast<unsigned>(text_[at_++] - u'0');
	for (int more = 0; more < 2 && value < 32 && is_octal(peek()); ++more) value = value * 8 + static_cast<unsigned>(text_[at_++] - u'0');
	return static_cast<char16_t>(value);
}

std::optional<char16_t> Parser::hex_units(std::size_t digits) {
	unsigned value = 0;
	for (std::size_t i = 0; i < digits; ++i) {
		const std::optional<unsigned> digit = hex_value(peek(i));
		if (!digit) return std::nullopt;
		value = value * 16 + *digit;
	}
	at_ += digits;
	return static_cast<char16_t>(value);
}

Node Parser::set() {
	++at_;
	Node out = of_kind(Node::Kind::set);
	const bool is_inverted = take(u"^");
	while (!at_end() && peek() != u']') {
		const std::optional<char16_t> first = set_member(out.set);
		if (peek() != u'-') {
			if (first) out.set.add(*first);
			continue;
		}
		++at_;
		if (at_end()) break;
		if (peek() == u']') {
			if (first) out.set.add(*first);
			out.set.add(u'-');
			break;
		}
		const std::optional<char16_t> last = set_member(out.set);
		if (first && last) {
			if (*first > *last) fail("Range out of order in character class");
			out.set.add(*first, *last);
			continue;
		}
		if (first) out.set.add(*first);
		if (last) out.set.add(*last);
		out.set.add(u'-');
	}
	if (!take(u"]")) fail("Unterminated character class");
	if (is_inverted) out.set.invert();
	return out;
}

//[ ] の中の 1 つ。文字ならそれを返し、\d などなら out に足す
std::optional<char16_t> Parser::set_member(UnitSet& out) {
	if (!take(u"\\")) return text_[at_++];
	if (at_end()) fail("\\ at end of pattern");
	if (is_set_name(peek())) {
		out.add_named(text_[at_++]);
		return std::nullopt;
	}
	return take(u"b") ? u'\b' : escaped_unit(true);
}

//{2} {2,} {2,5}。形が違えば何も読まない
std::optional<std::pair<std::uint32_t, std::uint32_t>> Parser::interval() {
	const std::size_t start = at_;
	const auto number = [this]() -> std::optional<std::uint32_t> {
		if (!is_digit(peek())) return std::nullopt;
		std::uint64_t value = 0;
		while (is_digit(peek())) value = std::min<std::uint64_t>(value * 10 + static_cast<unsigned>(text_[at_++] - u'0'), kUnlimited);
		return static_cast<std::uint32_t>(value);
	};
	if (take(u"{")) {
		if (const std::optional<std::uint32_t> min = number()) {
			std::uint32_t max = *min;
			if (take(u",")) max = number().value_or(kUnlimited);
			if (take(u"}")) return std::pair(*min, max);
		}
	}
	at_ = start;
	return std::nullopt;
}

Node Parser::with_quantifier(Node atom, std::uint32_t first_group) {
	std::pair<std::uint32_t, std::uint32_t> times;
	if (take(u"*")) times = { 0, kUnlimited };
	else if (take(u"+")) times = { 1, kUnlimited };
	else if (take(u"?")) times = { 0, 1 };
	else if (const auto written = interval()) times = *written;
	else return atom;
	if (times.second < times.first) fail("numbers out of order in {} quantifier");
	Node out = of_kind(Node::Kind::repeat);
	out.min = times.first;
	out.max = times.second;
	out.is_greedy = !take(u"?");
	out.first_group = first_group;
	out.end_group = groups_started_ + 1;
	out.children.push_back(std::move(atom));
	return out;
}

void Parser::resolve_names(Node& node) {
	if (node.kind == Node::Kind::same_as_group && node.unit > 0) {
		const auto found = names_.find(wanted_names_[node.unit - 1u]);
		if (found == names_.end()) fail("Invalid named capture referenced");
		node.group = found->second;
	}
	for (Node& child : node.children) resolve_names(child);
}

}

Syntax parse(std::string_view source) {
	return Parser(source).run();
}

}
