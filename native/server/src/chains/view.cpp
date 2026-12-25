// Domain: service-runtime
#include "chains/view.hpp"

namespace memoria::server::chains {

using portus::ChainChange;
using portus::ChainTree;

void View::apply(ChainTree& tree, const WorkEvent& event, std::int64_t now_ms) {
	if (event.kind == WorkEvent::Kind::added) {
		add(tree, event, now_ms);
		return;
	}
	const std::string& unit = units_.at(event.node);
	if (unit.empty()) return;
	switch (event.kind) {
	case WorkEvent::Kind::started: (void)tree.start(unit, now_ms); break;
	case WorkEvent::Kind::result: (void)tree.set_result(unit, event.value); break;
	case WorkEvent::Kind::finished: finish(tree, event, now_ms); break;
	case WorkEvent::Kind::failed: (void)tree.fail(unit, event.problem, event.effect, now_ms); break;
	case WorkEvent::Kind::cancelled: (void)tree.confirm_cancelled(unit, portus::UnitEffect::unknown, now_ms); break;
	case WorkEvent::Kind::added: break;
	}
}

void View::add(ChainTree& tree, const WorkEvent& event, std::int64_t now_ms) {
	units_.resize(event.node + 1);
	const std::string& parent = units_.at(event.parent);
	const std::string after = event.after ? units_.at(*event.after) : "";
	if (parent.empty()) return;
	portus::UnitSpec spec;
	spec.name = event.name;
	spec.key = event.key;
	spec.after = after;
	spec.required = event.is_required;
	units_.back() = tree.add(parent, spec, now_ms).unit;
}

void View::finish(ChainTree& tree, const WorkEvent& event, std::int64_t now_ms) {
	const std::string& unit = units_.at(event.node);
	//根の結果が決まりに合わない (大きすぎる、小数がある) と、終わらせようが無い。黙って待たせずに失敗にする
	if (event.node == 0 && !tree.finished() && tree.set_data(event.value, now_ms) != ChainChange::ok) {
		(void)tree.fail(unit, { "bad-result", false, std::nullopt }, portus::UnitEffect::unknown, now_ms);
		return;
	}
	(void)tree.finish(unit, now_ms, event.effect);
}

void close_running_units(ChainTree& tree, std::int64_t now_ms) {
	const portus::ChainEnvelope envelope = tree.envelope();
	for (const portus::ChainUnit& unit : envelope.trace) {
		if (unit.status == portus::UnitStatus::running) (void)tree.confirm_cancelled(unit.unit, portus::UnitEffect::unknown, now_ms);
	}
}

}
