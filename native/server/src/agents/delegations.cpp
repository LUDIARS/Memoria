// Domain: ai-hub
#include "agents/delegations.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "agents/store.hpp"
#include "js/date_parse.hpp"
#include "js/text.hpp"

namespace memoria::server::agents {

using portus::Json;

namespace {

constexpr std::size_t kMaxSummaryUnits = 600;
constexpr const char* kWaitingForConcordia = "Concordia につながるのを待っています";
constexpr const char* kAlreadyHandedOver = "もう受け手に渡してあるので、Memoria からは止められません。Concordia の画面で止めてください";

std::string now_text() {
	return js::iso_string(static_cast<double>(portus::now_ms()));
}

//画面に出す文。理由と結果は、相手が書いた文のまま続ける。失敗では、理由と結果に同じ文が入って来るので、一度だけ出す
std::string describe(const Delegation& delegation, const OutlookView& outlook) {
	std::string text(outlook.text);
	const std::string summary = delegation.summary == delegation.reason ? "" : delegation.summary;
	for (const std::string* more : { &delegation.reason, &summary, &delegation.result_url }) {
		if (!more->empty()) text += (text.empty() ? "" : "\n") + *more;
	}
	return text;
}

//頼みが断られた理由。やり直しても変わらないもの
std::string describe(const DelegationRefusal& refusal, const Submission& submission) {
	switch (refusal.code) {
	case kProjectUnregistered: return "「" + submission.project + "」は Concordia に登録されていません。Memoria のプロジェクトの名前を、Concordia の登録名にそろえてください";
	case kConcordiaUnauthenticated:
	case kConcordiaForbidden: return "Concordia が、Memoria からの頼みを受け付けない設定になっています。Cernere の登録を見直してください";
	case kDelegationConflict: return "同じ番号で、違う中身の頼みがもう出ています。Concordia の画面で確かめてください";
	case kDelegationNotFound: return "Concordia に、この委託が見つかりません";
	default: return "Concordia に断られました: " + refusal.message;
	}
}

}

Delegations::Delegations(DelegationDeps deps) : deps_(std::move(deps)), thread_([this] { run(); }) {}

Delegations::~Delegations() {
	stop();
}

void Delegations::stop() {
	{
		const std::lock_guard lock(mutex_);
		is_stopping_ = true;
	}
	has_work_.notify_all();
	//答えを待っている糸が、すぐ戻れるように
	deps_.api->stop();
	if (thread_.joinable()) thread_.join();
}

Json Delegations::start(const Json& task, const Json& project) {
	const std::string body = delegation_body(task, project);
	const RunLog log(deps_.data_dir);
	Json row = deps_.database.with([&](db::Database& db) {
		const std::int64_t id = add_run(db, Json::object({
			{ "task_id", task.at("id") }, { "project_id", project.at("id") }, { "agent", "concordia" }, { "model", Json() }, { "prompt", body }, { "log_path", log.name() }, { "mode", "delegation" },
		}));
		update_run(db, id, Json::object({ { "summary", kWaitingForConcordia } }));
		return find_run(db, static_cast<double>(id));
	});
	const auto run_id = static_cast<std::int64_t>(row.at("id").as_number());
	Followed followed{ .submission = submission_of(row), .log_name = log.name() };
	write_log(followed, "# mode: delegation\n# project: " + followed.submission.project + "\n# started: " + now_text() + "\n\n----- prompt -----\n" + body + "\n----- events -----\n");
	note("task_updated", "[AI委託/Concordia] " + followed.submission.title, run_id);
	follow(run_id, std::move(followed));
	return row;
}

std::size_t Delegations::resume() {
	const Json rows = deps_.database.with(unfinished_delegations);
	for (const Json& row : rows.items()) {
		//番号を控える前に落ちたのなら、頼みは届いていたかもしれない。同じ頼みを送り直せば、同じ委託が返る
		follow(static_cast<std::int64_t>(row.at("id").as_number()), {
			.submission = submission_of(row), .log_name = row.at("log_path").as_string(), .delegation_id = row.at("concordia_session_id").as_string(), .may_have_arrived = true,
		});
	}
	return rows.items().size();
}

bool Delegations::cancel(std::int64_t run_id) {
	{
		const std::lock_guard lock(mutex_);
		if (is_stopping_ || !followed_.contains(run_id)) return false;
		tasks_.emplace_back([this, run_id] {
			Followed* followed = find(run_id);
			if (!followed) return;
			followed->is_withdrawing = true;
			followed->due = Clock::time_point::min();
		});
	}
	has_work_.notify_all();
	return true;
}

bool Delegations::is_following(std::int64_t run_id) {
	const std::lock_guard lock(mutex_);
	return followed_.contains(run_id);
}

void Delegations::follow(std::int64_t run_id, Followed followed) {
	{
		const std::lock_guard lock(mutex_);
		followed_.insert_or_assign(run_id, std::move(followed));
	}
	has_work_.notify_all();
}

void Delegations::post(Task task) {
	{
		const std::lock_guard lock(mutex_);
		if (is_stopping_) return;
		tasks_.push_back(std::move(task));
	}
	has_work_.notify_all();
}

Delegations::Followed* Delegations::find(std::int64_t run_id) {
	const std::lock_guard lock(mutex_);
	const auto found = followed_.find(run_id);
	return found == followed_.end() ? nullptr : &found->second;		//消すのはこの糸だけなので、鍵の外でも使える
}

void Delegations::run() {
	std::unique_lock lock(mutex_);
	while (!is_stopping_) {
		Task work;
		if (!tasks_.empty()) {
			work = std::move(tasks_.front());
			tasks_.pop_front();
		} else {
			const auto next = std::ranges::min_element(followed_, {}, [](const auto& entry) { return entry.second.due; });
			if (next == followed_.end() || next->second.due == Clock::time_point::max()) {
				has_work_.wait(lock);
				continue;
			}
			if (next->second.due > Clock::now()) {
				has_work_.wait_until(lock, next->second.due);
				continue;
			}
			work = [this, run_id = next->first] { advance(run_id); };
		}
		lock.unlock();
		try {
			work();
		} catch (const std::exception& error) {
			deps_.log.error(std::string("[agent] delegation: ") + error.what());
		}
		lock.lock();
	}
}

void Delegations::advance(std::int64_t run_id) {
	Followed& followed = *find(run_id);
	retry_later(followed);		//途中で例外が出ても、続けて回らないように、先に延ばしておく
	if (followed.is_withdrawing && !followed.may_have_arrived) return settle(run_id, "cancelled", "頼む前に取りやめました");
	if (followed.delegation_id.empty()) return submit(run_id, followed);
	if (followed.is_withdrawing) return withdraw(run_id, followed);
	watch(run_id, followed);
}

void Delegations::retry_later(Followed& followed) const {
	followed.retry = followed.retry.count() == 0 ? deps_.first_retry : std::min(followed.retry * 2, deps_.longest_retry);
	followed.due = Clock::now() + followed.retry;
}

void Delegations::submit(std::int64_t run_id, Followed& followed) {
	const DelegationAnswer answer = deps_.api->submit(followed.submission);
	if (answer.delegation) {
		followed.may_have_arrived = true;
		followed.delegation_id = answer.delegation->id;
		followed.due = Clock::time_point::min();
		deps_.database.with([&](db::Database& db) { update_run(db, run_id, Json::object({ { "concordia_session_id", followed.delegation_id } })); });
		write_log(followed, "submitted: " + followed.delegation_id);
		return accept(run_id, *answer.delegation);
	}
	followed.may_have_arrived = followed.may_have_arrived || (!answer.refusal && answer.may_have_arrived);
	if (answer.refusal && !answer.refusal->is_retryable) return settle(run_id, "failed", describe(*answer.refusal, followed.submission));
	tell(run_id, followed, std::string(kWaitingForConcordia) + "\n" + (answer.refusal ? answer.refusal->message : answer.failure));
}

void Delegations::withdraw(std::int64_t run_id, Followed& followed) {
	const DelegationAnswer answer = deps_.api->withdraw(followed.delegation_id);
	if (answer.delegation) {
		followed.is_withdrawing = false;
		followed.due = Clock::time_point::min();
		accept(run_id, *answer.delegation);
		if (Followed* still = find(run_id); still && !answer.is_withdrawn) tell(run_id, *still, kAlreadyHandedOver);
		return;
	}
	if (answer.refusal && answer.refusal->code == kDelegationNotFound) return settle(run_id, "failed", describe(*answer.refusal, followed.submission));
	if (answer.refusal && !answer.refusal->is_retryable) {
		followed.is_withdrawing = false;
		followed.due = Clock::time_point::min();
		tell(run_id, followed, describe(*answer.refusal, followed.submission));
	}
}

void Delegations::watch(std::int64_t run_id, Followed& followed) {
	if (followed.is_watched) {
		followed.due = Clock::time_point::max();
		return;
	}
	followed.is_watched = true;
	const std::uint64_t turn = ++followed.turn;
	followed.due = Clock::time_point::max();
	followed.watch = deps_.api->watch(followed.delegation_id, {
		.changed = [this, run_id](const Delegation& delegation) { post([this, run_id, delegation] { if (find(run_id)) accept(run_id, delegation); }); },
		.ended = [this, run_id, turn](const std::optional<DelegationRefusal>& refusal) { post([this, run_id, turn, refusal] { on_watch_ended(run_id, turn, refusal); }); },
	});
}

void Delegations::on_watch_ended(std::int64_t run_id, std::uint64_t turn, const std::optional<DelegationRefusal>& refusal) {
	Followed* followed = find(run_id);
	if (!followed || followed->turn != turn) return;
	if (refusal && refusal->code == kDelegationNotFound) return settle(run_id, "failed", describe(*refusal, followed->submission));
	followed->is_watched = false;
	retry_later(*followed);
}

void Delegations::accept(std::int64_t run_id, const Delegation& delegation) {
	Followed& followed = *find(run_id);
	if (delegation.id != followed.delegation_id || followed.seen == delegation) return;
	followed.seen = delegation;
	followed.retry = std::chrono::milliseconds(0);
	const OutlookView outlook = outlook_of(delegation.state);
	const std::string text = describe(delegation, outlook);
	write_log(followed, delegation.state + (text.empty() ? "" : ": " + text));
	if (outlook.is_over) return settle(run_id, outlook.status, text);
	deps_.database.with([&](db::Database& db) { update_run(db, run_id, Json::object({ { "status", outlook.status }, { "summary", js::slice_units(text, kMaxSummaryUnits) } })); });
}

void Delegations::settle(std::int64_t run_id, std::string_view status, const std::string& summary) {
	const Followed& followed = *find(run_id);
	const std::string title = followed.submission.title;
	write_log(followed, "finished: " + std::string(status) + (followed.seen ? "" : ": " + summary));
	deps_.database.with([&](db::Database& db) {
		update_run(db, run_id, Json::object({ { "status", status }, { "finished_at", now_text() }, { "summary", js::slice_units(summary, kMaxSummaryUnits) } }));
	});
	if (followed.is_watched) deps_.api->forget(followed.watch);
	{
		const std::lock_guard lock(mutex_);
		followed_.erase(run_id);
	}
	const bool is_done = status == "done";
	note(is_done ? "task_done" : "task_updated", (is_done ? "[AI実装完了] " : status == "cancelled" ? "[AI実装中止] " : "[AI実装失敗] ") + title, run_id);
}

void Delegations::tell(std::int64_t run_id, const Followed& followed, const std::string& text) {
	const std::string summary = js::slice_units(text, kMaxSummaryUnits);
	const bool is_new = deps_.database.with([&](db::Database& db) {
		if (find_run(db, static_cast<double>(run_id)).at("summary").as_string() == summary) return false;
		update_run(db, run_id, Json::object({ { "summary", summary } }));
		return true;
	});
	if (is_new) write_log(followed, text);
}

void Delegations::write_log(const Followed& followed, const std::string& text) const {
	RunLog(deps_.data_dir, followed.log_name).write(text.starts_with('#') ? text : "[" + now_text() + "] " + text + "\n");
}

void Delegations::note(const std::string& kind, const std::string& content, std::int64_t run_id) {
	deps_.database.with([&](db::Database& db) {
		deps_.record(db, { .kind = kind, .occurred_at = now_text(), .source = std::nullopt, .ref_id = std::nullopt, .content = content, .metadata = Json::object({ { "agent_run_id", run_id }, { "mode", "delegation" } }) });
	});
}

}
