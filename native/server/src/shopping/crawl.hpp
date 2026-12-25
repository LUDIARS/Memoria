// Domain: shopping-search
#pragma once
//店のページを取りに行って、品を集める
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "net/public_hop.hpp"
#include "runtime/stop.hpp"
#include "shopping/source.hpp"

namespace memoria::server::shopping {

//1 店のページから拾う。query があれば、店の検索のページから探す。失敗は std::exception、停止は runtime::Stopped
[[nodiscard]] std::vector<Offer> crawl_source(const Source& source, const std::optional<std::string>& query, const runtime::StopFlag& stop, const net::PublicNetwork& network = {});

struct Crawled {
	std::vector<Offer> offers;		//店の順
	portus::Json failures;			//[{ sourceId, sourceName, message }]
};

//step の下に、店ごとの単位を足して進める。同時に取りに行くのは 4 店まで。1 店の失敗は failures に入れて、ほかの店は続ける
[[nodiscard]] Crawled crawl_sources(const std::vector<Source>& sources, std::size_t max_per_source, const std::optional<std::string>& query, chains::Step& step, const net::PublicNetwork& network = {});

//チェーンの封筒に入るだけの品。入らない分は、後ろから落とす
[[nodiscard]] portus::Json fitting(const portus::Json& offers);

//送料込みの安い順。送料の分からないものは後ろで、値段の順
[[nodiscard]] bool is_cheaper(const Offer& left, const Offer& right);

}
