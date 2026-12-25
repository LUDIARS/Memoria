// Domain: browsing-history
#include "domains/domain_jobs.hpp"

#include <exception>
#include <optional>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "domains/store.hpp"
#include "net/browser_page.hpp"
#include "net/web_url.hpp"

namespace memoria::server::domains {

using portus::Json;

namespace {

constexpr int kMaxResumed = 20;		//起動のたびに LLM を呼びすぎないため。残りは次の起動か、まとめて分類する口が拾う

const chains::Part kHomePage{ .name = "home-page", .failure = "page-unavailable" };
const chains::Part kDescribe{ .name = "describe", .failure = "llm-failed", .after = "home-page", .effect = portus::UnitEffect::committed };

//前の分類がある行を、途中までの結果で上書きしない
void save_failure(db::Database& db, const std::string& domain, std::string reason, const std::optional<HomePage>& home) {
	Patch patch;
	patch.status = "error";
	patch.error = std::move(reason);
	if (home && find(db, domain).at("description").is_null()) {
		patch.title = home->title;
		patch.description = home->description;
	}
	update(db, domain, patch);
}

//見に行って (look)、分類して書く (judge)。失敗と取り消しは、行に残してから投げ直す
template <class Look, class Judge>
void classify_row(const DomainDeps& deps, const std::string& domain, const chains::Step& step, Look look, Judge judge) {
	std::optional<HomePage> home;
	try {
		home = look();
		judge(*home);
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { save_failure(db, domain, (home ? "claude: " : "") + std::string(error.what()), home); });
		throw;
	} catch (const runtime::Stopped&) {
		if (step.is_cancelled()) deps.database.with([&](db::Database& db) { cancel_pending(db, domain); });		//次の起動で積み直さない
		throw;
	}
}

Patch judge_and_save(const DomainDeps& deps, const std::string& domain, const HomePage& home, const runtime::StopFlag& stop) {
	Patch patch = describe(domain, home, deps.llm, stop);
	deps.database.with([&](db::Database& db) { update(db, domain, patch); });
	return patch;
}

Json classify_in_units(const DomainDeps& deps, const std::string& domain, chains::Step& step) {
	step.plan(kHomePage);
	step.plan(kDescribe);
	const auto look = [&] {
		return step.run(kHomePage, [&](chains::Step& unit) {
			HomePage home = deps.visit(domain, unit.stop());
			unit.result(Json::object({ { "title", home.title }, { "httpStatus", home.status } }));
			return home;
		});
	};
	const auto judge = [&](const HomePage& home) {
		step.run(kDescribe, [&](chains::Step& unit) {
			const Patch patch = judge_and_save(deps, domain, home, unit.stop());
			unit.result(Json::object({ { "siteName", *patch.site_name }, { "kind", *patch.kind } }));
		});
	};
	classify_row(deps, domain, step, look, judge);
	return deps.database.with([&](db::Database& db) { return find(db, domain); });
}

void enqueue(const DomainDeps& deps, const std::string& domain, const chains::WorkPtr& work) {
	deps.queue.enqueue(Json::object({ { "kind", "domain" }, { "domain", domain }, { "title", domain } }), [deps, domain, work] {
		try {
			work->run([&](chains::Step& step) { return classify_in_units(deps, domain, step); });
		} catch (const std::exception&) {
			//開けないサイトは珍しくない。理由は行に残っているので、列の失敗には数えない
		}
	});
}

}

std::string domain_of(std::string_view url) {
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	return parsed ? portus::to_lower(parsed->hostname) : "";
}

void enqueue_new_domain(const DomainDeps& deps, const std::string& url) {
	const std::string domain = domain_of(url);
	if (net::is_own_host(domain)) return;
	const bool is_new = deps.database.with([&](db::Database& db) { return insert_pending(db, domain); });
	if (is_new) enqueue(deps, domain, deps.chains.open(kDomainLane, domain));
}

std::size_t enqueue_pending_domains(const DomainDeps& deps) {
	const std::vector<std::string> names = deps.database.with([](db::Database& db) { return list_pending(db, kMaxResumed); });
	for (const std::string& domain : names) enqueue(deps, domain, deps.chains.open(kDomainLane, domain));
	return names.size();
}

void enqueue_domain(const DomainDeps& deps, const std::string& domain) {
	enqueue_domain(deps, domain, deps.chains.open(kDomainLane, domain));
}

void enqueue_domain(const DomainDeps& deps, const std::string& domain, const chains::WorkPtr& work) {
	deps.database.with([&](db::Database& db) { insert_pending(db, domain); });
	enqueue(deps, domain, work);
}

bool classify_now(const DomainDeps& deps, const std::string& domain, const chains::Step& step) {
	deps.database.with([&](db::Database& db) { insert_pending(db, domain); });
	try {
		classify_row(deps, domain, step, [&] { return deps.visit(domain, step.stop()); }, [&](const HomePage& home) { (void)judge_and_save(deps, domain, home, step.stop()); });
		return true;
	} catch (const std::exception&) {
		return false;
	}
}

}
