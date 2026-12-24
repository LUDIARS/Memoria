// Domain: shopping-search
#pragma once
//店のページの HTML から、品と値段を拾う。JSON-LD (店が機械向けに書いた一覧) と、見た目の並びの両方を見る
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "shopping/source.hpp"

namespace memoria::server::shopping {

struct PageOrigin {
	std::string url;				//ページの番地。品の番地の元になる
	std::string observed_at;		//ISO の時刻
};

//query があれば、題名にその語を全部含むものだけ。最大 100 件
[[nodiscard]] std::vector<Offer> read_offers(std::string_view html, const Source& source, const PageOrigin& page, const std::optional<std::string>& query);

}
