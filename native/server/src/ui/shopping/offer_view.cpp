// Domain: web-frontend
#include "ui/shopping/offer_view.hpp"

#include <cmath>
#include <string>

#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::shopping_screen {

using portus::Json;

namespace {

std::string yen(const Json& value) {
	return grouped(std::floor(value.as_number() + 0.5)) + "円";
}

std::string shipping_text(const Json& shipping) {
	return shipping.is_null() ? "送料未確認 (最安の判定から外しています)" : "送料 " + yen(shipping);
}

Html offer_card(const Json& offer, bool is_winner) {
	const std::string& sale = offer.at("saleLabel").as_string();
	const Json& total = offer.at("totalYen");
	return html(R"(<article class="card offer {}"><p class="muted">{} {}{}</p><h3>{}</h3><p class="price">{}</p><p class="muted">商品 {} / {}</p></article>)",
		is_winner ? "winner" : "", offer.at("sourceName").as_string(), is_winner ? badge("最安", "good") : Html(), sale.empty() ? Html() : badge(sale, "busy"), outside_link(offer.at("url").as_string(), offer.at("title").as_string()),
		total.is_null() ? "総額未確定" : "総額 " + yen(total), yen(offer.at("priceYen")), shipping_text(offer.at("shippingYen")));
}

bool is_same_offer(const Json& one, const Json& other) {
	return one.at("sourceId") == other.at("sourceId") && one.at("url") == other.at("url") && one.at("totalYen") == other.at("totalYen");
}

Html failure_list(const Json& failures) {
	Html rows;
	for (const Json& failure : failures.items()) rows += html("<li><strong>{}</strong>: {}</li>", failure.at("sourceName").as_string(), failure.at("message").as_string());
	return rows.empty() ? rows : html(R"(<details class="failures"><summary>取得できなかった店 {} 件</summary><ul>{}</ul></details>)", failures.items().size(), rows);
}

}

Html search_result(const Json& found) {
	const Json& winner = found.at("winner");
	const Html answer = winner.is_null() ? html(R"(<p class="answer unsure">送料まで確かめられた候補が無いので、最安の店は言い切れません。</p>)")
		: html(R"(<p class="answer">「{}」は <strong>{}</strong> が、送料込み <strong>{}</strong> で最安です。</p>)", found.at("query").as_string(), winner.at("sourceName").as_string(), yen(winner.at("totalYen")));
	Html cards;
	for (const Json& offer : found.at("offers").items()) cards += offer_card(offer, !winner.is_null() && is_same_offer(offer, winner));
	return html(R"({}<p class="muted">{} 件を比べました。容量・個数・会員の条件・配送先で金額が変わることがあります。購入の画面の総額も確かめてください。</p>{}<div class="cards">{}</div>{})",
		answer, found.at("offers").items().size(), cards.empty() ? empty_note("当てはまる商品が見つかりませんでした。") : Html(), cards, failure_list(found.at("failures")));
}

Html today_deals(const Json& digest) {
	if (digest.is_null()) return empty_note("まだお買い得ニュースがありません。「今すぐ更新」で、チラシとセールを集めてください。");
	Html cards;
	for (const Json& offer : digest.at("items").items()) cards += offer_card(offer, false);
	return html(R"(<p class="muted">{} のお買い得 · {} に集めました</p>{}<div class="cards">{}</div>{})", calendar_day(digest.at("date").as_string()), date_time(digest.at("generatedAt")),
		cards.empty() ? empty_note("お買い得の品は見つかりませんでした。") : Html(), cards, failure_list(digest.at("failures")));
}

}
