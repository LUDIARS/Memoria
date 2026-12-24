// Domain: location-and-presence
#include "mqtt/subscriber.hpp"

#include <exception>
#include <utility>

namespace memoria::server::mqtt {

namespace {

constexpr int kQos = 1;

}

Subscriber::Subscriber(portus::EventLoop& loop, const portus::MqttOptions& options, const std::string& filter, Receive on_message, const portus::Logger& log)
	: client_(portus::MqttClient::create(loop, options)) {
	//購読は接続をまたいで残らないので、つながるたびに頼む
	client_->on_connect = [weak = std::weak_ptr(client_), filter, log] {
		log.info("[owntracks] mqtt connected");
		const std::shared_ptr<portus::MqttClient> client = weak.lock();
		if (!client) return;
		try {
			client->subscribe(filter, kQos, [filter, log](bool is_accepted) {
				if (is_accepted) log.info("[owntracks] subscribed to " + filter);
				else log.error("[owntracks] subscribe failed: " + filter);
			});
		} catch (const std::exception& error) {
			log.error(std::string("[owntracks] subscribe failed: ") + error.what());
		}
	};
	client_->on_close = [log] { log.info("[owntracks] mqtt connection closed"); };
	client_->on_error = [log](const std::string& message) { log.error("[owntracks] mqtt error: " + message); };
	client_->on_message = std::move(on_message);
	client_->start();
}

}
