// Domain: browsing-history
#pragma once
//ドメインの分類を待ち行列で行う (server/lib/queues.ts の maybeQueueDomain と、server/routes/domain.ts の作り直し)
#include <functional>
#include <string>
#include <string_view>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "domains/classify.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"

namespace memoria::server::domains {

struct DomainDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	chains::Ledger& chains;
	std::function<HomePage(const std::string& domain, const runtime::StopFlag& stop)> visit = [](const std::string& domain, const runtime::StopFlag& stop) { return domains::visit(domain, stop); };
};

//同時に進める数を数える組。対象はドメイン
inline constexpr const char* kDomainLane = "domain-classify";

//new URL(url).hostname。URL として読めなければ空
[[nodiscard]] std::string domain_of(std::string_view url);

//行がもうあるもの、URL として読めないもの、この端末のページは積まない
void enqueue_new_domain(const DomainDeps& deps, const std::string& url);
//前に終わったときに分類待ちだったものを、新しい順に積み直して、その数を返す
std::size_t enqueue_pending_domains(const DomainDeps& deps);
//頼まれた分類。もう行があっても、やり直す。行が無ければ作る
void enqueue_domain(const DomainDeps& deps, const std::string& domain);
void enqueue_domain(const DomainDeps& deps, const std::string& domain, const chains::WorkPtr& work);
//閲覧の記録から拾ったもの。行が無ければ、初めて見たものとして積む
void enqueue_visited_domain(const DomainDeps& deps, const std::string& domain);

//列を通さず、この糸で分類して書く。行が無ければ作る。取れなかったか、LLM の失敗なら false (理由は行に残る)
[[nodiscard]] bool classify_now(const DomainDeps& deps, const std::string& domain, const chains::Step& step);

}
