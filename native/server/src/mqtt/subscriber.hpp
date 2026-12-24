// Domain: location-and-presence
#pragma once
//よその MQTT broker を購読して、届いた文を渡す (server/owntracks/client.ts)。切れたら自分でつなぎ直す
#include <memory>
#include <string>

#include <portus/event_loop.hpp>
#include <portus/log.hpp>
#include <portus/mqtt.hpp>

#include "mqtt/session.hpp"

namespace memoria::server::mqtt {

class Subscriber {
public:
	//設定の形が違えば std::invalid_argument。on_message はループのスレッドで呼ばれる
	Subscriber(portus::EventLoop& loop, const portus::MqttOptions& options, const std::string& filter, Receive on_message, const portus::Logger& log);
	~Subscriber() { client_->end(); }
	Subscriber(const Subscriber&) = delete;
	Subscriber& operator=(const Subscriber&) = delete;

private:
	std::shared_ptr<portus::MqttClient> client_;
};

}
