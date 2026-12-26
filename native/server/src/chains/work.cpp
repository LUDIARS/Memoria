// Domain: service-runtime
#include "chains/work.hpp"

#include <algorithm>

#include <portus/chain_unit_id.hpp>
#include <portus/crypto.hpp>

namespace memoria::server::chains {

using portus::Json;
using portus::UnitEffect;

namespace {

constexpr std::size_t kHashedKeyChars = 16;

std::string valid_key(const std::string& key) {
	if (key.empty() || portus::chain_id_valid(key)) return key;
	return "h" + portus::hex(portus::sha256(key)).substr(0, kHashedKeyChars);
}

}

//---- Step

void Step::plan(const Part& part) {
	const std::lock_guard lock(work_->mutex_);
	(void)work_->add(node_, part);
}

Step Step::begin(const Part& part) {
	if (runtime::is_stopped(work_->stop())) throw runtime::Stopped{};
	const std::lock_guard lock(work_->mutex_);
	const std::string key = valid_key(part.key);
	const auto planned = std::ranges::find_if(work_->nodes_, [&](const Work::Node& node) {
		return &node != &work_->nodes_.front() && node.parent == node_ && !node.is_started && node.name == part.name && node.key == key;
	});
	const std::size_t child = planned != work_->nodes_.end() ? static_cast<std::size_t>(planned - work_->nodes_.begin()) : work_->add(node_, part);
	work_->nodes_[child].is_started = true;
	work_->report({ .kind = WorkEvent::Kind::started, .node = child });
	return Step(*work_, child);
}

std::optional<std::string> Step::attempt(Part part, const std::function<void(Step&)>& fn) {
	part.is_required = false;
	try {
		run(part, fn);
		return std::nullopt;
	} catch (const std::exception& error) {
		return error.what();
	}
}

Json Step::run_unseen(const std::function<Json(Step&)>& body) const {
	Json out;
	Work(work_->signals_, { [](const WorkEvent&) {}, [](const std::string&) {}, [] {} }).run([&](Step& step) {
		out = body(step);
		return Json();
	});
	return out;
}

runtime::StopFlag Step::stop() const {
	return work_->stop();
}

bool Step::is_cancelled() const {
	return work_->is_cancelled();
}

std::function<void()> Step::stopper() const {
	return work_->stopper();
}

void Step::result(Json value) {
	const std::lock_guard lock(work_->mutex_);
	work_->report({ .kind = WorkEvent::Kind::result, .node = node_, .value = std::move(value) });
}

void Step::finish(UnitEffect effect) {
	const std::lock_guard lock(work_->mutex_);
	work_->run_unstarted_children(node_);
	work_->nodes_[node_].is_ended = true;
	work_->report({ .kind = WorkEvent::Kind::finished, .node = node_, .effect = effect });
}

void Step::fail(const portus::ChainProblem& problem, UnitEffect effect, bool is_required) {
	const std::lock_guard lock(work_->mutex_);
	Work::Node& node = work_->nodes_[node_];
	if (is_required && node_ != 0) work_->nodes_[node.parent].has_failed_child = true;
	node.is_ended = true;
	work_->fail_running_descendants(node_);
	work_->report({
		.kind = WorkEvent::Kind::failed, .node = node_,
		.problem = node.has_failed_child ? portus::ChainProblem{ "child-failed", false, std::nullopt } : problem, .effect = effect,
	});
}

void Step::cancel() {
	//本体が終わるときは知らせない。残す仕事のチェーンは、次の起動で「途中で終わった」になる
	if (!work_->is_cancelled()) return;
	const std::lock_guard lock(work_->mutex_);
	work_->nodes_[node_].is_ended = true;
	work_->report({ .kind = WorkEvent::Kind::cancelled, .node = node_ });
}

//---- Work

Work::Work(std::shared_ptr<WorkSignals> signals, Observer observer) : signals_(std::move(signals)), observer_(std::move(observer)) {
	nodes_.push_back({});
}

Work::~Work() {
	if (!nodes_.front().is_ended) observer_.on_dropped();
}

void Work::run(const std::function<Json(Step&)>& body) {
	Step root(*this, 0);
	root.guard([&] {
		if (runtime::is_stopped(stop())) throw runtime::Stopped{};
		{
			const std::lock_guard lock(mutex_);
			nodes_.front().is_started = true;
			report({ .kind = WorkEvent::Kind::started });
		}
		Json data = body(root);
		const std::lock_guard lock(mutex_);
		run_unstarted_children(0);
		nodes_.front().is_ended = true;
		report({ .kind = WorkEvent::Kind::finished, .value = std::move(data) });
	}, {});
}

std::size_t Work::add(std::size_t parent, const Part& part) {
	std::optional<std::size_t> after;
	for (std::size_t i = 1; i < nodes_.size() && !part.after.empty(); ++i) {
		if (nodes_[i].parent == parent && nodes_[i].name == part.after) after = i;
	}
	nodes_.push_back({ .name = part.name, .key = valid_key(part.key), .parent = parent });
	const std::size_t node = nodes_.size() - 1;
	report({
		.kind = WorkEvent::Kind::added, .node = node, .parent = parent, .after = after, .name = part.name, .key = nodes_[node].key, .is_required = part.is_required,
	});
	return node;
}

void Work::report(WorkEvent event) {
	observer_.report(std::move(event));
}

void Work::fail_running_descendants(std::size_t ancestor) {
	const auto is_below = [&](std::size_t node) {
		while (node > ancestor) node = nodes_[node].parent;
		return node == ancestor;
	};
	//子は親より後に足されるので、後ろから閉じる
	for (std::size_t i = nodes_.size() - 1; i > ancestor; --i) {
		if (!nodes_[i].is_started || nodes_[i].is_ended || !is_below(i)) continue;
		nodes_[i].is_ended = true;
		report({ .kind = WorkEvent::Kind::failed, .node = i, .problem = { "interrupted", true, std::nullopt }, .effect = UnitEffect::unknown });
	}
}

void Work::run_unstarted_children(std::size_t parent) {
	for (std::size_t i = 1; i < nodes_.size(); ++i) {
		Node& node = nodes_[i];
		if (node.parent != parent || node.is_started) continue;
		node.is_started = node.is_ended = true;
		report({ .kind = WorkEvent::Kind::started, .node = i });
		report({ .kind = WorkEvent::Kind::finished, .node = i });
	}
}

}
