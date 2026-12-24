// Domain: web-frontend
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/ai/screens.hpp"
#include "ui/ai/source_refs.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/ai/seeds";

Html line(std::string_view text) {
	return text.empty() ? Html() : html(R"(<p class="muted">{}</p>)", text);
}

Html seed_row(const Json& seed) {
	const std::string action = std::string(kPath) + "/" + plain(seed.at("id"));
	const std::string& title = seed.at("title").as_string();
	const std::string& angle = seed.at("angle").as_string();
	const std::string& day = seed.at("for_date").as_string();
	const Html actions = html(R"(<div class="actions">{}{}</div>)",
		html(R"(<form class="inline" method="post" action="{}" data-part="screen"><button class="small" data-while="記事を書いています…">記事化を依頼する</button></form>)", Link(action + "/write")),
		action_button({ .action = action + "/dismiss", .label = "却下", .style = "ghost small", .question = "「" + title + "」を却下しますか？ 一覧には戻せません。", .part = "screen" }));
	return html(R"(<li id="seed-{}"><strong>{}</strong>{}{}{}{}{}</li>)", plain(seed.at("id")), title, line(angle.empty() ? "" : "アングル: " + angle), line(seed.at("summary").as_string()),
		source_badges(seed.at("source_refs")), line((day.empty() ? "" : "対象 " + day + " · ") + date_only(seed.at("created_at"))), actions);
}

Reply show(Visit& visit) {
	const Json seeds = visit.get("/api/ai/seeds?status=pending").at("seeds");
	Html rows;
	for (const Json& seed : seeds.items()) rows += seed_row(seed);
	return visit.show({
		.tab = "ai", .sub = "seeds",
		.body = rows.empty() ? empty_note("記事ネタはまだありません。毎朝 6:00 のダイジェストで、記事にできそうなネタが溜まります。") : html(R"(<p class="muted">{} 件。依頼すると、AI が 1 本の記事に書いて「AI記事」へ入れます (数分かかります)。</p><ul class="rows seeds">{}</ul>)", seeds.items().size(), rows),
		.styles = { "ai.css" },
	});
}

std::string api_of(const Visit& visit) {
	return "/api/ai/seeds/" + path_part(visit.variable("id"));
}

Reply write(Visit& visit) {
	visit.send("POST", api_of(visit) + "/request", Json::object());
	return visit.go(kPath, "記事にしました。「AI記事」にあります");
}

Reply dismiss(Visit& visit) {
	visit.send("POST", api_of(visit) + "/dismiss", Json::object());
	return visit.go(kPath, "却下しました");
}

}

void add_seed_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/{id}/write", write);
	screens.act(path + "/{id}/dismiss", dismiss);
}

}
