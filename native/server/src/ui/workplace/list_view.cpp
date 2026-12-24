// Domain: web-frontend
#include "ui/workplace/list_view.hpp"

#include <string_view>

#include "ui/address.hpp"
#include "ui/form.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::workplace_screen {

using portus::Json;

namespace {

Html labels(const Json& place) {
	Html out = place.at("is_home").as_number() != 0 ? badge("🏠 自宅", "good") : Html();
	const Json tags = comma_list(place.at("tags").as_string());
	for (const Json& tag : tags.items()) out += badge(tag.as_string(), "");
	const Json networks = comma_list(place.at("wifi_ssids").as_string());
	for (const Json& name : networks.items()) out += badge("📶 " + name.as_string());
	return out;
}

Html position(const Json& place) {
	const Json& latitude = place.at("latitude");
	const Json& longitude = place.at("longitude");
	if (!latitude.is_number() || !longitude.is_number()) return html(R"(<span class="muted">位置は未登録</span>)");
	constexpr int kShownDigits = 4;
	return outside_link("https://www.google.com/maps/search/?api=1&query=" + path_part(plain(latitude) + "," + plain(longitude)),
		"🗺 " + fixed(latitude.as_number(), kShownDigits) + ", " + fixed(longitude.as_number(), kShownDigits));
}

Html owner(const Json& place) {
	const std::string& name = place.at("owner_user_name").as_string();
	return name.empty() ? Html() : html(R"( <small class="muted">by {}</small>)", name);
}

Html card(const Json& place) {
	const std::string id = plain(place.at("id"));
	const std::string& address = place.at("address").as_string();
	const std::string& description = place.at("description").as_string();
	const std::string& url = place.at("url").as_string();
	return html(R"(<article id="place-{}" class="card"><h3><a class="cover" href="{}" data-part="detail">{}</a>{}</h3>{}<div class="labels">{}</div>{}{}<div class="foot">{}</div></article>)",
		id, Link(opened_address(id)), place.at("name").as_string(), owner(place), address.empty() ? Html() : html(R"(<div class="muted">{}</div>)", address), labels(place),
		description.empty() ? Html() : html(R"(<p class="place-note">{}</p>)", description), url.empty() ? Html() : html(R"(<div class="url">{}</div>)", outside_link(url, url)), position(place));
}

//緯度と経度は、送る前に workplace.js がブラウザから入れる
Html check_in_form() {
	return html(R"(<form class="inline" method="post" action="{}" data-position data-part="notices"><input type="hidden" name="latitude"><input type="hidden" name="longitude"><button class="ghost" data-while="確かめています…">📍 ここで作業中</button></form>)",
		Link(std::string(kPath) + "/checkin"));
}

Html off_note() {
	return html(R"(<p class="muted">いまいる場所の判定は切られています。<a href="/ui/settings/privacy">設定の「プライバシー / 表示」</a>で入れられます。</p>)");
}

}

std::string opened_address(const std::string& id) {
	return address(kPath, { { "open", id } });
}

Html list_view(const Json& places, bool can_check_in) {
	Html cards;
	for (const Json& place : places.items()) cards += card(place);
	return html(R"(<section class="panel"><div class="toolbar"><h2>🗺️ 作業場所</h2><span class="grow"></span>{}<a class="button ghost" href="{}" data-part="detail">📍 現在地から登録</a><a class="button" href="{}" data-part="detail">+ 場所を追加</a></div>
<p class="muted">よく作業するカフェ・コワーキング・図書館などを登録しておくと、いる場所が分かり、作業の時間を場所ごとに見られます。現在地の住所は OpenStreetMap で調べます。</p>{}</section>{}<div class="cards">{}</div>)",
		can_check_in ? check_in_form() : Html(), Link(opened_address(kPlaceHere)), Link(opened_address(kNewPlace)), can_check_in ? Html() : off_note(),
		cards.empty() ? empty_note("まだ登録された場所がありません。「+ 場所を追加」から登録できます。") : Html(), cards);
}

}
