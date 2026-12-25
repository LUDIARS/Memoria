// Domain: home-presence-notice
#include "home_presence/notice.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string_view>

#include "chains/side_by_side.hpp"
#include "js/text.hpp"

namespace memoria::server::home_presence {

using portus::Json;

namespace {

constexpr std::size_t kMaxShownTasks = 20;
constexpr std::size_t kMaxTitleUnits = 80;

std::string task_line(const Json& task) {
	std::string tags;
	for (const std::string& name : tasks::category_names(task)) {
		if (name != "memo") tags += (tags.empty() ? "" : "/") + name;
	}
	return "・" + (tags.empty() ? "" : "[" + tags + "] ") + js::slice_units(task.at("title").as_string(), kMaxTitleUnits);
}

}

const char* default_message(Event event) {
	switch (event) {
	case Event::approach: return "🏠 家の近くに来たよね";
	case Event::arrive: return "🏠 おかえり、家に着いたね";
	case Event::depart: return "🚪 家出発したよね";
	}
	throw std::logic_error("unknown presence event");
}

std::string notice_text(const Rule& rule, const std::vector<Json>& tasks) {
	std::string text = rule.message.empty() ? default_message(rule.event) : rule.message;
	if (!rule.has_tasks) return text;
	if (tasks.empty()) return text + "\n(該当するタスクはありません)";
	text += "\n" + rule.name + " (" + std::to_string(tasks.size()) + " 件)";
	for (std::size_t at = 0; at < std::min(kMaxShownTasks, tasks.size()); ++at) text += "\n" + task_line(tasks[at]);
	if (tasks.size() > kMaxShownTasks) text += "\n…他 " + std::to_string(tasks.size() - kMaxShownTasks) + " 件";
	return text;
}

bool Outcome::is_sent() const {
	return std::ranges::any_of(results, &SendResult::is_ok);
}

Outcome send_rule(const NoticeDeps& deps, const Rule& rule, WhenEmpty when_empty, std::int64_t now_ms) {
	const std::vector<Json> tasks = rule.has_tasks ? deps.select_tasks(rule.filter, now_ms) : std::vector<Json>();
	const bool has_something = !rule.has_tasks || !tasks.empty() || rule.is_sent_when_empty || when_empty == WhenEmpty::send;
	if (!has_something) return { tasks.size(), {} };
	return { tasks.size(), send_to(rule.destinations, notice_text(rule, tasks), deps.senders) };
}

Outcome send_rule(const NoticeDeps& deps, const Rule& rule, std::int64_t now_ms, chains::Step& step) {
	const chains::Part selecting{ .name = "tasks", .failure = "actio-unavailable" };
	const chains::Part sending{ .name = "sends", .after = rule.has_tasks ? "tasks" : "", .effect = portus::UnitEffect::committed };
	if (rule.has_tasks) step.plan(selecting);
	step.plan(sending);
	std::vector<Json> tasks;
	if (rule.has_tasks) {
		step.run(selecting, [&](chains::Step& unit) {
			tasks = deps.select_tasks(rule.filter, now_ms);
			unit.result(Json::object({ { "count", tasks.size() } }));
		});
	}
	const std::string text = notice_text(rule, tasks);
	Outcome outcome{ tasks.size(), std::vector<SendResult>(rule.destinations.size()) };
	step.run(sending, [&](chains::Step& sends) {
		chains::side_by_side(rule.destinations.size(), rule.destinations.size(), [&](std::size_t i) {
			const Destination& to = rule.destinations[i];
			(void)sends.attempt({ .name = "destination", .key = to.is_line ? "line" : "discord." + to.channel, .effect = portus::UnitEffect::committed }, [&](chains::Step&) {
				const SendResult& result = outcome.results[i] = send_one(to, text, deps.senders);
				//届いたか分からないのは、返事を待てなかったときだけ
				const bool is_unknown = std::string_view(result.failure) == "unreachable";
				if (!result.is_ok) throw chains::Failure(result.failure, true, result.reason, is_unknown ? portus::UnitEffect::unknown : portus::UnitEffect::none);
			});
		});
		const auto sent = std::ranges::count_if(outcome.results, &SendResult::is_ok);
		if (sent == 0) throw chains::Failure("undelivered", true, "どこにも届きませんでした");
		sends.result(Json::object({ { "sent", sent } }));
	});
	return outcome;
}

void announce(const NoticeDeps& deps, Event event, std::int64_t now_ms) {
	for (const Rule& rule : load_rules(deps.database.with(settings::load))) {
		if (!rule.is_enabled || rule.event != event) continue;
		try {
			for (const SendResult& result : send_rule(deps, rule, WhenEmpty::follow_rule, now_ms).results) {
				if (!result.is_ok) deps.log.warn("[home-presence] rule " + rule.id + " → " + result.kind + ": " + result.reason);
			}
		} catch (const std::exception& error) {
			deps.log.warn("[home-presence] rule " + rule.id + " failed: " + error.what());
		}
	}
}

}
