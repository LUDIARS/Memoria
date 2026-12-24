// Domain: location-and-presence
#include "mqtt/settings.hpp"

#include <cmath>
#include <stdexcept>

#include <portus/text.hpp>

namespace memoria::server::mqtt {

namespace {

constexpr double kMaxPort = 65535;
constexpr int kReconnectMs = 5000;
constexpr int kConnectTimeoutMs = 10'000;

int port_of(const std::string& text) {
	const std::optional<double> port = portus::js_number(text);
	if (!port || std::trunc(*port) != *port || *port < 0 || *port > kMaxPort) throw std::invalid_argument("MEMORIA_MQTT_BROKER_PORT must be a port number");
	return static_cast<int>(*port);
}

}

std::optional<BrokerSettings> broker_settings(const EnvLookup& env) {
	if (env("MEMORIA_MQTT_BROKER") == "off") return std::nullopt;
	return BrokerSettings{
		.host = env("MEMORIA_MQTT_BROKER_HOST").value_or("0.0.0.0"),
		.port = port_of(env("MEMORIA_MQTT_BROKER_PORT").value_or("1883")),
		.login = { env("MEMORIA_MQTT_USERNAME").value_or(""), env("MEMORIA_MQTT_PASSWORD").value_or("") },
	};
}

std::optional<portus::MqttOptions> subscriber_options(const EnvLookup& env, long process_id) {
	const std::string url = env("MEMORIA_MQTT_URL").value_or("");
	if (url.empty()) return std::nullopt;
	portus::MqttOptions options;
	options.url = url;
	options.client_id = env("MEMORIA_MQTT_CLIENT_ID").value_or("memoria-owntracks-" + std::to_string(process_id));
	options.username = env("MEMORIA_MQTT_USERNAME").value_or("");
	options.password = env("MEMORIA_MQTT_PASSWORD").value_or("");
	options.reconnect_ms = kReconnectMs;
	options.connect_timeout_ms = kConnectTimeoutMs;
	return options;
}

std::string topic_filter(const EnvLookup& env) {
	return env("MEMORIA_MQTT_TOPIC").value_or("owntracks/+/+");
}

std::string location_owner(const EnvLookup& env) {
	const std::string user = env("MEMORIA_USER_ID").value_or("");
	return user.empty() ? "me" : user;
}

}
