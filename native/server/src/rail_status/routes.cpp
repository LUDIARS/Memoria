// Domain: feed-ingestion
#include "rail_status/routes.hpp"

#include "http/reply.hpp"

namespace memoria::server::rail_status {

http::Routes routes(const Board& board) {
	return { portus::RouteDef("GET", "/api/rail-status/kanto", [&board](portus::RequestContext&) { return http::json_reply(board.state()); }) };
}

}
