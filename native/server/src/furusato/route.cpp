// Domain: furusato-gifts
#include "furusato/route.hpp"

#include "furusato/request_body.hpp"

namespace memoria::server::furusato {

portus::RouteDef route(const GiftAppDeps& deps, const char* method, const char* path, Handler handler) {
	return portus::RouteDef(method, path, [deps, handler](portus::RequestContext& ctx) {
		try {
			return handler(deps, ctx);
		} catch (const NullBody& error) {
			return refusal(error.what(), 400);
		}
	});
}

}
