// Domain: native-foundation
#include "js/regexp_program.hpp"

#include <algorithm>
#include <utility>

#include <portus/text.hpp>

#include "js/regexp_syntax.hpp"
#include "js/utf8.hpp"

namespace memoria::server::js::regexp {

namespace {

constexpr char16_t kLastUnit = 0xFFFF;
constexpr std::size_t kSlotsPerGroup = 2;

class Compiler {
public:
	explicit Compiler(std::uint32_t group_count) { program_.slot_count = (group_count + std::size_t{ 1 }) * kSlotsPerGroup; }

	Program run(const Node& root) {
		add_node(root);
		add(Op::matched);
		return std::move(program_);
	}

private:
	std::uint32_t here() const { return static_cast<std::uint32_t>(program_.code.size()); }
	std::uint32_t add(Op op, std::uint32_t a = 0, std::uint32_t b = 0) {
		program_.code.push_back({ op, is_backward_, a, b });
		return here() - 1;
	}
	void add_node(const Node& node);
	void add_sequence(const std::vector<Node>& children);
	void add_choice(const std::vector<Node>& children);
	void add_group(const Node& inside, std::uint32_t group);
	void add_look(const Node& node);
	void add_repeat(const Node& node);

	Program program_;
	bool is_backward_ = false;
};

void Compiler::add_node(const Node& node) {
	switch (node.kind) {
	case Node::Kind::empty: break;
	case Node::Kind::unit: add(Op::unit, node.unit); break;
	case Node::Kind::set:
		program_.sets.push_back(node.set);
		add(Op::set, static_cast<std::uint32_t>(program_.sets.size() - 1));
		break;
	case Node::Kind::any: add(Op::any); break;
	case Node::Kind::line_start: add(Op::line_start); break;
	case Node::Kind::line_end: add(Op::line_end); break;
	case Node::Kind::word_edge: add(Op::word_edge); break;
	case Node::Kind::no_word_edge: add(Op::no_word_edge); break;
	case Node::Kind::same_as_group: add(Op::same_as_group, node.group); break;
	case Node::Kind::sequence: add_sequence(node.children); break;
	case Node::Kind::choice: add_choice(node.children); break;
	case Node::Kind::group:
		if (node.group == 0) add_node(node.children.front());
		else add_group(node.children.front(), node.group);
		break;
	case Node::Kind::ahead:
	case Node::Kind::behind: add_look(node); break;
	case Node::Kind::repeat: add_repeat(node); break;
	}
}

void Compiler::add_sequence(const std::vector<Node>& children) {
	if (is_backward_) {
		for (auto child = children.rbegin(); child != children.rend(); ++child) add_node(*child);
	} else {
		for (const Node& child : children) add_node(child);
	}
}

void Compiler::add_choice(const std::vector<Node>& children) {
	std::vector<std::uint32_t> exits;
	for (std::size_t i = 0; i + 1 < children.size(); ++i) {
		const std::uint32_t split = add(Op::split);
		program_.code[split].a = here();
		add_node(children[i]);
		exits.push_back(add(Op::jump));
		program_.code[split].b = here();
	}
	add_node(children.back());
	for (const std::uint32_t exit : exits) program_.code[exit].a = here();
}

void Compiler::add_group(const Node& inside, std::uint32_t group) {
	const std::uint32_t start = group * static_cast<std::uint32_t>(kSlotsPerGroup);
	add(Op::save, is_backward_ ? start + 1 : start);
	add_node(inside);
	add(Op::save, is_backward_ ? start : start + 1);
}

void Compiler::add_look(const Node& node) {
	const std::uint32_t look = add(node.is_negative ? Op::look_not : Op::look);
	const bool outer = std::exchange(is_backward_, node.kind == Node::Kind::behind);
	add_node(node.children.front());
	add(Op::matched);
	is_backward_ = outer;
	program_.code[look].a = here();
}

void Compiler::add_repeat(const Node& node) {
	const auto index = static_cast<std::uint32_t>(program_.loops.size());
	Loop loop{ .min = node.min, .max = node.max, .is_greedy = node.is_greedy, .count_slot = static_cast<std::uint32_t>(program_.slot_count), .first_group = node.first_group, .end_group = node.end_group };
	program_.slot_count += kSlotsPerGroup;
	program_.loops.push_back(loop);
	add(Op::loop_start, index);
	loop.head = add(Op::loop, index);
	add(Op::loop_enter, index);
	add_node(node.children.front());
	add(Op::loop_next, index);
	loop.exit = here();
	program_.loops[index] = loop;
}

}

void UnitSet::add(const UnitSet& other) {
	if (!other.is_inverted_) {
		ranges_.insert(ranges_.end(), other.ranges_.begin(), other.ranges_.end());
		return;
	}
	std::vector<Range> taken = other.ranges_;
	std::ranges::sort(taken, {}, &Range::first);
	unsigned next = 0;
	for (const Range& range : taken) {
		if (range.first > next) add(static_cast<char16_t>(next), static_cast<char16_t>(range.first - 1));
		next = std::max(next, range.last + 1u);
	}
	if (next <= kLastUnit) add(static_cast<char16_t>(next), kLastUnit);
}

void UnitSet::add_named(char16_t name) {
	UnitSet named;
	if (name == u'd' || name == u'D') {
		named.add(u'0', u'9');
	} else if (name == u'w' || name == u'W') {
		named.add(u'0', u'9');
		named.add(u'A', u'Z');
		named.add(u'_');
		named.add(u'a', u'z');
	} else {
		for (unsigned unit = 0; unit <= kLastUnit; ++unit) {
			if (portus::is_ecma_whitespace(unit)) named.add(static_cast<char16_t>(unit));
		}
	}
	if (name == u'D' || name == u'W' || name == u'S') named.invert();
	add(named);
}

bool UnitSet::has(char16_t unit) const {
	return std::ranges::any_of(ranges_, [unit](const Range& range) { return unit >= range.first && unit <= range.last; }) != is_inverted_;
}

bool is_word_unit(char16_t unit) {
	return (unit >= u'0' && unit <= u'9') || (unit >= u'A' && unit <= u'Z') || (unit >= u'a' && unit <= u'z') || unit == u'_';
}

std::u16string to_units(std::string_view utf8) {
	constexpr char32_t kFirstPair = 0x10000;
	std::u16string units;
	units.reserve(utf8.size());
	for (std::size_t at = 0; at < utf8.size();) {
		const DecodedChar c = char_at(utf8, at);
		at += c.bytes;
		if (c.code_point < kFirstPair) {
			units += static_cast<char16_t>(c.code_point);
		} else {
			units += static_cast<char16_t>(0xD800 + ((c.code_point - kFirstPair) >> 10));
			units += static_cast<char16_t>(0xDC00 + ((c.code_point - kFirstPair) & 0x3FF));
		}
	}
	return units;
}

Program compile(std::string_view source) {
	const Syntax syntax = parse(source);
	return Compiler(syntax.group_count).run(syntax.root);
}

}
