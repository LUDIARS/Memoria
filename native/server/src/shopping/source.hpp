// Domain: shopping-search
#pragma once
//買い物の設定の 1 件 (チラシ・通販・セールのページ) と、そこで見つけた品
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::shopping {

struct Source {
	std::string id;
	std::string name;
	std::string kind;							//flyer・online・sale
	std::string page_url;
	std::optional<std::string> search_url;		//{query} を含む。無ければ page_url の中から探す
	std::string shipping_mode;					//page・free・in_store・flat
	std::optional<double> flat_shipping_yen;
};

//送料と、それがどこから分かったか
struct Shipping {
	std::optional<double> yen;
	const char* evidence = "unknown";
};

struct Offer {
	std::string source_id;
	std::string source_name;
	std::string source_kind;
	std::string title;
	std::string url;
	double price_yen = 0;
	Shipping shipping;
	std::optional<std::string> sale_label;
	std::string observed_at;

	[[nodiscard]] std::optional<double> total_yen() const { return shipping.yen ? std::optional(price_yen + *shipping.yen) : std::nullopt; }
};

//画面と DB の形
[[nodiscard]] portus::Json to_json(const Offer& offer);
[[nodiscard]] portus::Json to_json(const std::vector<Offer>& offers);

}
