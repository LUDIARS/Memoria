// Domain: shopping-search
#include "shopping/page_offers.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <utility>

#include <portus/json.hpp>
#include <portus/text.hpp>

#include "html/document.hpp"
#include "js/coerce.hpp"
#include "js/lower_case.hpp"
#include "js/nfkc.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"
#include "net/web_url.hpp"
#include "shopping/offer_text.hpp"

namespace memoria::server::shopping {

using html::Document;
using portus::Json;
using NodeId = Document::NodeId;

namespace {

constexpr std::size_t kMaxOffers = 100;
constexpr std::size_t kMaxTitleUnits = 240;
constexpr std::size_t kMaxTextUnits = 2000;
constexpr double kMaxYen = 100'000'000;
constexpr std::size_t kMaxJsonDepth = 256;

using Match = std::function<bool(NodeId)>;

class OfferReader {
public:
	OfferReader(std::string_view html, const Source& source, const PageOrigin& page)
		: document_(Document::parse(html)), source_(source), page_(page), base_(net::parse_web_url(page.url)) {}

	[[nodiscard]] std::vector<Offer> read() {
		read_json_ld();
		read_elements();
		return std::move(offers_);
	}

private:
	//CSS のセレクタの代わり
	[[nodiscard]] Match with_class(std::string_view name) const {
		return [this, name](NodeId id) { return document_.has_class(id, name); };
	}
	[[nodiscard]] Match with_attribute(std::string_view name) const {
		return [this, name](NodeId id) { return document_.attribute(id, name).has_value(); };
	}
	[[nodiscard]] Match with_value(std::string_view name, std::string_view value) const {
		return [this, name, value](NodeId id) { return document_.attribute(id, name) == value; };
	}
	[[nodiscard]] Match with_part(std::string_view name, std::string_view part) const {
		return [this, name, part](NodeId id) {
			const std::optional<std::string> value = document_.attribute(id, name);
			return value && value->find(part) != std::string::npos;
		};
	}
	[[nodiscard]] Match named(std::string_view name) const {
		return [this, name](NodeId id) { return document_.is_named(id, name); };
	}
	//outer も scope の中になければ当たらない
	[[nodiscard]] Match inside(NodeId scope, Match outer, Match inner) const {
		return [this, scope, outer = std::move(outer), inner = std::move(inner)](NodeId id) {
			if (!inner(id)) return false;
			for (NodeId parent = document_.parent_of(id); parent != Document::kNone && parent != scope; parent = document_.parent_of(parent)) {
				if (outer(parent)) return true;
			}
			return false;
		};
	}

	[[nodiscard]] std::string clean_text(NodeId id) const { return js::collapse_whitespace(document_.text(id)); }
	[[nodiscard]] std::string first_text(NodeId scope, const std::vector<Match>& matches) const;
	[[nodiscard]] std::string absolute_url(const std::optional<std::string>& written) const;

	void read_json_ld();
	void add_json_product(const Json& product);
	void read_elements();
	[[nodiscard]] std::vector<NodeId> candidates() const;
	void read_element(NodeId id);
	void add(const std::string& title, std::string url, double price_yen, Shipping shipping, std::optional<std::string> sale_label);

