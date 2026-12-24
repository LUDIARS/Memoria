// Domain: web-frontend
#include "ui/gifts/gift_views.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <set>
#include <string_view>
#include <vector>

#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/markdown.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui::gift_screen {

using portus::Json;

namespace {

constexpr std::size_t kPageSize = 50;
constexpr const char* kParts = "gift-summary gift-view";		//どれを押しても、まとめの数字が変わりうる
constexpr std::array kViews = std::to_array<Choice>({ { "gifts", "🎁 返礼品" }, { "wishes", "⭐ 気になる品" }, { "advice", "🤖 AI の提案" }, { "income", "🧮 年収と控除" } });
constexpr std::array kMarital = std::to_array<Choice>({ { "single", "なし" }, { "spouse_deduction", "あり (配偶者控除の対象)" } });

std::string at(const std::string& action) {
	return std::string(kPath) + action;
}

//選べる年: 記録のある年と、今年と、いま見ている年。新しい順
Html year_options(const Json& years, const std::string& chosen) {
	std::set<std::string, std::greater<>> all = { chosen, this_year() };
	for (const Json& year : years.items()) all.insert(plain(year));
	Html out;
	for (const std::string& year : all) out += html(R"(<option value="{}" {}>{} 年</option>)", year, selected(year == chosen), year);
	return out;
}

Html number_card(std::string_view label, const std::string& value) {
	return html(R"(<div><b>{}</b><span>{}</span></div>)", value, label);
}

std::string shipping(const Json& gift) {
	const std::string& from = gift.at("expected_ship_start").as_string();
	const std::string& to = gift.at("expected_ship_end").as_string();
	if (from.empty() && to.empty()) return "";
	return "発送の予定 " + from + (to.empty() ? "" : (from.empty() ? "" : " ") + std::string("〜 ") + to);
}

Html arrival(const Json& gift) {
	const std::string& arrived_at = gift.at("arrived_at").as_string();
	if (!arrived_at.empty()) return badge("✓ 届いた " + arrived_at, "good");
	return gift.at("expected_ship_start").as_string().empty() ? Html() : badge("まだ届いていない", "busy");
}

Html gift_row(const Json& gift) {
	const std::string id = plain(gift.at("id"));
	const std::string& product = gift.at("product_name").as_string();
	const bool has_arrived = !gift.at("arrived_at").as_string().empty();
	const std::string& category = gift.at("category").as_string();
	const std::string& donated_at = gift.at("donated_at").as_string();
	return html(R"(<li><div class="gift"><div><b>{}</b> <span class="muted">{}</span> {}<div class="muted">{} {}</div></div><span class="number">{}</span><span>{}</span><div class="actions">{}{}</div></div></li>)",
		outside_link(gift.at("source_url").as_string(), product), gift.at("municipality").as_string(), category.empty() ? Html() : badge(category), donated_at.empty() ? "" : donated_at + " に寄付", shipping(gift), yen(gift.at("amount_yen")), arrival(gift),
		action_button({ .action = at("/gifts/" + id + "/arrived"), .label = has_arrived ? "届いたのを取り消す" : "届いた", .style = "ghost small", .fields = { { "arrived", has_arrived ? "" : "1" } }, .part = kParts }),
		action_button({ .action = at("/gifts/" + id + "/delete"), .label = "削除", .style = "danger small", .question = "「" + product + "」の記録を削除しますか？", .part = kParts }));
}

Html new_gift_form(const GiftPlace& place) {
	Html fields = html(R"(<label class="field">自治体<input type="text" name="municipality" placeholder="○○市" required></label><label class="field">返礼品の名前<input type="text" name="product_name" placeholder="米 10kg" required></label>
<label class="field">寄付した額 (円)<input type="number" name="amount_yen" min="1" step="1" placeholder="10000" required></label><label class="field">分類<input type="text" name="category" placeholder="米・穀物"></label>)");
	fields += html(R"(<label class="field">年<input type="number" name="year" min="2008" max="2999" value="{}"></label><label class="field">寄付した日 (空なら今日)<input type="date" name="donated_at"></label>
<label class="field">発送の予定 (はじめ)<input type="date" name="expected_ship_start"></label><label class="field">発送の予定 (終わり)<input type="date" name="expected_ship_end"></label>)", place.year);
	return html(R"(<details class="new-gift"><summary class="button">＋ 返礼品を記録</summary><form class="foundation-form" method="post" action="{}" data-part="{}"><div class="fields">{}</div>
<p class="muted">発送の予定を入れておくと、時期になったら届いたかどうかを Discord で聞きます。</p><div class="actions"><button data-while="追加しています…">追加</button></div></form></details>)", Link(at("/gifts/add")), kParts, fields);
}

Html donation_chart(const Json& donations) {
	constexpr std::size_t kFewest = 2;		//1 点では線にならない
	if (donations.items().size() < kFewest) return {};
	std::vector<std::string> labels;
	Line line{ .name = "寄付", .values = {} };
	for (const Json& point : donations.items()) {
		labels.push_back(date_only(point.at("at")));
		line.values.emplace_back(point.at("value").as_number());
	}
	const std::vector<Line> lines = { line };
	return html(R"(<details class="donations"><summary>📈 記録した寄付の移り変わり</summary>{}</details>)", line_chart(labels, lines, " 円"));
}

Html wish_state(const std::string& status) {
	if (status == "watching") return badge("見ている", "busy");
	return status == "donated" ? badge("寄付した", "good") : badge("見送り");
}

Html wish_row(const Json& wish) {
	const std::string id = plain(wish.at("id"));
	const std::string& product = wish.at("product_name").as_string();
	const std::string& town = wish.at("municipality").as_string();
	const Json& amount = wish.at("amount_yen");
	Html actions;
	if (wish.at("status").as_string() == "watching") {
		actions = html(R"(<form class="toolbar" method="post" action="{}" data-part="{}"><input type="number" name="amount_yen" min="1" step="1" value="{}" placeholder="寄付した額・円" aria-label="寄付した額" required><button class="small">寄付した</button></form>{})",
			Link(at("/wishes/" + id + "/donated")), kParts, plain(amount), action_button({ .action = at("/wishes/" + id + "/dismiss"), .label = "見送る", .style = "ghost small", .part = kParts }));
	}
	actions += action_button({ .action = at("/wishes/" + id + "/delete"), .label = "削除", .style = "danger small", .question = "「" + product + "」を一覧から削除しますか？", .part = kParts });
	return html(R"(<li><div class="gift"><div><b>{}</b> <span class="muted">{}</span></div><span class="number">{}</span><span>{}</span><div class="actions">{}</div></div></li>)",
		outside_link(wish.at("url").as_string(), product), town.empty() ? "自治体は不明" : town, amount.as_number() > 0 ? yen(amount) : std::string(kNothing), wish_state(wish.at("status").as_string()), actions);
}

}

