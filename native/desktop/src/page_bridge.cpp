// Domain: plugin-framework
#include "page_bridge.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <utility>

#include "wifi/current.hpp"

namespace memoria::desktop {

using portus::Json;

namespace {

constexpr std::size_t kMaxRequestBytes = 1024;
constexpr double kHighestId = 9007199254740991;		//Number.MAX_SAFE_INTEGER

constexpr std::array<std::pair<std::string_view, BridgeCall>, 6> kCalls{ {
	{ "getAutoLaunch", BridgeCall::get_auto_launch },
	{ "setAutoLaunch", BridgeCall::set_auto_launch },
	{ "getServerPort", BridgeCall::get_server_port },
	{ "hide", BridgeCall::hide },
	{ "quit", BridgeCall::quit },
	{ "getCurrentWifiInfo", BridgeCall::get_current_wifi },
} };

constexpr std::string_view kScriptHead = "(() => {\n\tif (window !== window.top || location.origin !== ";
constexpr std::string_view kScriptBody = R"JS() return;
	const pipe = window.chrome?.webview;
	if (!pipe) return;
	const waiting = new Map();
	let last = crypto.getRandomValues(new Uint32Array(1))[0] * 4096;		// 前の画面への遅い返事を、今の画面の返事と取り違えない
	const ask = (call, more) => new Promise((resolve, reject) => {
		const id = ++last;
		waiting.set(id, { resolve, reject });
		pipe.postMessage({ id, call, ...more });
	});
	pipe.addEventListener('message', ({ data }) => {
		const asked = waiting.get(data?.id);
		if (!asked) return;
		waiting.delete(data.id);
		if (typeof data.error === 'string') asked.reject(new Error(data.error));
		else asked.resolve(data.value);
	});
	const memoria = Object.freeze({
		getAutoLaunch: () => ask('getAutoLaunch'),
		setAutoLaunch: (enabled) => ask('setAutoLaunch', { enabled: Boolean(enabled) }),
		getServerPort: () => ask('getServerPort'),
		hide: () => ask('hide'),
		quit: () => ask('quit'),
		getCurrentWifiInfo: () => ask('getCurrentWifiInfo'),
	});
	Object.defineProperty(window, 'memoria', { value: memoria, enumerable: true });
})();
)JS";

std::string success(std::int64_t id) {
	return Json::object({ { "id", id } }).dump();
}

std::string success(std::int64_t id, Json value) {
	return Json::object({ { "id", id }, { "value", std::move(value) } }).dump();
}

std::string failure(std::int64_t id, const std::string& reason) {
	return Json::object({ { "id", id }, { "error", reason } }).dump();
}

Json text_or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

}

std::optional<BridgeRequest> read_bridge_request(std::string_view json) {
	portus::JsonParseLimits limits;
	limits.max_bytes = kMaxRequestBytes;
	limits.max_depth = 1;
	Json asked;
	try {
		asked = Json::parse(json, limits);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
	const double id = asked.at("id").as_number();
	if (std::floor(id) != id || id < 1 || id > kHighestId) return std::nullopt;
	const std::string& name = asked.at("call").as_string();
	const auto known = std::ranges::find(kCalls, std::string_view(name), &std::pair<std::string_view, BridgeCall>::first);
	if (known == kCalls.end()) return std::nullopt;
	BridgeRequest request{ static_cast<std::int64_t>(id), known->second, false };
	if (request.call == BridgeCall::set_auto_launch) {
		if (!asked.at("enabled").is_bool()) return std::nullopt;
		request.enabled = asked.at("enabled").as_bool();
	}
	return request;
}

std::string bridge_script(const OwnAddress& own) {
	return std::string(kScriptHead) + portus::json_quote(own.origin()) + std::string(kScriptBody);
}

void answer_bridge_request(const BridgeRequest& request, const BridgeActions& actions, const std::function<void(std::string)>& reply) {
	try {
		switch (request.call) {
		case BridgeCall::get_auto_launch:
			reply(success(request.id, actions.auto_launch()));
			return;
		case BridgeCall::set_auto_launch:
			actions.set_auto_launch(request.enabled);
			reply(success(request.id, actions.auto_launch()));
			return;
		case BridgeCall::get_server_port:
			reply(success(request.id, actions.server_port()));
			return;
		case BridgeCall::hide:
			actions.hide();
			reply(success(request.id));
			return;
		case BridgeCall::quit:
			reply(success(request.id));
			actions.quit();
			return;
		case BridgeCall::get_current_wifi:
			actions.find_wifi([id = request.id, reply](const std::optional<server::wifi::Wifi>& wifi) { reply(success(id, wifi_info(wifi))); });
			return;
		}
	} catch (const std::exception& error) {
		reply(failure(request.id, error.what()));
	}
}

Json wifi_info(const std::optional<server::wifi::Wifi>& wifi) {
	if (!wifi) return {};
	return Json::object({ { "ssid", text_or_null(wifi->ssid) }, { "bssid", text_or_null(wifi->bssid) }, { "platform", server::wifi::platform_name() } });
}

}
