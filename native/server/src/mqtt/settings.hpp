// Domain: location-and-presence
#pragma once
//MQTT の設定。環境変数の名前と既定値は Node 版 (server/mqtt/broker.ts・server/owntracks/config.ts) と同じ
#include <optional>
#include <string>

#include <portus/mqtt.hpp>

#include "config.hpp"

namespace memoria::server::mqtt {

//どちらも空なら、誰でもつながる
struct Login {
	std::string username;
	std::string password;
};

struct BrokerSettings {
	std::string host;
	int port = 0;
	Login login;
};

//MEMORIA_MQTT_BROKER=off なら nullopt。番号が読めなければ std::invalid_argument
[[nodiscard]] std::optional<BrokerSettings> broker_settings(const EnvLookup& env);

//よその broker を購読する設定。MEMORIA_MQTT_URL が無ければ nullopt
[[nodiscard]] std::optional<portus::MqttOptions> subscriber_options(const EnvLookup& env, long process_id);

//受ける topic の形 (MEMORIA_MQTT_TOPIC)
[[nodiscard]] std::string topic_filter(const EnvLookup& env);
//受けた位置を誰のものとして書くか (MEMORIA_USER_ID)
[[nodiscard]] std::string location_owner(const EnvLookup& env);

}
