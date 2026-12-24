// Domain: location-and-presence
#include "mqtt/service.hpp"

#include <exception>
#include <string>
#include <utility>


#include "mqtt/location_message.hpp"
#include "mqtt/settings.hpp"

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace memoria::server::mqtt {

namespace {

long process_id() {
#ifdef _WIN32
	return _getpid();
#else
	return getpid();
#endif
}

}

Service::Service(EnvLookup env, Deliver deliver, portus::Logger log)
	: env_(std::move(env)), deliver_(std::move(deliver)), log_(std::move(log)), filter_(topic_filter(env_)), owner_(location_owner(env_)) {}

void Service::start() {
	const std::lock_guard lock(mutex_);
	if (thread_) return;
	thread_.emplace();
	thread_->loop().dispatch_sync([this] {
		start_subscriber();
		start_broker();
	});
}

void Service::stop() {
	const std::lock_guard lock(mutex_);
	if (!thread_) return;
	thread_->loop().dispatch_sync([this] {
		subscriber_.reset();
		broker_.reset();
	});
	thread_.reset();
}

void Service::start_broker() {
	try {
		const std::optional<BrokerSettings> settings = broker_settings(env_);
		if (!settings) return;
		broker_.emplace(thread_->loop(), *settings, [this](std::string_view topic, std::string_view payload) {
			if (matches_topic(topic, filter_)) take(topic, payload);
		}, log_);
		const bool has_login = !settings->login.username.empty() || !settings->login.password.empty();
		log_.info("[mqtt-broker] listening on mqtt://" + settings->host + ":" + std::to_string(broker_->port()) + " (" + (has_login ? "login required" : "no-auth") + ", topic=" + filter_ + ")");
	} catch (const std::exception& error) {
		log_.error(std::string("[mqtt-broker] failed to start: ") + error.what());
	}
}

void Service::start_subscriber() {
	try {
		const std::optional<portus::MqttOptions> options = subscriber_options(env_, process_id());
		if (!options) return;
		subscriber_.emplace(thread_->loop(), *options, filter_, [this](std::string_view topic, std::string_view payload) { take(topic, payload); }, log_);
	} catch (const std::exception& error) {
		log_.error(std::string("[mqtt] in-process subscriber failed to start: ") + error.what());
	}
}

void Service::take(std::string_view topic, std::string_view payload) const {
	try {
		if (const std::optional<locations::Fix> fix = read_location(topic, payload, owner_)) deliver_(*fix);
	} catch (const std::exception& error) {
		log_.error(std::string("[mqtt] a location was not saved: ") + error.what());
	}
}

}
