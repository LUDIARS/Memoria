// Domain: usage-trends
#pragma once
//閲覧の記録の傾向: よく見るドメイン (ブックマークしたかどうかは問わない)
#include <cstdint>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::trends {

struct VisitedPage {
	std::string url;
	double visits = 0;
	std::string last_seen_at;
};

[[nodiscard]] std::vector<VisitedPage> visited_pages(db::Database& db, double days);

//{ domain, visits, urls, last_seen_at } の上位 12
[[nodiscard]] portus::Json visited_domains(const std::vector<VisitedPage>& pages);

}
