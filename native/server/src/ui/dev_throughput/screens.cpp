// Domain: web-frontend
#include "ui/dev_throughput/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/dev_throughput/throughput_view.hpp"
#include "ui/format.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using throughput_screen::kPath;

namespace {

constexpr const char* kApi = "/api/dev-throughput";
constexpr const char* kShownDays = "30";

Reply show(Visit& visit) {
	return visit.show(worklog_screen::plain_page("throughput", throughput_screen::throughput_view(visit, visit.get(address(kApi, { { "days", kShownDays } })), visit.query("after"))));
}

//集計は裏で始まるので、いまの集計の時刻を番地に入れ、それが変わるまで待つ
Reply collect(Visit& visit) {
	const Json status = visit.send("POST", std::string(kApi) + "/sync");
	const std::string finished = plain(status.at("lastFinishedAt"));
	return visit.go(address(kPath, { { "after", finished.empty() ? "none" : finished } }));
}

}

void add_dev_throughput_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.act(std::string(kPath) + "/collect", collect);
}

}