std::string yen(const Json& amount) {
	return grouped(amount.as_number()) + " 円";
}

Html summary_panel(const Json& summary, const GiftPlace& place) {
	Html links;
	for (const Choice& view : kViews) links += html(R"(<a class="{}" href="{}">{}</a>)", view.value == place.view ? "button" : "button ghost", Link(place.with_view(std::string(view.value)).address()), view.label);
	Html cards = number_card("控除の上限 (おおよそ)", yen(summary.at("limitYen")));
	cards += number_card(place.year + " 年に寄付した額", yen(summary.at("totalDonatedYen")));
	cards += number_card("残り (おおよそ)", yen(summary.at("remainingYen")));
	return html(R"(<section id="gift-summary" class="panel"><form class="toolbar" method="get" action="{}" data-auto data-part="gift-summary gift-view">{}<h2>🎁 ふるさと納税</h2><span class="grow"></span><select name="year" aria-label="年">{}</select></form>
<div class="gift-numbers">{}</div><div class="toolbar gift-views">{}</div></section>)", Link(kPath), hidden_field("view", place.view), year_options(summary.at("years"), place.year), cards, links);
}

Html gifts_panel(const Json& gifts, const Json& donations, const GiftPlace& place) {
	Html rows;
	for (const Json& gift : gifts.items()) rows += gift_row(gift);
	const Html nothing = rows.empty() ? empty_note(place.year + " 年の記録はまだありません。") : Html();
	return html(R"({}{}<ul class="rows gifts">{}</ul>{})", new_gift_form(place), nothing, rows, donation_chart(donations));
}

Html wishes_panel(const Json& wishes, const GiftPlace& place, std::size_t offset) {
	const Slice slice = slice_of(wishes, offset, kPageSize);
	Html rows;
	for (const Json& wish : slice.items) rows += wish_row(wish);
	const Html nothing = wishes.items().empty() ? empty_note("まだありません。") : Html();
	return html(R"(<p class="muted">Chrome 拡張を入れて、ふるさと納税のサイトで「気になるリストに追加」を押すと、ここに入ります。</p>{}<ul id="wishes" class="rows gifts">{}</ul>{})", nothing, rows,
		more_bar({ .list = "wishes", .next = with_query(place.address(), "offset", std::to_string(slice.end)), .shown = slice.end, .total = slice.total }));
}

Html advice_panel(const Json& suggestion, const GiftPlace& place) {
	const Html text = suggestion.is_null() ? empty_note("まだ提案はありません。") : html(R"(<p class="muted">{} の提案</p>{})", date_time(suggestion.at("created_at")), markdown(suggestion.at("body_md").as_string()));
	return html(R"(<section class="panel"><form class="actions" method="post" action="{}" data-part="gift-summary gift-view">{}<button data-while="考えています… 数十秒かかります">🤖 おすすめを聞く</button></form>
<p class="muted">押したときだけ、{} 年の記録・気になる品・残りの枠をもとに、AI が提案します。</p>{}</section>)", Link(at("/advice")), hidden_field("year", place.year), place.year, text);
}

Html income_panel(const Json& answer) {
	const Json& settings = answer.at("settings");
	const auto number = [&](const char* name, const char* label, const char* max, const char* step) {
		const Json& value = settings.at(name);
		return number_field({ .name = name, .label = label, .value = value.as_number() == 0 ? "" : plain(value), .min = "0", .max = max, .step = step, .placeholder = "0" });
	};
	Html fields = number("annual_income_yen", "年収 (円)", "9999999999", "1");
	fields += html(R"(<label class="field">配偶者控除<select name="marital_status">{}</select></label>)", choices(kMarital, settings.at("marital_status").as_string()));
	fields += number("dependents_general", "扶養している家族 (人。19〜22 歳を除く)", "20", "1");
	fields += number("dependents_specific", "扶養している 19〜22 歳の家族 (人)", "20", "1");
	fields += number("social_insurance_rate", "社会保険料の割合 (0.15 = 15%)", "0.3", "any");
	fields += number("other_deductions_yen", "そのほかの控除 (円)", "9999999999", "1");
	return html(R"({}<p class="muted">{}</p>)", setting_form({ .id = "income", .title = "🧮 年収と家族", .action = at("/income"), .part = kParts, .fields = html(R"(<div class="fields">{}</div>)", fields) }), answer.at("limit").at("note").as_string());
}

}
