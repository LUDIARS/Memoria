// Domain: home-presence-notice
#pragma once
//帰宅と出発の知らせの設定・知らせの決まり・判定の状態 (server/home-presence/config.ts・state.ts)。どれも app_settings に JSON で入れる
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "home_presence/destinations.hpp"
#include "home_presence/zone.hpp"
#include "settings/store.hpp"
#include "tasks/select.hpp"

namespace memoria::server::home_presence {

inline constexpr const char* kConfigKey = "features.home_presence.config";
inline constexpr const char* kRulesKey = "features.home_presence.rules";
inline constexpr const char* kStateKey = "features.home_presence.state";

struct Config {
	bool is_enabled = false;
	double near_radius_m = 1000;		//「近く」とみなす半径
	double margin_m = 50;				//境目を行き来しても続けて知らせないための余裕
	double stale_minutes = 15;			//これより古い位置では判定しない
	double cooldown_minutes = 10;		//同じ出来事を、もう一度知らせるまでの間隔
};

struct Rule {
	std::string id;
	std::string name;
	bool is_enabled = true;
	Event event = Event::depart;
	std::string message;				//空なら、出来事ごとの決まった文
	bool has_tasks = true;				//タスクの一覧を添える
	tasks::Filter filter;
	bool is_sent_when_empty = false;	//当たるタスクが無くても送る
	std::vector<Destination> destinations;
};

//画面や保存した値から作る。読めない項目は既定に戻し、範囲の外の数は端に寄せる
[[nodiscard]] Config config_from(const portus::Json& value);
[[nodiscard]] std::vector<Rule> rules_from(const portus::Json& value);
[[nodiscard]] portus::Json to_json(const Config& config);
[[nodiscard]] portus::Json to_json(const std::vector<Rule>& rules);
[[nodiscard]] portus::Json to_json(const State& state);

[[nodiscard]] Config load_config(const settings::Values& values);
[[nodiscard]] std::vector<Rule> load_rules(const settings::Values& values);
[[nodiscard]] std::optional<State> load_state(const settings::Values& values);

}
