// Domain: concordia-integration
#include "repo_watch/refresher.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>

#include "chains/side_by_side.hpp"
#include "js/coerce.hpp"
#include "repo_watch/store.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::repo_watch {

using portus::Json;

namespace {

constexpr double kItemsOnCard = 5;
constexpr std::size_t kReposAtOnce = 4;
constexpr std::size_t kMostRepos = 200;			//1 つのチェーンに入る単位の数に収める
constexpr std::size_t kMostDetailed = 36;		//これより多ければ、リポの中の単位は見せない
constexpr std::chrono::milliseconds kBetweenRepos{ 200 };		//GitHub の利用制限に当たらないように

const chains::Part kSave{ .name = "save", .failure = "storage-failed", .effect = portus::UnitEffect::committed };

Json item_only(const Json& shown) {
	return Json::object({ { "item", shown } });
}

//リポを読めなかった。理由は、控えの fetch_error にある
void check_found(const Json& row, const Summary& summary) {
	if (summary.is_found) return;
	const std::string& reason = summary.columns.at("fetch_error").as_string();
	if (!is_on_github(row)) throw chains::Failure("unsupported-provider", false, reason, portus::UnitEffect::committed);
	throw chains::Failure("repo-unreadable", true, reason, portus::UnitEffect::committed);
}

//始める間を空ける
//Thread-safety: thread-safe
class Pace {
public:
	void wait(const runtime::StopFlag& stop) {
		const std::lock_guard lock(mutex_);
		if (!std::exchange(is_first_, false)) runtime::wait_for(kBetweenRepos, stop);
	}

private:
	std::mutex mutex_;
	bool is_first_ = true;
};

}

bool is_on_github(const Json& row) {
	return row.at("provider").as_string() == "github";
}

std::string slug_of(const Json& row) {
	return Repo{ row.at("owner").as_string(), row.at("name").as_string() }.slug();
}

std::string unsupported(const Json& row) {
	return "未対応の provider: " + row.at("provider").as_string();
}

Json card(db::Database& db, Json row) {
	row.set("items", items_of(db, row.at("id").as_number(), kItemsOnCard));
	return row;
}

std::string Refresher::token() const {
	std::string saved = database_->with(saved_github_token);
	return saved.empty() ? env_("MEMORIA_GH_TOKEN").value_or("") : saved;
}

github::ApiClient Refresher::client(runtime::StopFlag stop) const {
	return { .base = github::api_base(env_), .token = token(), .user_agent = "Memoria-repo-watch", .stop = std::move(stop) };
}

Refresher::Refreshed Refresher::refresh_row(const Json& row, chains::Step& step) const {
	Summary summary;
	if (is_on_github(row)) summary = fetch_summary(client(step.stop()), slug_of(row), step);
	else summary.columns.set("fetch_error", unsupported(row));
	const double id = row.at("id").as_number();
	Json shown = database_->with([&](db::Database& db) {
		save_summary(db, id, summary);
		const Json updated = find(db, id);
		return card(db, updated.is_null() ? row : updated);
	});
	return { std::move(shown), std::move(summary) };
}

Json Refresher::refresh_rows(const Json& rows, std::size_t at_once, chains::Step& step) const {
	const Json::Array& repos = rows.items();
	const auto part_of = [](const Json& row) {
		return chains::Part{ .name = "repo-refresh", .key = js::to_string(row.at("id")), .is_required = false, .failure = "storage-failed", .effect = portus::UnitEffect::committed };
	};
	for (const Json& row : repos) step.plan(part_of(row));
	Pace pace;
	std::atomic<bool> is_rate_limited = false;
	std::atomic<int> failed = 0;
	chains::side_by_side(repos.size(), at_once, [&](std::size_t i) {
		const Json& row = repos[i];
		if (!is_rate_limited) pace.wait(step.stop());
		const auto refresh_one = [&](chains::Step& unit) {
			//前の中身を残して、次の取り直しに任せる
			if (is_rate_limited) throw chains::Failure("rate-limited", true, "GitHub の利用の制限に当たりました");
			Refreshed done;
			if (repos.size() <= kMostDetailed) done = refresh_row(row, unit);
			else (void)unit.run_unseen([&](chains::Step& hidden) { done = refresh_row(row, hidden); return Json(); });
			if (done.summary.is_rate_limited) is_rate_limited = true;
			unit.result(item_only(done.card));
			check_found(row, done.summary);
		};
		if (step.attempt(part_of(row), refresh_one)) ++failed;
	});
	const int problems = failed;
	return Json::object({ { "updated", static_cast<int>(repos.size()) - problems }, { "failed", problems } });
}

Json Refresher::refresh(const Json& row) const {
	Json shown;
	try {
		(void)chains_->run_here(kLane, js::to_string(row.at("id")), [&](chains::Step& step) {
			const Refreshed done = refresh_row(row, step);
			shown = done.card;
			check_found(row, done.summary);
			return item_only(shown);
		});
	} catch (const chains::Failure&) {
		//理由は shown の fetch_error にある
	}
	return shown;
}

void Refresher::refresh_all() const {
	const Json rows = database_->with(list);
	(void)chains_->run_here(kAllLane, kAllTarget, [&](chains::Step& step) { return refresh_rows(rows, 1, step); });
}

void Refresher::start_add(const Repo& repo, const chains::WorkPtr& work) const {
	chains_->run_in_background(work, [self = *this, repo](chains::Step& step) {
		const Json row = step.run(kSave, [&](chains::Step& unit) {
			const Json added = self.database_->with([&](db::Database& db) {
				const std::optional<std::int64_t> id = add(db, repo);
				return id ? card(db, find(db, static_cast<double>(*id))) : Json();
			});
			if (added.is_null()) throw chains::Failure("duplicate", false, "登録済みです: " + repo.slug());
			unit.result(item_only(added));
			return added;
		});
		return item_only(self.refresh_row(row, step).card);		//GitHub に届かなくても、登録はできている
	});
}

void Refresher::start_refresh(const Json& row, const chains::WorkPtr& work) const {
	chains_->run_in_background(work, [self = *this, row](chains::Step& step) {
		const Refreshed done = self.refresh_row(row, step);
		check_found(row, done.summary);
		return item_only(done.card);
	});
}

void Refresher::start_refresh_all(const chains::WorkPtr& work) const {
	chains_->run_in_background(work, [self = *this](chains::Step& step) {
		const Json rows = self.database_->with([](db::Database& db) { return stalest(db, kMostRepos); });
		return self.refresh_rows(rows, kReposAtOnce, step);
	});
}

}
