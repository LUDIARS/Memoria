// Domain: web-frontend
#include <string>

#include <portus/json.hpp>

#include "ui/ai/screens.hpp"
#include "ui/format.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/ai/advice";

Reply show(Visit& visit) {
	const Json advice = visit.get("/api/ai/advice/latest").at("advice");
	const bool has_advice = !advice.is_null();
	const Html written = has_advice ? html(R"(<div class="panel written">{}</div>)", markdown(advice.at("body_md").as_string()))
		: empty_note("まだ助言がありません。直近 1 週間の日記・ニュース・傾向・おすすめ・タスクから、AI が「次にこうしたら」という助言を書きます。上のボタンで、今すぐ書かせられます。");
	return visit.show({
		.tab = "ai", .sub = "advice",
		.body = html(R"(<div class="toolbar"><h2>💡 AIアドバイス</h2><span class="muted">{}</span><span class="grow"></span><form class="inline" method="post" action="{}"><button data-while="書いています… 数分かかることがあります">{}</button></form></div>{})",
			has_advice ? calendar_day(advice.at("for_date").as_string()) : "", Link(std::string(kPath) + "/write"), has_advice ? "↻ 今すぐ書き直す" : "✨ 今すぐ書かせる", written),
		.styles = { "ai.css" },
	});
}

Reply write(Visit& visit) {
	visit.send("POST", "/api/ai/advice/run-now", Json::object());
	return visit.go(kPath, "AIアドバイスを書きました");
}

}

void add_advice_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.act(std::string(kPath) + "/write", write);
}

}
