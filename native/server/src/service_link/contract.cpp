// Domain: service-link
#include "service_link/contract.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <memory>
#include <utility>

#include <portus/cbor.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::service_link {

using portus::Json;

namespace {

constexpr std::uint16_t number(ErrorCode code) {
	return static_cast<std::uint16_t>(code);
}

//同時に進める数の席。座れなければ BUSY
class Seat {
public:
	Seat(std::atomic<std::size_t>& taken, std::size_t limit) : taken_(taken) {
		if (taken_.fetch_add(1) < limit) return;
		--taken_;
		throw Refused(ErrorCode::busy, true, "too many requests of this kind; try again shortly");
	}
	~Seat() { --taken_; }
	Seat(const Seat&) = delete;
	Seat& operator=(const Seat&) = delete;

private:
	std::atomic<std::size_t>& taken_;
};

void check_fields(const SingleCall& call, const Json& params) {
	for (const std::string& field : call.fields) {
		if (!params.at(field).is_string()) throw Refused(ErrorCode::invalid_argument, false, field + " must be a string");
	}
	for (const auto& [key, value] : params.members()) {
		if (std::ranges::contains(call.fields, key)) continue;
		if (!std::ranges::contains(call.optional_fields, key)) throw Refused(ErrorCode::invalid_argument, false, "unknown field");
		if (!value.is_string()) throw Refused(ErrorCode::invalid_argument, false, key + " must be a string");
	}
}

std::string answer_of(const SingleCall& call, const HasScope& has_scope, std::atomic<std::size_t>& taken, const celeritas::Request& request) {
	if (!has_scope(request.caller.service, call.scope)) throw Refused(ErrorCode::forbidden, false, "the service lacks " + call.scope);
	check_fields(call, request.params);
	const Seat seat(taken, call.at_once);
	portus::CborEncoded body = portus::cbor_encode(call.answer(request.params, request.caller.service));
	if (!body.bytes) throw std::runtime_error(std::string("cannot encode the answer: ") + portus::to_string(body.failure));
	return *std::move(body.bytes);
}

}

celeritas::Operation single_call(SingleCall call, HasScope has_scope, portus::Logger log) {
	const auto operation = static_cast<std::uint16_t>(call.number);
	return {
		.number = operation,
		.contract_versions = { kContractVersion },
		.errors = {
			.version_unsupported = number(ErrorCode::version_unsupported), .unauthenticated = number(ErrorCode::unauthenticated),
			.busy = number(ErrorCode::busy), .unavailable = number(ErrorCode::unavailable),
		},
		.handle = [call = std::move(call), has_scope = std::move(has_scope), log = std::move(log), taken = std::make_shared<std::atomic<std::size_t>>(0)](celeritas::Request&& request, const celeritas::Reply& reply) {
			const auto refuse_later = [&](const char* message) { reply.refuse({ .code = number(ErrorCode::unavailable), .retryable = true, .message = message }); };
			try {
				reply.finish(answer_of(call, has_scope, *taken, request));
			} catch (const Refused& refused) {
				reply.refuse({ .code = number(refused.code()), .retryable = refused.is_retryable(), .message = refused.what() });
			} catch (const std::exception& error) {
				log.error("[service-link] operation " + std::to_string(request.operation) + " failed: " + error.what());
				refuse_later("internal error");
			} catch (const runtime::Stopped&) {
				refuse_later("stopping");
			}
		},
	};
}

}
