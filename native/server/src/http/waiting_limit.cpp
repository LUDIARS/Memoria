// Domain: http-api
#include "http/waiting_limit.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "http/reply.hpp"

namespace memoria::server::http {

namespace {

//作ってから壊すまで、待つ一件として数える
class Waiting {
public:
	Waiting(std::atomic<std::size_t>& running, std::size_t limit) : running_(running), is_allowed_(running.fetch_add(1) < limit) {}
	~Waiting() { running_.fetch_sub(1); }
	Waiting(const Waiting&) = delete;
	Waiting& operator=(const Waiting&) = delete;

	bool is_allowed() const { return is_allowed_; }

private:
	std::atomic<std::size_t>& running_;
	bool is_allowed_;
};

portus::Reply too_many_waiting_reply() {
	portus::Reply reply = error_reply("時間の掛かる処理が重なっています。少し待ってから、もう一度試してください", 503);
	set_header(reply, "retry-after", "5");
	return reply;
}

}

Routes limit_waiting(Routes routes, std::span<const RouteName> names, std::size_t limit) {
	const auto running = std::make_shared<std::atomic<std::size_t>>(0);
	for (const RouteName& name : names) {
		const auto route = std::ranges::find_if(routes, [&](const portus::RouteDef& row) { return row.method == name.method && row.path == name.path; });
		if (route == routes.end()) throw std::logic_error("no such route: " + std::string(name.method) + " " + std::string(name.path));
		route->handler = [inner = std::move(route->handler), running, limit](portus::RequestContext& ctx) {
			const Waiting waiting(*running, limit);
			return waiting.is_allowed() ? inner(ctx) : too_many_waiting_reply();
		};
	}
	return routes;
}

}
