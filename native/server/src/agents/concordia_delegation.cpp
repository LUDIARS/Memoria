// Domain: ai-hub
#include "agents/concordia_delegation.hpp"

#include <chrono>
#include <utility>

#include <portus/cbor.hpp>
#include <portus/id.hpp>

namespace memoria::server::agents {

using portus::Json;

namespace {

constexpr const char* kConcordia = "concordia";
constexpr std::chrono::milliseconds kAnswerWait{ 5000 };		//相手は 1 秒までに答える。つなぐ時間を足す
constexpr std::size_t kWatchUnits = 31;						//根と、変わった記録 30 まで
constexpr std::int64_t kWatchMs = 86'400'000;					//見守りの期限。過ぎたら、追う側が見守り直す

DelegationRefusal refusal_of(const celeritas::Refused& refused) {
	return { refused.code, refused.retryable, refused.message };
}

}

ConcordiaDelegation::ConcordiaDelegation(service_link::ServiceLink& link, std::string url, std::string local_name)
	: link_(link), concordia_(link.peer({ .service = kConcordia, .local_name = std::move(local_name), .url = std::move(url) })), chains_(concordia_) {}

celeritas::Answer ConcordiaDelegation::ask_once(std::uint16_t operation, const Json& params, bool& has_token) {
	std::string token = link_.token_for(kConcordia);
	has_token = !token.empty();
	celeritas::Answer out;
	if (!has_token) {
		out.reason = "Cernere から、Concordia を呼ぶ資格を受け取れていません";
		return out;
	}
	portus::CborEncoded body = portus::cbor_encode(params);
	if (!body.bytes) {
		out.reason = portus::to_string(body.failure);
		return out;
	}
	return concordia_.call({ .operation = operation, .contract_version = kDelegationContract, .service_auth = std::move(token), .params = *std::move(body.bytes) }, kAnswerWait,
		[](const Json& answer) { return read_delegation(answer.at("delegation")).has_value(); });
}

DelegationAnswer ConcordiaDelegation::ask(std::uint16_t operation, const Json& params) {
	bool has_token = false;
	celeritas::Answer answer = ask_once(operation, params, has_token);
	if (answer.refused && answer.refused->code == kConcordiaUnauthenticated) {
		//期限が切れたか、鍵が替わった。取り直して、一度だけやり直す
		link_.forget_token(kConcordia);
		answer = ask_once(operation, params, has_token);
	}
	DelegationAnswer out;
	if (answer.body) {
		out.delegation = read_delegation(answer.body->at("delegation"));
		out.is_withdrawn = answer.body->at("withdrawn").as_bool();
	} else if (answer.refused) {
		out.refusal = refusal_of(*answer.refused);
	} else {
		out.failure = answer.reason.empty() ? std::string(celeritas::to_string(answer.lost)) : answer.reason;
		out.may_have_arrived = answer.lost != celeritas::Lost::NotSent;
	}
	return out;
}

DelegationAnswer ConcordiaDelegation::submit(const Submission& submission) {
	return ask(kSubmitDelegation, to_json(submission));
}

DelegationAnswer ConcordiaDelegation::withdraw(const std::string& id) {
	return ask(kWithdrawDelegation, Json::object({ { "id", id } }));
}

std::uint64_t ConcordiaDelegation::watch(const std::string& id, DelegationWatcher watcher) {
	celeritas::ChainRequest request;
	request.operation = kWatchDelegation;
	request.contract_version = kDelegationContract;
	request.params = Json::object({ { "id", id } });
	request.context.chain = portus::uuidv4();
	request.context.unit_limit = kWatchUnits;
	request.timing.timeout_ms = kWatchMs;
	request.credentials = [this](std::uint16_t) { return celeritas::ChainCredentials{ .service_auth = link_.token_for(kConcordia) }; };
	celeritas::ChainEvents events;
	events.advanced = [changed = std::move(watcher.changed)](const portus::ChainCall& call, const portus::ChainEnvelope&) {
		if (!call.data()) return;
		if (const std::optional<Delegation> delegation = read_delegation(call.data()->at("delegation"))) changed(*delegation);
	};
	events.ended = [this, ended = std::move(watcher.ended)](const portus::ChainCall&, celeritas::ChainEnd, const std::optional<celeritas::Refused>& refused) {
		if (refused && refused->code == kConcordiaUnauthenticated) link_.forget_token(kConcordia);
		ended(refused ? std::optional(refusal_of(*refused)) : std::nullopt);
	};
	return chains_.start(std::move(request), std::move(events));
}

void ConcordiaDelegation::forget(std::uint64_t watch) {
	chains_.forget(watch);
}

void ConcordiaDelegation::stop() {
	link_.stop();
	chains_.stop();
}

}
