// Domain: spending-log
#include "spending_log/quaestor_client.hpp"

#include <stdexcept>

#include <portus/text.hpp>

#include "js/text.hpp"
#include "net/known_service.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/loopback_url.hpp"

namespace memoria::server::spending_log {

namespace {

constexpr int kTimeoutMs = 15'000;
constexpr std::size_t kMaxAnswerBytes = 64 * 1024 * 1024;
constexpr std::size_t kMaxDetailUnits = 300;
constexpr LoopbackRefusals kRefusals{
	.not_a_url = "QUAESTOR_URL must be an absolute URL supplied by Excubitor",
	.not_http = "QUAESTOR_URL must use http or https",
	.not_loopback = "QUAESTOR_URL must point to a loopback address for sensitive-log sync",
};

}

portus::Json fetch_export(const std::string& base_url, const DateRange& range, const runtime::StopFlag& stop) {
	const net::WebUrl base = parse_loopback_url(base_url, kRefusals);
	const portus::FetchResponse response = net::call_service({
		.url = base.origin() + "/v1/integrations/memoria/spending-logs?date_from=" + range.from + "&date_to=" + range.to,
		.headers = { { "Accept", "application/json" } }, .body = std::nullopt,
		.timeout_ms = kTimeoutMs, .max_answer_bytes = kMaxAnswerBytes,
	}, stop);
	if (!response.ok()) {
		throw std::runtime_error("Quaestor spending-log export failed (" + std::to_string(response.status) + "): " + js::slice_units(portus::utf8_decode_lossy(response.body), kMaxDetailUnits));
	}
	return check_export(net::service_json(response));
}

}
