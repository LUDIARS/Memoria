// Domain: furusato-gifts
#include "furusato/routes.hpp"

#include "http/reply.hpp"

namespace memoria::server::furusato {

namespace {

constexpr const char* kScreen = "/ui/userapps/furusato";
constexpr int kSeeOther = 303;

//しおりやメモに残った前の番地から来ても、新しい画面が開くように
portus::Reply go_to_screen(portus::RequestContext&) {
	portus::Reply reply = http::text_reply("", kSeeOther);
	http::set_header(reply, "location", kScreen);
	return reply;
}

}

http::Routes page_routes() {
	return { portus::RouteDef("GET", "", go_to_screen), portus::RouteDef("GET", "/", go_to_screen) };
}

}
