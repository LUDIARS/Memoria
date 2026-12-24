// Domain: http-api
#include "http/waiting_limit.hpp"

#include <latch>
#include <stdexcept>
#include <thread>
#include <vector>

#include "http/reply.hpp"
#include "test.hpp"

using namespace memoria::server::http;

namespace {

constexpr RouteName kSlow[] = { { "POST", "/api/slow/{id}" }, { "GET", "/api/slow" } };

int call(const Routes& routes, std::string_view method, std::string_view path) {
	for (const portus::RouteDef& route : routes) {
		if (route.method != method || route.path != path) continue;
		portus::RequestContext ctx;
		return route.handler(ctx).status;
	}
	return 404;
}

}

TEST(waiting_limit_leaves_threads, "待つ経路: 上限を超えた要求は待たせずに断り、ほかの経路は止めない") {
	std::latch started(2);
	std::latch finish(1);
	const auto wait = [&](portus::RequestContext&) {
		started.count_down();
		finish.wait();
		return json_reply(portus::Json::object());
	};
	const auto quick = [](portus::RequestContext&) { return json_reply(portus::Json::object()); };
	const Routes routes = limit_waiting({ { "POST", "/api/slow/{id}", wait }, { "GET", "/api/slow", quick }, { "GET", "/api/health", quick } }, kSlow, 2);

	std::vector<int> answers(2);
	{
		std::vector<std::jthread> requests;
		for (int& answer : answers) requests.emplace_back([&routes, &answer] { answer = call(routes, "POST", "/api/slow/{id}"); });
		started.wait();
		CHECK(call(routes, "POST", "/api/slow/{id}") == 503);
		CHECK(call(routes, "GET", "/api/slow") == 503);		//上限は、待つ経路の全部を合わせて数える
		CHECK(call(routes, "GET", "/api/health") == 200);
		finish.count_down();
	}
	for (const int answer : answers) CHECK(answer == 200);
	CHECK(call(routes, "GET", "/api/slow") == 200);
}

TEST(waiting_limit_frees_after_exception, "待つ経路: 例外で終わっても、空きを返す") {
	const auto fail = [](portus::RequestContext&) -> portus::Reply { throw std::runtime_error("no answer"); };
	const Routes routes = limit_waiting({ { "GET", "/api/slow", fail } }, std::span(kSlow).subspan(1), 1);
	for (int i = 0; i < 3; ++i) {
		bool is_thrown = false;
		try {
			call(routes, "GET", "/api/slow");
		} catch (const std::runtime_error&) {
			is_thrown = true;
		}
		CHECK(is_thrown);
	}
}

TEST(waiting_limit_unknown_route, "待つ経路: 表に無い名前は、起動のときに分かる") {
	bool is_refused = false;
	try {
		(void)limit_waiting({}, kSlow, 1);
	} catch (const std::logic_error&) {
		is_refused = true;
	}
	CHECK(is_refused);
}
