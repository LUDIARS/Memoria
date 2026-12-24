// Domain: location-and-presence
#pragma once
//MQTT で届く位置の受け口。内蔵の broker (端末が直接つなぐ) と、よその broker の購読 (MEMORIA_MQTT_URL があるとき)
#include <functional>
#include <mutex>
#include <optional>

#include <portus/event_loop.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "locations/fix.hpp"
#include "mqtt/broker.hpp"
#include "mqtt/subscriber.hpp"

namespace memoria::server::mqtt {

//Thread-safety: thread-safe。deliver は中のスレッドで呼ぶ。その中から start・stop を呼ばない
class Service {
public:
	using Deliver = std::function<void(const locations::Fix& fix)>;

	//deliver は、この部品のスレッドで呼ばれる。投げた std::exception は記録して、次へ進む
	Service(EnvLookup env, Deliver deliver, portus::Logger log);
	~Service() { stop(); }
	Service(const Service&) = delete;
	Service& operator=(const Service&) = delete;

	//始められなくても例外は投げず、理由を記録する (本体は動き続ける)
	void start();
	//つながりをすべて切り、受けている途中のものが終わるのを待つ
	void stop();

private:
	void start_broker();
	void start_subscriber();
	//位置なら渡す
	void take(std::string_view topic, std::string_view payload) const;

	const EnvLookup env_;
	const Deliver deliver_;
	const portus::Logger log_;
	const std::string filter_;
	const std::string owner_;
	std::mutex mutex_;		//thread_ を守る
	std::optional<portus::LoopThread> thread_;		//broker_ と subscriber_ は、このスレッドの中でだけ触る
	std::optional<Broker> broker_;
	std::optional<Subscriber> subscriber_;
};

}
