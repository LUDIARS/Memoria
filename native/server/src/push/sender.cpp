// Domain: service-runtime
#include "push/sender.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "chains/side_by_side.hpp"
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
	std::optional<chains::Failure> problem;		//単位の失敗。届けば空
};

Outcome send_to(const ActiveSubscription& device, const std::string& text, const SenderDeps& deps) {
	Outcome outcome;
	try {
		if (runtime::is_stopped(deps.stop)) throw runtime::Stopped{};
		deliver(device.target, text, deps.keys, deps.post);
	} catch (const DeliveryRefused& refusal) {
		outcome.is_gone = refusal.status() == kNotFound || refusal.status() == kGone;
		if (!outcome.is_gone) outcome.error = failure(device.id, refusal.status(), refusal.what());
		outcome.problem = chains::Failure(outcome.is_gone ? "revoked" : "refused", !outcome.is_gone, refusal.what());
	} catch (const std::invalid_argument& error) {
		outcome.error = failure(device.id, 0, error.what());
		outcome.problem = chains::Failure("invalid-subscription", false, error.what());
	} catch (const std::exception& error) {
		outcome.error = failure(device.id, 0, error.what());
		outcome.problem = chains::Failure("unreachable", true, error.what());
	}
	return outcome;
}

chains::Part part_of(const ActiveSubscription& device) {
	return { .name = "send", .key = std::to_string(static_cast<std::int64_t>(device.id)), .is_required = false, .effect = portus::UnitEffect::committed };
}

//devices と同じ順。1 台が答えなくても、ほかの端末を待たせない
std::vector<Outcome> send_in_parallel(const std::vector<ActiveSubscription>& devices, const std::string& text, const SenderDeps& deps, chains::Step* step) {
	std::vector<Outcome> outcomes(devices.size());
	for (std::size_t i = 0; step && i < devices.size(); ++i) step->plan(part_of(devices[i]));
	chains::side_by_side(devices.size(), kParallelDevices, [&](std::size_t i) {
		const auto send = [&] { outcomes[i] = send_to(devices[i], text, deps); };
		if (!step) return send();
		(void)step->attempt(part_of(devices[i]), [&](chains::Step&) {
			send();
			if (outcomes[i].problem) throw chains::Failure(*outcomes[i].problem);
		});
	});
	return outcomes;
}

}

Sender::Sender(SenderDeps deps) : deps_(std::move(deps)), worker_(1, kMaxWaiting) {}

Json Sender::send_to_all(const Json& payload) const {
	return send(payload, nullptr);
}

Json Sender::send_to_all(const Json& payload, chains::Step& step) const {
	return send(payload, &step);
}

Json Sender::send(const Json& payload, chains::Step* step) const {
	const std::vector<ActiveSubscription> devices = deps_.database.with(active_subscriptions);
	std::vector<Outcome> outcomes = send_in_parallel(devices, payload.dump(), deps_, step);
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
