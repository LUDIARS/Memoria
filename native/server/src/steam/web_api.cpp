// Domain: activity-tracking
#include "steam/web_api.hpp"

#include <stdexcept>
#include <string_view>

#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"

namespace memoria::server::steam {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 10'000;

std::string base_or(const EnvLookup& env, const char* name, const char* fallback) {
	std::string base = env(name).value_or("");
	while (!base.empty() && base.back() == '/') base.pop_back();
	return base.empty() ? fallback : base;
}

struct Answer {
	Json data;
	std::optional<std::string> error;
};

//api は失敗の文の頭 ("steam api")。文に URL (鍵が入っている) を含めない
Answer ask(const std::string& api, const std::string& url, const runtime::StopFlag& stop) {
	portus::FetchRequest request;
	request.headers = { { "Accept", "application/json" } };
	request.timeout_ms = kTimeoutMs;
	request.cancel = stop;
	try {
		const portus::FetchResponse response = portus::fetch(url, request);
		if (!response.ok()) return { {}, api + " " + std::to_string(response.status) };
		return { Json::parse(portus::utf8_decode_lossy(response.body)), std::nullopt };
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const std::exception& error) {
		return { {}, api + ": " + error.what() };
	}
}

Json only_number(const Json& value) {
	return value.is_number() ? value : Json();
}

Json only_text(const Json& value) {
	return value.is_string() ? value : Json();
}

}

ApiBases api_bases(const EnvLookup& env) {
	return { base_or(env, "MEMORIA_STEAM_API_BASE", "https://api.steampowered.com"), base_or(env, "MEMORIA_STEAM_STORE_BASE", "https://store.steampowered.com") };
}

PlayedGames recently_played(const std::string& base, const Account& account, const runtime::StopFlag& stop) {
	const Answer answer = ask("steam api", base + "/IPlayerService/GetRecentlyPlayedGames/v1/?key=" + portus::percent_encode_component(account.api_key)
		+ "&steamid=" + portus::percent_encode_component(account.steam_id) + "&count=50&format=json", stop);
	if (answer.error) return { {}, answer.error };
	const Json& games = answer.data.at("response").at("games");
	if (answer.data.is_null() || !(games.is_array() || games.is_null())) return { {}, "steam api: unexpected answer" };
	PlayedGames found;
	for (const Json& game : games.items()) {
		if (!game.at("appid").is_number() || !game.at("name").is_string()) continue;
		found.games.push_back({
			.appid = game.at("appid").as_number(), .name = game.at("name").as_string(),
			.playtime_2weeks_min = only_number(game.at("playtime_2weeks")), .playtime_forever_min = only_number(game.at("playtime_forever")),
			.img_icon_url = game.at("img_icon_url"),
		});
	}
	return found;
}

StoreAnswer store_app(const std::string& base, double appid, const runtime::StopFlag& stop) {
	if (!(appid > 0)) return { std::nullopt, "invalid appid" };
	const std::string id = js::to_string(appid);
	const Answer answer = ask("store api", base + "/api/appdetails?appids=" + id + "&l=japanese", stop);
	if (answer.error) return { std::nullopt, answer.error };
	const Json& entry = answer.data.at(id);
	if (!js::truthy(entry)) return { std::nullopt, "store api: empty response" };
	if (entry.at("success") == Json(false)) return {};
	const Json& data = entry.at("data");
	if (!data.is_object() && !data.is_array()) return { std::nullopt, "store api: missing data" };
	if (data.at("name").as_string().empty()) return { std::nullopt, "store api: missing name" };
	const Json& type = data.at("type");
	return { StoreApp{
		.name = data.at("name").as_string(), .type = type.is_string() ? type.as_string() : "game",
		.header_image = only_text(data.at("header_image")), .short_description = only_text(data.at("short_description")),
	}, std::nullopt };
}

}
