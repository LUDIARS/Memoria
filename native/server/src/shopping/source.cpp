// Domain: shopping-search
#include "shopping/source.hpp"

namespace memoria::server::shopping {

using portus::Json;

namespace {

Json or_null(const auto& value) {
	return value ? Json(*value) : Json();
}

}

Json to_json(const Offer& offer) {
	return Json::object({
		{ "sourceId", offer.source_id }, { "sourceName", offer.source_name }, { "sourceKind", offer.source_kind },
		{ "title", offer.title }, { "url", offer.url }, { "priceYen", offer.price_yen },
		{ "shippingYen", or_null(offer.shipping.yen) }, { "totalYen", or_null(offer.total_yen()) }, { "shippingEvidence", offer.shipping.evidence },
		{ "saleLabel", or_null(offer.sale_label) }, { "observedAt", offer.observed_at },
	});
}

Json to_json(const std::vector<Offer>& offers) {
	Json out = Json::array();
	for (const Offer& offer : offers) out.push_back(to_json(offer));
	return out;
}

}
