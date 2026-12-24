// Domain: service-runtime
#include "unknown_addresses.hpp"

#include "http/reply.hpp"

namespace memoria::server {

http::Routes unknown_address_routes() {
	http::Routes table;
	for (const char* method : { "GET", "POST", "PUT", "PATCH", "DELETE", "OPTIONS" }) {
		table.emplace_back(method, "/{path:*}", [](portus::RequestContext&) { return http::not_found_reply(); });
	}
	return table;
}

}
