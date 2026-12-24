#include "ui/workplace/editor_view.hpp"

#include <string>
#include <string_view>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/workplace/list_view.hpp"

namespace memoria::server::ui::workplace_screen {

using portus::Json;

namespace {

constexpr Flag at_once{ "data-at-once" };

Html text_input(std::string_view label, std::string_view name, const Json& place, std::string_view placeholder) {
	return html(R"(<label class="field">{}<input type="text" name="{}" value="{}" placeholder="{}"></label>)", label, name, place.at(name).as_string(), placeholder);
}

Html name_and_address(const Json& place, bool starts_here) {
	return html(R"(<div class="toolbar"><button type="button" class="ghost" data-fill-position {}>📍 現在地を入れる</button><span class="muted" data-status="position" role="status"></span></div>
<label class="field">名前<input type="text" name="name" value="{}" placeholder="例: WeWork 六本木" required></label>{}
<div class="place-position"><label class="field">緯度 (任意)<input type="number" step="any" name="latitude" value="{}"></label><label class="field">経度 (任意)<input type="number" step="any" name="longitude" value="{}"></label></div>)",
		at_once(starts_here), place.at("name").as_string(), text_input("住所", "address", place, "例: 東京都港区六本木…"), plain(place.at("latitude")), plain(place.at("longitude")));
}

Html networks(const Json& place) {
	return html(R"({}<p class="muted">この PC がこの WiFi につながっていると、GPS を使わずにこの場所と分かります。</p>
<div class="toolbar"><button type="button" class="ghost small" data-fill-wifi>📶 いまの WiFi を足す</button><span class="muted" data-status="wifi" role="status"></span></div>)", text_input("WiFi の名前 (カンマ区切り)", "wifi_ssids", place, "例: MyHomeWifi, MyHomeWifi-5G"));
}

Html home_and_radius(const Json& place) {
	return html(R"(<label class="check"><input type="checkbox" name="is_home" {}>🏠 自宅</label>
<p class="muted">PC が有線でつながっていて、WiFi でも GPS でも場所が分からないときは、ここにいるとみなします。自宅は 1 つだけです (ほかの自宅は外れます)。</p>
<label class="field">同じ場所とみなす半径 (m)<input type="number" name="radius_m" min="1" max="50000" step="any" value="{}" placeholder="空なら、設定の値"></label>
<p class="muted">場所の大きさに合わせます。例: 自宅 30、駅前の広場 200、大学 500。</p>)", checked(place.at("is_home").as_number() != 0), plain(place.at("radius_m")));
}

}

Html editor_view(const Json& place, bool starts_here) {
	const bool is_new = place.is_null();
	const std::string base = std::string(kPath) + "/" + plain(place.at("id"));
	const Html form = html(R"(<form class="foundation-form" method="post" action="{}">{}{}{}{}{}
<label class="field">説明 / メモ<textarea name="description" rows="5" placeholder="営業時間・電源・席数・雰囲気など">
{}</textarea></label><div class="actions"><button data-while="保存中…">保存</button></div></form>)",
		Link(is_new ? std::string(kPath) + "/add" : base + "/save"), name_and_address(place, starts_here), text_input("URL (任意)", "url", place, "https://…"), text_input("タグ (カンマ区切り)", "tags", place, "wifi, 電源, 静か"),
		networks(place), home_and_radius(place), place.at("description").as_string());
	const Html erase = is_new ? Html() : html(R"(<div class="actions">{}</div>)", action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = "この場所を削除しますか？" }));
	return detail_panel(is_new ? "作業場所を追加" : "作業場所を変更", kPath, html(R"({}{})", form, erase));
}

}
