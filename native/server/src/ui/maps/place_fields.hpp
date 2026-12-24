// Domain: web-frontend
#pragma once
//場所 (緯度と経度) を直す欄。Google の地図で選ぶ・名前で探す・現在地を入れるのは place-picker.js。
//使う画面は、scripts に "place-picker.js"、styles に "maps.css"、outside に maps_outside(visit) を入れる
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/page.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui {

//設定に Google の地図の鍵があるか
[[nodiscard]] bool has_maps_key(const Visit& visit);
//鍵があるときだけ、Google から読み込めるようにする
[[nodiscard]] Outside maps_outside(const Visit& visit);
//鍵が無いときの案内 (設定へのリンク付き)
[[nodiscard]] Html missing_maps_key();

struct PlaceFields {
	std::string lat = {};					//数の綴り。無ければ空
	std::string lon = {};
	std::string_view lat_name = "lat";		//欄の名前
	std::string_view lon_name = "lon";
	std::string_view place_name = {};		//同じフォームの中の、選んだ店や施設の名前を入れる欄。textarea なら先頭に書き足し、ほかは置き換える
	bool has_map = false;
};
[[nodiscard]] Html place_fields(const PlaceFields& place);

//Google マップで開くリンク (鍵は要らない)。どちらかが数でなければ、ただの文字
[[nodiscard]] Html maps_link(const portus::Json& lat, const portus::Json& lon, std::string_view label);

}
