// Domain: plugin-framework
#include "own_server.hpp"

#include <cstddef>
#include <stdexcept>

#include <portus/json.hpp>

namespace memoria::desktop {

using portus::Json;

namespace {

constexpr int kProbeTimeoutMs = 800;
constexpr std::chrono::milliseconds kProbeEvery{ 250 };
constexpr int kCheckInTimeoutMs = 10'000;
constexpr std::size_t kMaxAnswerBytes = 256 * 1024;
constexpr int kServerError = 500;

std::string url_of(int port, const char* path) {
	return "http://127.0.0.1:" + std::to_string(port) + path;
}

}

bool server_answers(int port, const portus::FetchCancelFlag& cancel) {
	portus::FetchRequest request;
	request.timeout_ms = kProbeTimeoutMs;
	request.return_redirects = true;
	request.ignore_body = true;
	request.cancel = cancel;
	try {
		return portus::fetch(url_of(port, "/api/queue"), request).status < kServerError;
	} catch (const std::exception&) {
		return false;		//まだ起きていない
	}
}

bool wait_until_answers(std::chrono::milliseconds limit, const std::function<bool()>& answers, const std::function<bool(std::chrono::milliseconds)>& pause) {
	const auto deadline = std::chrono::steady_clock::now() + limit;
	while (std::chrono::steady_clock::now() < deadline) {
		if (answers()) return true;
		if (!pause(kProbeEvery)) return false;
	}
	return false;
}

std::optional<std::string> check_in_by_wifi(int port, const std::optional<server::wifi::Wifi>& wifi, const portus::FetchCancelFlag& cancel) {
	if (!wifi || !wifi->ssid) return std::nullopt;
	portus::FetchRequest request;
	request.method = "POST";
	request.headers = { { "Content-Type", "application/json" } };
	request.body = Json::object({ { "ssid", *wifi->ssid }, { "bssid", wifi->bssid ? Json(*wifi->bssid) : Json() } }).dump();
	request.timeout_ms = kCheckInTimeoutMs;
	request.max_response_bytes = kMaxAnswerBytes;
	request.cancel = cancel;
	const portus::FetchResponse response = portus::fetch(url_of(port, "/api/work-locations/wifi-checkin"), request);
	if (!response.ok()) throw std::runtime_error("wifi-checkin answered " + std::to_string(response.status));
	const Json answer = Json::parse(response.body);
	if (!answer.at("matched").as_bool()) return std::nullopt;
	return answer.at("workplace").at("name").as_string();
}

}
