// Domain: web-frontend
#include "ui/shopping/shop_settings_view.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/source_settings/source_config.hpp"

namespace memoria::server::ui::shopping_screen {

using portus::Json;
using source_settings::kNewSource;

namespace {

constexpr std::array kKinds = std::to_array<Choice>({ { "flyer", "店頭チラシ" }, { "online", "ネットスーパー" }, { "sale", "通販セール" } });
constexpr std::array kShippingModes = std::to_array<Choice>({ { "page", "ページから読む" }, { "in_store", "店頭 (0円)" }, { "free", "いつも無料" }, { "flat", "決まった額" } });

std::string_view kind_name(std::string_view kind) {
	const auto found = std::ranges::find(kKinds, kind, &Choice::value);
	return found == kKinds.end() ? kind : found->label;
}

//始めから入っているが、配送先に合わせて直すまで使えない店
Html setup_note(std::string_view id) {
	if (id == "aeon-netsuper") {
		return html(R"(<p class="caution">始めは休みにしてあります。配送先を受け持つ店の URL と、それに <code>{}</code> を付けた検索の URL を入れてから使ってください。</p>)", "search/?q={query}");
	}
	if (id == "maruetsu-online-delivery") {
		return html(R"(<p class="caution">始めは休みにしてあります。公開の見学用の店の価格なので、出ている店と配送先を受け持つ店が同じときだけ使ってください。送料は注文の条件で変わるので、未確定として扱います。</p>)");
	}
	return {};
}

Html shop_row(const Json& shop) {
	return html(R"(<li><a href="{}" data-part="detail"><strong>{}</strong></a> {} {}<div class="muted">{}</div></li>)", Link(address(kSettingsPath, { { "source", shop.at("id").as_string() } })), shop.at("name").as_string(),
		badge(kind_name(shop.at("kind").as_string()), "plain"), shop.at("enabled").as_bool() ? Html() : badge("休み", "busy"), shop.at("pageUrl").as_string());
}

}

Html shop_settings(const Json& config) {
	Html rows;
	for (const Json& shop : config.at("sources").items()) rows += shop_row(shop);
	return html(R"(<p><a href="{}">◀ お買い物検索くんへ戻る</a></p><section class="panel"><h2>巡回の設定</h2><form method="post" action="{}">
<label class="check"><input type="checkbox" name="enabled" value="1" {}> 毎日、お買い得を集める</label><label>集める時刻 <input class="short" type="number" name="hour" min="0" max="23" value="{}" required> 時</label>
<div class="actions"><button data-while="保存中…">保存</button></div></form></section>
<div class="toolbar"><h3>見に行く店 ({})</h3><span class="grow"></span><a class="button ghost" href="{}" data-part="detail">+ 店を追加</a></div>
<p class="muted">送料は、店頭のチラシなら 0 円、ネットの店なら「ページから読む」を選んでください。ページで送料を確かめられない候補は、最安の判定から外します。</p>{}<ul class="rows">{}</ul>)",
		Link(std::string(kPath)), Link(std::string(kSettingsPath)), checked(config.at("enabled").as_bool()), plain(config.at("refreshHour")), config.at("sources").items().size(),
		Link(address(kSettingsPath, { { "source", kNewSource } })), rows.empty() ? empty_note("見に行く店がありません。") : Html(), rows);
}

Html shop_editor(const Json& shop, std::string_view id) {
	const bool is_new = id == kNewSource;
	const std::string action = std::string(kSettingsPath) + "/sources/" + path_part(id);
	const std::string& name = shop.at("name").as_string();
	const Html form = html(R"(<form class="foundation-form" method="post" action="{}">{}
<label class="field">店の名前<input type="text" name="name" maxlength="80" value="{}" required></label><label class="field">種別<select name="kind">{}</select></label>
<label class="field">チラシ・セールの URL<input type="url" name="page" value="{}" placeholder="https://" required></label>
<label class="field">検索の URL (商品の所を {} にする)<input type="text" name="search" value="{}" placeholder="{}"></label>
<label class="field">送料<select name="shipping">{}</select></label><label class="field">決まった送料 (円。「決まった額」のとき)<input type="number" name="flat" min="0" max="1000000" value="{}"></label>
<label class="check"><input type="checkbox" name="enabled" value="1" {}> この店を見に行く</label><div class="actions"><button data-while="保存中…">保存</button></div></form>)",
		Link(action + "/save"), setup_note(id), name, choices(kKinds, shop.at("kind").as_string()), shop.at("pageUrl").as_string(), "{query}", shop.at("searchUrlTemplate").as_string(), "https://example.jp/search?q={query}",
		choices(kShippingModes, shop.at("shippingMode").as_string()), plain(shop.at("flatShippingYen")), checked(shop.at("enabled").as_bool()));
	const Html erase = is_new ? Html() : html(R"(<div class="actions">{}</div>)", action_button({ .action = action + "/delete", .label = "店を外す", .style = "danger small", .question = "「" + name + "」を見に行く店から外しますか？" }));
	return detail_panel(is_new ? "店を追加" : name, kSettingsPath, html("{}{}", form, erase));
}

}
