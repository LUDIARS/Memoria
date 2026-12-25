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

//頼まれてやり直す分類は、失敗しても行の中身に触らない。初めて見たドメインは、ページから読めた所までを残す
enum class Round { first, again };

//home は、LLM だけが失敗したときの、ページから読めたもの
void save_failure(db::Database& db, const std::string& domain, std::string reason, const std::optional<HomePage>& home) {
	Patch patch;
	patch.status = "error";
	patch.error = std::move(reason);
	if (home) {
		patch.title = home->title;
		patch.description = home->description;
	}
	update(db, domain, patch);
}

//行が無ければ作る
Round add_row(const DomainDeps& deps, const std::string& domain) {
	return deps.database.with([&](db::Database& db) { return insert_pending(db, domain); }) ? Round::first : Round::again;
}

//見に行って、分類して書く。失敗と取り消しは、行に残してから投げ直す
Json classify_in_units(const DomainDeps& deps, const std::string& domain, Round round, chains::Step& step) {
	step.plan(kHomePage);
	step.plan(kDescribe);
	std::optional<HomePage> home;
	try {
		home = step.run(kHomePage, [&](chains::Step& unit) {
			HomePage page = deps.visit(domain, unit.stop());
			unit.result(Json::object({ { "title", page.title }, { "httpStatus", page.status } }));
			return page;
		});
		step.run(kDescribe, [&](chains::Step& unit) {
			const Patch patch = describe(domain, *home, deps.llm, unit.stop());
			deps.database.with([&](db::Database& db) { update(db, domain, patch); });
			unit.result(Json::object({ { "siteName", *patch.site_name }, { "kind", *patch.kind } }));
		});
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { save_failure(db, domain, (home ? "claude: " : "") + std::string(error.what()), round == Round::first ? home : std::nullopt); });
		throw;
	} catch (const runtime::Stopped&) {
		if (step.is_cancelled()) deps.database.with([&](db::Database& db) { cancel_pending(db, domain); });		//次の起動で積み直さない
		throw;
	}
	return deps.database.with([&](db::Database& db) { return find(db, domain); });
}

void enqueue(const DomainDeps& deps, const std::string& domain, Round round, const chains::WorkPtr& work) {
	deps.queue.enqueue(Json::object({ { "kind", "domain" }, { "domain", domain }, { "title", domain } }), [deps, domain, round, work] {
		try {
			work->run([&](chains::Step& step) { return classify_in_units(deps, domain, round, step); });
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
	if (is_new) enqueue(deps, domain, Round::first, deps.chains.open(kDomainLane, domain));
}

std::size_t enqueue_pending_domains(const DomainDeps& deps) {
	const std::vector<std::string> names = deps.database.with([](db::Database& db) { return list_pending(db, kMaxResumed); });
	for (const std::string& domain : names) enqueue(deps, domain, Round::first, deps.chains.open(kDomainLane, domain));
	return names.size();
}

void enqueue_domain(const DomainDeps& deps, const std::string& domain) {
	enqueue_domain(deps, domain, deps.chains.open(kDomainLane, domain));
}

void enqueue_domain(const DomainDeps& deps, const std::string& domain, const chains::WorkPtr& work) {
	deps.database.with([&](db::Database& db) { insert_pending(db, domain); });
	enqueue(deps, domain, Round::again, work);
}

void enqueue_visited_domain(const DomainDeps& deps, const std::string& domain) {
	enqueue(deps, domain, add_row(deps, domain), deps.chains.open(kDomainLane, domain));
}

bool classify_now(const DomainDeps& deps, const std::string& domain, const chains::Step& step) {
	const Round round = add_row(deps, domain);
	try {
		(void)step.run_unseen([&](chains::Step& unseen) { return classify_in_units(deps, domain, round, unseen); });
		return true;
	} catch (const std::exception&) {
		return false;
	}
}

}
