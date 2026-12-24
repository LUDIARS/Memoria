// Domain: home-presence-notice
#pragma once
//自宅との距離から「家・近く・外」を決め、移り変わりを出来事にする (server/home-presence/zone.ts・detect.ts)
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::home_presence {

enum class Zone { home, nearby, away };		//near は Windows の見出しがマクロにしている
enum class Event { approach, arrive, depart };		//近くに来た・着いた・出発した

inline constexpr std::array kZones = { Zone::home, Zone::nearby, Zone::away };
inline constexpr std::array kEvents = { Event::approach, Event::arrive, Event::depart };

//保存と API での名前
[[nodiscard]] const char* name_of(Zone zone);
[[nodiscard]] const char* name_of(Event event);
[[nodiscard]] std::optional<Zone> zone_from(std::string_view name);
[[nodiscard]] std::optional<Event> event_from(std::string_view name);

struct Radii {
	double home_m = 0;
	double near_m = 0;
	double margin_m = 0;		//境目を行き来しても続けて知らせないための余裕。出るときだけ足す
};
//previous が無ければ、距離だけで決める
[[nodiscard]] Zone classify(double distance_m, std::optional<Zone> previous, const Radii& radii);

//通り過ぎただけ (近く → 外) なら nullopt
[[nodiscard]] std::optional<Event> event_between(Zone previous, Zone next);

struct State {
	Zone zone = Zone::away;
	portus::Json last_event_at = portus::Json::object();		//{ 出来事の名前: 最後に知らせた時刻 (ミリ秒) }。保存する形のまま持つ
};

struct Detection {
	std::optional<Event> event;
	State next;
};
//初めてのときと、同じ出来事から cooldown_ms 経っていないときは、居場所だけを進めて知らせない
[[nodiscard]] Detection detect(const std::optional<State>& previous, Zone zone, std::int64_t now_ms, double cooldown_ms);

}
