// Domain: service-runtime
#include "push/sender.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <future>
#include <optional>
#include <utility>
#include <vector>

#include "push/subscriptions.hpp"

namespace memoria::server::push {

using portus::Json;

namespace {

constexpr std::size_t kMaxWaiting = 64;
constexpr std::size_t kParallelDevices = 8;
constexpr int kNotFound = 404;
constexpr int kGone = 410;

Json failure(double id, int status, const std::string& message) {
	return Json::object({ { "id", id }, { "status", status }, { "message", message } });
}

struct Outcome {
	bool is_gone = false;			//購読が無くなっていた
	std::optional<Json> error;
};

Outcome send_to(const ActiveSubscription& device, const std::string& text, const SenderDeps& deps) {
	Outcome outcome;
	try {
		if (runtime::is_stopped(deps.stop)) throw runtime::Stopped{};
		deliver(device.target, text, deps.keys, deps.post);
	} catch (const DeliveryRefused& refusal) {
		if (refusal.status() == kNotFound || refusal.status() == kGone) outcome.is_gone = true;
		else outcome.error = failure(device.id, refusal.status(), refusal.what());
	} catch (const std::exception& error) {
		outcome.error = failure(device.id, 0, error.what());
	}
	return outcome;
}

//devices と同じ順。1 台が答えなくても、ほかの端末を待たせない
std::vector<Outcome> send_in_parallel(const std::vector<ActiveSubscription>& devices, const std::string& text, const SenderDeps& deps) {
	std::vector<Outcome> outcomes;
	for (std::size_t begin = 0; begin < devices.size(); begin += kParallelDevices) {
		std::vector<std::future<Outcome>> answers;
		for (std::size_t i = begin; i < std::min(begin + kParallelDevices, devices.size()); ++i) {
			answers.push_back(std::async(std::launch::async, [&, i] { return send_to(devices[i], text, deps); }));
		}
		for (std::future<Outcome>& answer : answers) outcomes.push_back(answer.get());
	}
	return outcomes;
}

}

Sender::Sender(SenderDeps deps) : deps_(std::move(deps)), worker_(1, kMaxWaiting) {}

Json Sender::send_to_all(const Json& payload) const {
	const std::vector<ActiveSubscription> devices = deps_.database.with(active_subscriptions);
	std::vector<Outcome> outcomes = send_in_parallel(devices, payload.dump(), deps_);
	int sent = 0;
	int revoked = 0;
	Json errors = Json::array();
	for (std::size_t i = 0; i < devices.size(); ++i) {
		Outcome& outcome = outcomes[i];
		if (outcome.is_gone) {
			deps_.database.with([&](db::Database& db) { revoke_subscription(db, devices[i].id); });
			++revoked;
		} else if (outcome.error) errors.push_back(*std::move(outcome.error));
		else ++sent;
	}
	return Json::object({ { "sent", sent }, { "revoked", revoked }, { "errors", std::move(errors) } });
}

void Sender::notify(const Notice& notice) {
	if (!worker_.submit([this, notice] { send_and_log(notice); })) deps_.log.warn("[push] " + notice.tag + " dropped: too many waiting");
}

void Sender::send_and_log(const Notice& notice) const {
	try {
		const Json result = send_to_all(Json::object({ { "title", notice.title }, { "body", notice.body }, { "url", notice.url }, { "tag", notice.tag } }));
		if (const std::size_t failed = result.at("errors").items().size(); failed > 0) {
			deps_.log.warn("[push] " + notice.tag + " did not reach " + std::to_string(failed) + " device(s): " + result.at("errors").items().front().at("message").as_string());
		}
	} catch (const std::exception& error) {
		deps_.log.warn("[push] " + notice.tag + " failed: " + error.what());
	} catch (const runtime::Stopped&) {
		deps_.log.debug("[push] " + notice.tag + " stopped");
	}
}

}
