// Domain: service-runtime
#include "push/sender.hpp"

#include <cstddef>
#include <exception>
#include <utility>

#include "push/subscriptions.hpp"

namespace memoria::server::push {

using portus::Json;

namespace {

constexpr std::size_t kMaxWaiting = 64;
constexpr int kNotFound = 404;
constexpr int kGone = 410;

Json failure(double id, int status, const std::string& message) {
	return Json::object({ { "id", id }, { "status", status }, { "message", message } });
}

}

Sender::Sender(SenderDeps deps) : deps_(std::move(deps)), worker_(1, kMaxWaiting) {}

Json Sender::send_to_all(const Json& payload) const {
	const std::string text = payload.dump();
	int sent = 0;
	int revoked = 0;
	Json errors = Json::array();
	for (const ActiveSubscription& sub : deps_.database.with(active_subscriptions)) {
		if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
		try {
			deliver(sub.target, text, deps_.keys, deps_.post);
			++sent;
		} catch (const DeliveryRefused& refusal) {
			if (refusal.status() == kNotFound || refusal.status() == kGone) {
				deps_.database.with([&](db::Database& db) { revoke_subscription(db, sub.id); });
				++revoked;
			} else errors.push_back(failure(sub.id, refusal.status(), refusal.what()));
		} catch (const std::exception& error) {
			errors.push_back(failure(sub.id, 0, error.what()));
		}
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
