// Domain: location-and-presence
#include "wifi/locator.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "js/coerce.hpp"

namespace memoria::server::wifi {

namespace {

constexpr std::chrono::seconds kFirstDelay{ 5 };		//起動してすぐの混み合いを避ける
constexpr double kMinIntervalSeconds = 60;
constexpr double kMaxIntervalSeconds = 24 * 60 * 60;

double number_or(const EnvLookup& env, const char* name, double fallback) {
	const std::optional<std::string> text = env(name);
	const double number = text ? js::to_number(portus::Json(*text)) : fallback;
	return std::isfinite(number) ? number : fallback;
}

}

LocatorSettings read_locator_settings(const EnvLookup& env) {
	LocatorSettings settings;
	settings.api_key = env("MEMORIA_GOOGLE_GEOLOCATION_API_KEY").value_or("");
	settings.is_off = env("MEMORIA_WIFI_LOCATION") == "off";
	const double interval = number_or(env, "MEMORIA_WIFI_INTERVAL_SEC", static_cast<double>(settings.interval.count()));
	settings.interval = std::chrono::seconds(static_cast<long long>(std::clamp(interval, kMinIntervalSeconds, kMaxIntervalSeconds)));
	settings.min_access_points = std::max(1.0, number_or(env, "MEMORIA_WIFI_MIN_AP", settings.min_access_points));
	settings.device_id = env("MEMORIA_WIFI_DEVICE_ID").value_or(settings.device_id);
	settings.user_id = env("MEMORIA_USER_ID").value_or(settings.user_id);
	return settings;
}

Locator::Locator(LocatorDeps deps)
	: deps_(std::move(deps)), settings_(read_locator_settings(deps_.env)), task_("[wifi-location]", [this] { locate_once(); }, deps_.log) {}

void Locator::start() {
	if (settings_.is_off) return;
	if (settings_.api_key.empty()) return deps_.log.info("[wifi-location] disabled (MEMORIA_GOOGLE_GEOLOCATION_API_KEY not set)");
	if (std::string_view(kPlatform) != "win32") {
		return deps_.log.info(std::string("[wifi-location] disabled (platform=") + kPlatform + ", only win32 supported)");
	}
	task_.schedule({ .first_delay = kFirstDelay, .interval = settings_.interval });
}

void Locator::locate_once() const {
	const std::optional<std::string> output = deps_.run({ "netsh", "wlan", "show", "networks", "mode=bssid" });
	if (!output) throw std::runtime_error("netsh wlan show networks を実行できません");
	const std::vector<AccessPoint> points = parse_access_points(*output);
	if (static_cast<double>(points.size()) < settings_.min_access_points) throw std::runtime_error("too_few_ap (" + std::to_string(points.size()) + ")");
	deps_.report({ geolocate(deps_.env, settings_.api_key, points, deps_.stop), points.size(), settings_.device_id, settings_.user_id });
}

}
