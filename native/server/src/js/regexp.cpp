// Domain: native-foundation
#include "js/regexp.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <vector>

#include "js/regexp_program.hpp"

namespace memoria::server::js {

namespace regexp {

namespace {

constexpr std::size_t kMaxSteps = 50'000'000;
constexpr std::size_t kMaxTrail = 4'000'000;
constexpr std::size_t kUnset = SIZE_MAX;

bool is_line_break(char16_t unit) {
	return unit == u'\n' || unit == u'\r' || unit == 0x2028 || unit == 0x2029;
}

//進めるだけ進み、だめなら最後の分かれ道まで戻る
class Machine {
public:
	Machine(const Program& program, std::u16string_view text) : program_(program), text_(text), slots_(program.slot_count, kUnset) {}

	bool matches_from(std::size_t start) {
		return run(0, start);
	}

private:
	//分かれ道 (code へ、at から) か、枠の前の値
	struct Trail {
		bool is_branch;
		std::uint32_t index;
		std::size_t value;
	};

	void push(Trail step) {
		if (trail_.size() >= kMaxTrail) throw_too_heavy();
		trail_.push_back(step);
	}
	void set_slot(std::uint32_t slot, std::size_t value) {
		push({ false, slot, slots_[slot] });
		slots_[slot] = value;
	}
	[[noreturn]] static void throw_too_heavy() { throw std::runtime_error("regular expression takes too long"); }

	//次に読む 1 単位。端なら nullopt
	std::optional<char16_t> read(std::size_t& at, bool is_backward) const {
		if (is_backward) return at == 0 ? std::nullopt : std::optional(text_[--at]);
		return at == text_.size() ? std::nullopt : std::optional(text_[at++]);
	}
	bool is_word_at(std::size_t at) const { return at < text_.size() && is_word_unit(text_[at]); }
	bool is_word_edge(std::size_t at) const { return (at > 0 && is_word_at(at - 1)) != is_word_at(at); }

	bool run(std::uint32_t code, std::size_t at);
	//1 つ進める。だめなら false
	bool step(std::uint32_t& code, std::size_t& at);
	bool look(const Instruction& now, std::uint32_t code, std::size_t at);
	bool same_as_group(const Instruction& now, std::size_t& at) const;
	bool enter_loop(const Loop& loop, std::uint32_t& code, std::size_t at);
	//base より後の道を戻る。分かれ道があれば、そこから
	bool go_back(std::size_t base, std::uint32_t& code, std::size_t& at);

	const Program& program_;
	const std::u16string_view text_;
	std::vector<std::size_t> slots_;
	std::vector<Trail> trail_;
	std::size_t steps_ = 0;
};

bool Machine::run(std::uint32_t code, std::size_t at) {
	const std::size_t base = trail_.size();
	while (program_.code[code].op != Op::matched) {
		if (++steps_ > kMaxSteps) throw_too_heavy();
		if (!step(code, at) && !go_back(base, code, at)) return false;
	}
	return true;
}

bool Machine::go_back(std::size_t base, std::uint32_t& code, std::size_t& at) {
	while (trail_.size() > base) {
		const Trail last = trail_.back();
		trail_.pop_back();
		if (last.is_branch) {
			code = last.index;
			at = last.value;
			return true;
		}
		slots_[last.index] = last.value;
	}
	return false;
}

bool Machine::step(std::uint32_t& code, std::size_t& at) {
	const Instruction& now = program_.code[code];
	++code;
	switch (now.op) {
	case Op::unit: return read(at, now.is_backward) == static_cast<char16_t>(now.a);
	case Op::set: {
		const std::optional<char16_t> unit = read(at, now.is_backward);
		return unit && program_.sets[now.a].has(*unit);
	}
	case Op::any: {
		const std::optional<char16_t> unit = read(at, now.is_backward);
		return unit && !is_line_break(*unit);
	}
	case Op::split:
		push({ true, now.b, at });
		code = now.a;
		return true;
	case Op::jump: code = now.a; return true;
	case Op::save: set_slot(now.a, at); return true;
	case Op::line_start: return at == 0;
	case Op::line_end: return at == text_.size();
	case Op::word_edge: return is_word_edge(at);
	case Op::no_word_edge: return !is_word_edge(at);
	case Op::same_as_group: return same_as_group(now, at);
	case Op::look:
	case Op::look_not:
		if (!look(now, code, at)) return false;
		code = now.a;
		return true;
	case Op::loop_start: set_slot(program_.loops[now.a].count_slot, 0); return true;
	case Op::loop: return enter_loop(program_.loops[now.a], code, at);
	case Op::loop_enter: {
		const Loop& loop = program_.loops[now.a];
		for (std::uint32_t slot = loop.first_group * 2; slot < loop.end_group * 2; ++slot) set_slot(slot, kUnset);
		set_slot(loop.count_slot + 1, at);
		return true;
	}
	case Op::loop_next: {
		const Loop& loop = program_.loops[now.a];
		const std::size_t count = slots_[loop.count_slot];
		if (count >= loop.min && slots_[loop.count_slot + 1] == at) return false;		//何も読まずにまわり続けない
		set_slot(loop.count_slot, count + 1);
		code = loop.head;
		return true;
	}
	case Op::matched: break;
	}
	return false;
}

//code は loop_enter を指している
bool Machine::enter_loop(const Loop& loop, std::uint32_t& code, std::size_t at) {
	const std::size_t count = slots_[loop.count_slot];
	if (count < loop.min) return true;
	const bool can_go_on = loop.max == kUnlimited || count < loop.max;
	if (can_go_on && loop.is_greedy) {
		push({ true, loop.exit, at });
		return true;
	}
	if (can_go_on) push({ true, code, at });
	code = loop.exit;
	return true;
}

bool Machine::same_as_group(const Instruction& now, std::size_t& at) const {
	const std::size_t start = slots_[now.a * std::size_t{ 2 }];
	const std::size_t end = slots_[now.a * std::size_t{ 2 } + 1];
	if (start == kUnset || end == kUnset) return true;
	const std::u16string_view wanted = text_.substr(start, end - start);
	if (now.is_backward) {
		if (at < wanted.size() || text_.substr(at - wanted.size(), wanted.size()) != wanted) return false;
		at -= wanted.size();
		return true;
	}
	if (text_.substr(at, wanted.size()) != wanted) return false;
	at += wanted.size();
	return true;
}

bool Machine::look(const Instruction& now, std::uint32_t code, std::size_t at) {
	const std::size_t base = trail_.size();
	const bool is_found = run(code, at);
	if (now.op == Op::look_not) {
		//中で覚えた組は、当たっても外れても残さない
		while (trail_.size() > base) {
			if (!trail_.back().is_branch) slots_[trail_.back().index] = trail_.back().value;
			trail_.pop_back();
		}
		return !is_found;
	}
	//当たれば、中の別の道へは戻らない。覚えた組は残し、外へ戻るときに消せるようにする
	const auto inside = trail_.begin() + static_cast<std::ptrdiff_t>(base);
	trail_.erase(std::remove_if(inside, trail_.end(), [](const Trail& step) { return step.is_branch; }), trail_.end());
	return is_found;
}

}

bool search(const Program& program, std::u16string_view text) {
	Machine machine(program, text);
	for (std::size_t start = 0; start <= text.size(); ++start) {
		if (machine.matches_from(start)) return true;
	}
	return false;
}

}

RegExp::RegExp(std::string_view source) : program_(std::make_shared<const regexp::Program>(regexp::compile(source))) {}

bool RegExp::test(std::string_view text) const {
	return regexp::search(*program_, regexp::to_units(text));
}

}
