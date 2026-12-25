// Domain: browsing-history
#pragma once
//閲覧の記録にあるドメインを、まとめて分類する
#include <cstddef>
#include <string>
#include <vector>

#include "domains/domain_jobs.hpp"

namespace memoria::server::domains {

struct VisitedDomains {
	std::size_t urls = 0;
	std::size_t unique = 0;
	std::size_t known = 0;		//もう分類してあるか、列で待っているので飛ばす
	std::size_t own = 0;		//この端末のページなので飛ばす
	std::vector<std::string> to_classify;
};
//分類待ちのまま残ったものも拾う。force なら、もう分類したものもやり直す
[[nodiscard]] VisitedDomains visited_domains(const DomainDeps& deps, bool force);

//同時に進める数を数える組。全体で 1 つなので、対象も 1 つ
inline constexpr const char* kSweepLane = "domain-sweep";
inline constexpr const char* kSweepTarget = "all";

//裏で、列とは別に、1 度に 200 件まで分類する
void start_sweep(const DomainDeps& deps, bool force, const chains::WorkPtr& work);

}