	Document document_;
	const Source& source_;
	const PageOrigin& page_;
	const std::optional<net::WebUrl> base_;
	std::vector<Offer> offers_;
};

void OfferReader::add(const std::string& title, std::string url, double price_yen, Shipping shipping, std::optional<std::string> sale_label) {
	std::string clean_title = js::slice_units(js::collapse_whitespace(title), kMaxTitleUnits);
	if (portus::utf16_length(clean_title) < 2 || !(price_yen > 0) || price_yen > kMaxYen) return;
	if (shipping.yen && !(*shipping.yen >= 0 && *shipping.yen <= kMaxYen)) shipping = {};
	offers_.push_back({
		.source_id = source_.id, .source_name = source_.name, .source_kind = source_.kind, .title = std::move(clean_title), .url = std::move(url),
		.price_yen = price_yen, .shipping = shipping, .sale_label = std::move(sale_label), .observed_at = page_.observed_at,
	});
}

//http(s) にならないものは、ページの番地にする
std::string OfferReader::absolute_url(const std::optional<std::string>& written) const {
	if (!written || written->empty() || !base_) return page_.url;
	const std::optional<net::WebUrl> url = net::resolve_web_url(*written, *base_);
	return url && net::is_http(*url) ? url->href() : page_.url;
}

bool is_product(const Json& value) {
	const Json& type = value.at("@type");
	return type == Json("Product") || std::ranges::any_of(type.items(), [](const Json& one) { return one == Json("Product"); });
}

void collect_products(const Json& value, std::vector<const Json*>& out) {
	for (const Json& item : value.items()) collect_products(item, out);
	if (!value.is_object()) return;
	if (is_product(value)) out.push_back(&value);
	for (const auto& [key, child] : value.members()) collect_products(child, out);
}

//JavaScript の a ?? b
const Json& either(const Json& first, const Json& second) {
	return first.is_null() ? second : first;
}

Shipping shipping_of_json(const Json& offer, const Source& source) {
	const Json& written = offer.at("shippingDetails");
	const Json& details = written.is_array() ? (written.items().empty() ? Json() : written.items().front()) : written;
	const Json& rate = details.at("shippingRate");
	const std::optional<double> yen = yen_of(either(either(rate.at("value"), rate.at("price")), rate));
	if (yen) return { yen, *yen == 0 ? "page_free" : "page_amount" };
	return shipping_of_source(source);
}

void OfferReader::add_json_product(const Json& product) {
	const auto add_offer = [&](const Json& offer) {
		const std::optional<double> price = yen_of(either(either(offer.at("price"), offer.at("lowPrice")), offer.at("highPrice")));
		if (!price) return;
		const Json& url = offer.at("url").is_string() ? offer.at("url") : product.at("url");
		add(product.at("name").as_string(), absolute_url(js::string_only(url)), *price, shipping_of_json(offer, source_),
			find_sale_label(js::collapse_whitespace(offer.at("description").as_string())));
	};
	const Json& offers = product.at("offers");
	if (!offers.is_array()) add_offer(offers);
	for (const Json& offer : offers.items()) add_offer(offer);
}

void OfferReader::read_json_ld() {
	const auto is_json_ld = [&](NodeId id) {
		return document_.is_named(id, "script") && document_.attribute(id, "type") == "application/ld+json";
	};
	std::vector<Json> blocks;
	for (const NodeId script : document_.find_all(is_json_ld)) {
		try {
			blocks.push_back(Json::parse(document_.text(script), kMaxJsonDepth));
		} catch (const portus::JsonError&) {
			continue;		//壊れたものはよくある。見た目の並びからも拾う
		}
	}
	std::vector<const Json*> products;
	for (const Json& block : blocks) collect_products(block, products);
	for (const Json* product : products) add_json_product(*product);
}

std::string OfferReader::first_text(NodeId scope, const std::vector<Match>& matches) const {
	for (const Match& is_wanted : matches) {
		const NodeId found = document_.find_in(scope, is_wanted);
		if (found == Document::kNone) continue;
		std::optional<std::string> written = document_.attribute(found, "content");
		if (!written) written = document_.attribute(found, "aria-label");
		std::string text = written ? js::collapse_whitespace(*written) : clean_text(found);
		if (!text.empty()) return text;
	}
	const NodeId image = document_.find_in(scope, [this](NodeId id) { return document_.is_named(id, "img") && document_.attribute(id, "alt"); });
	return image == Document::kNone ? "" : js::collapse_whitespace(document_.attribute(image, "alt").value_or(""));
}

std::vector<NodeId> OfferReader::candidates() const {
	constexpr std::size_t kMaxPerPattern = 300;
	constexpr std::size_t kMaxLinks = 500;
	std::vector<NodeId> out;
	std::set<NodeId> seen;
	const auto add_all = [&](const Match& matches) {
		const std::vector<NodeId> found = document_.find_all(matches);
		for (std::size_t i = 0; i < std::min(found.size(), kMaxPerPattern); ++i) {
			if (seen.insert(found[i]).second) out.push_back(found[i]);
		}
	};
	const auto is_yahoo_result = [this](NodeId id) {
		const NodeId parent = document_.parent_of(id);
		return document_.is_named(id, "div") && with_part("class", "SearchResult_SearchResultItem__")(id) && parent != Document::kNone
			&& document_.is_named(parent, "div") && with_value("data-result-type", "items")(parent);
	};
	add_all(is_yahoo_result);
	if (!out.empty()) return out;
	for (const Match& matches : {
		with_part("itemtype", "schema.org/Product"), with_part("itemtype", "Product"), with_attribute("data-asin"), with_attribute("data-product-id"), with_attribute("data-item-id"),
		with_class("front_item-info-area"), with_class("product-item"), with_class("searchresultitem"), with_class("searchresult_item"), with_class("product"), with_class("item"), named("article"),
	}) {
		add_all(matches);
	}
	if (!out.empty()) return out;

	const std::vector<NodeId> links = document_.find_all([this](NodeId id) { return document_.is_named(id, "a") && document_.attribute(id, "href"); });
	for (std::size_t i = 0; i < std::min(links.size(), kMaxLinks); ++i) {
		const NodeId parent = document_.parent_of(links[i]);
		if (parent != Document::kNone && !seen.contains(parent) && has_price(document_.text(parent))) {
			seen.insert(parent);
			out.push_back(parent);
		}
	}
	return out;
}

void OfferReader::read_element(NodeId id) {
	const std::string text = js::slice_units(clean_text(id), kMaxTextUnits);
	const std::string written_price = first_text(id, {
		with_class("products-slider__tax"),
		inside(id, [this](NodeId outer) { return document_.has_class(outer, "product-tax") && document_.has_class(outer, "price"); }, with_class("floor-tax")),
		with_value("itemprop", "price"), inside(id, with_class("a-price"), with_class("a-offscreen")), with_attribute("data-price"), with_part("class", "price"), with_part("class", "Price"),
	});
	std::optional<double> price = yen_in(written_price);
	if (!price) price = yen_in(text);
	if (!price) return;
	const std::string title = first_text(id, {
		with_class("cart-product__content-txt1"), with_class("product-item-link"), with_value("itemprop", "name"), with_part("class", "ItemTitle"), with_part("class", "itemTitle"),
		with_part("class", "productTitle"), with_part("class", "title"), with_part("class", "name"), named("h2"), named("h3"), named("h4"),
	});
	NodeId link = Document::kNone;
	for (const Match& matches : {
		with_class("product-item-link"), Match([this](NodeId a) { return document_.is_named(a, "a") && document_.has_class(a, "link"); }), with_value("itemprop", "url"),
		Match([this](NodeId a) { return document_.is_named(a, "a") && document_.attribute(a, "href"); }),
	}) {
		link = document_.find_in(id, matches);
		if (link != Document::kNone) break;
	}
	std::optional<std::string> address;
	if (link != Document::kNone) {
		address = document_.attribute(link, "content");
		if (!address) address = document_.attribute(link, "href");
	}
	add(title, absolute_url(address), *price, shipping_in_text(text, source_), find_sale_label(text));
}

void OfferReader::read_elements() {
	for (const NodeId id : candidates()) read_element(id);
}

std::string folded(std::string_view text) {
	return js::to_lower_case(js::nfkc(text));
}

std::string without_spaces(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const std::size_t space = js::whitespace_at(text, at);
		if (space == 0) out += text[at];
		at += std::max<std::size_t>(space, 1);
	}
	return out;
}

std::vector<std::string> words_of(std::string_view text) {
	std::vector<std::string> out;
	const std::string spaced = js::collapse_whitespace(text);
	for (std::size_t start = 0; start < spaced.size();) {
		const std::size_t end = std::min(spaced.find(' ', start), spaced.size());
		out.push_back(spaced.substr(start, end - start));
		start = end + 1;
	}
	return out;
}

}

std::vector<Offer> read_offers(std::string_view html, const Source& source, const PageOrigin& page, const std::optional<std::string>& query) {
	const std::vector<std::string> words = query ? words_of(folded(*query)) : std::vector<std::string>();
	std::vector<Offer> out;
	std::map<std::string, std::size_t> places;		//同じ品 (題名・値段・番地) の、out の中の場所
	for (Offer& offer : OfferReader(html, source, page).read()) {
		const std::string title = without_spaces(folded(offer.title));
		if (!std::ranges::all_of(words, [&](const std::string& word) { return title.find(word) != std::string::npos; })) continue;
		const auto [place, is_new] = places.try_emplace(title + "|" + Json(offer.price_yen).dump() + "|" + offer.url, out.size());
		if (is_new) out.push_back(std::move(offer));
		else if (!out[place->second].shipping.yen && offer.shipping.yen) out[place->second] = std::move(offer);		//送料の分かるほうを残す
	}
	if (out.size() > kMaxOffers) out.erase(out.begin() + static_cast<std::ptrdiff_t>(kMaxOffers), out.end());
	return out;
}

}
