// Domain: service-runtime
#include "jobs/routes.hpp"

#include "http/reply.hpp"

namespace memoria::server::jobs {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

http::Routes routes(const Queues& queues) {
	return {
		RouteDef("GET", "/api/queue", [&queues](RequestContext&) {
			const FifoQueue::Status status = queues.summary.status();
			return http::json_reply(Json::object({ { "depth", status.depth }, { "running", status.is_running } }));
		}),
		RouteDef("GET", "/api/queue/items", [&queues](RequestContext&) { return http::json_reply(queues.snapshot()); }),
	};
}

}
