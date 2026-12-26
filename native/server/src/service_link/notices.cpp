// Domain: service-link
#include "service_link/notices.hpp"

#include <cstddef>
#include <string>
#include <utility>

#include <portus/chain_json.hpp>
#include <portus/crypto.hpp>
#include <portus/json.hpp>

#include "chains/refusal.hpp"
#include "http/retry_key.hpp"

namespace memoria::server::service_link {

using portus::Json;

namespace {

constexpr std::size_t kAtOnce = 8;

//サービスと要求の番号から決まる、チェーンの番号 (UUID の形)
std::string chain_of(const std::string& service, const std::string& request_id) {
	std::string hex = portus::hex(portus::sha256("memoria notification\n" + service + "\n" + request_id)).substr(0, 32);
	hex[12] = '4';
	hex[16] = '8';
	return hex.substr(0, 8) + "-" + hex.substr(8, 4) + "-" + hex.substr(12, 4) + "-" + hex.substr(16, 4) + "-" + hex.substr(20);
}

chains::Order order_of(const NoticeDeps& deps, const Json& params) {
	try {
		return notifications::send_order(deps.deliver, deps.chains, params);
	} catch (const chains::Refusal& refusal) {
		throw Refused(ErrorCode::invalid_argument, false, refusal.what());
	}
}

//今の姿。送り終えていれば、届いた数も入れる
Json shown(const portus::ChainHttpAnswer& answer) {
	constexpr int kOk = 200;
	if (answer.status == portus::chain_http_status(portus::ChainError::conflict)) throw Refused(ErrorCode::invalid_argument, false, "request_id was used for another notification");
	if (answer.status == portus::chain_http_status(portus::ChainError::busy)) throw Refused(ErrorCode::busy, true, "too many notifications are on the way; try again shortly");
	if (answer.status == portus::chain_http_status(portus::ChainError::gone)) return Json::object({ { "state", "expired" } });
	if (answer.status != kOk) throw Refused(ErrorCode::unavailable, true, "cannot accept the notification now");
	const Json envelope = Json::parse(answer.body);
	Json out = Json::object({ { "state", envelope.at("chainState") } });
	for (const char* name : { "sent", "revoked" }) {
		if (const Json* const count = envelope.at("data").find(name)) out.set(name, *count);
	}
	return out;
}

Json send(const NoticeDeps& deps, const Json& params, const std::string& service) {
	const Json& request_id = params.at("request_id");
	if (!http::is_retry_key(request_id)) throw Refused(ErrorCode::invalid_argument, false, "request_id must be 1-128 characters of letters, digits, '.', '_', ':' or '-'");
	const chains::Order order = order_of(deps, params);
	const portus::ChainContext context{ .chain = chain_of(service, request_id.as_string()), .wait_ms = 1, .deadline_ms = {} };
	return shown(deps.chains.begin(notifications::send_operation(), context, params, order));
}

}

celeritas::Operation notice_operation(const NoticeDeps& deps, HasScope has_scope) {
	return single_call({
		.number = OperationNumber::notification_send, .scope = "notification:write",
		.fields = { "title", "source", "request_id" }, .optional_fields = { "body", "url", "tag", "event", "task_id" }, .at_once = kAtOnce,
		.answer = [deps](const Json& params, const std::string& service) { return send(deps, params, service); },
	}, std::move(has_scope), deps.log);
}

}
