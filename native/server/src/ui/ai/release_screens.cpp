// Domain: web-frontend
#include <array>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/ai/release_settings_view.hpp"
#include "ui/ai/release_view.hpp"
#include "ui/ai/screens.hpp"
#include "ui/refusal_words.hpp"
#include "ui/source_settings/source_config.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using portus::Reply;
using source_settings::IssueWord;

namespace {

constexpr std::array kIssueWords = std::to_array<IssueWord>({
	{ "refreshHour", "巡回する時刻は 0〜23 の整数で入力してください" }, { "versionsPerSource", "版の数は 1〜10 の整数で入力してください" }, { "sources", "監視するサイトは 40 件までです" },
	{ "name", "名前を 80 文字までで入力してください" }, { "url", "URL が正しくありません。http(s) の番地を、GitHub の種類なら https://github.com/<owner>/<repo> の形で入力してください" },
	{ "notesUrlTemplate", "リリースノートの URL が正しくありません" }, { "includePattern", "絞り込みの正規表現が正しくありません" },
});
constexpr source_settings::ConfigApi kConfigApi{ "/api/release-watch/config", kIssueWords };

Reply show(Visit& visit) {
	return visit.show({ .tab = "ai", .sub = "releases", .body = release_digest(visit, visit.get("/api/release-watch/digest")), .styles = { "ai.css" } });
}

Reply refresh(Visit& visit) {
	send_in_words(visit, "POST", address("/api/release-watch/refresh", { { "source", visit.form().text("source") } }), {}, {
		{ "release crawl already running", "いま巡回しています。終わるまで待ってください" }, { "unknown source", "このサイトは、もう監視していません" },
	});
	return visit.go(kReleasePath, "更新しました");
}

Reply show_settings(Visit& visit) {
	const Json config = visit.get(kConfigApi.address);
	const std::string id = visit.query("source");
	const Json blank = Json::object({ { "kind", "github_releases" }, { "enabled", true } });
	const Json opened = id.empty() ? Json() : source_settings::opened_source(config, id, blank);
	return visit.show({ .tab = "ai", .sub = "releases", .body = release_settings(config), .detail = opened.is_null() ? Html() : release_source_editor(opened, id), .styles = { "ai.css" } });
}

Reply save_settings(Visit& visit) {
	const Form& form = visit.form();
	Json config = visit.get(kConfigApi.address);
	config.set("enabled", form.has("enabled"));
	config.set("refreshHour", form.number_or_null("hour"));
	config.set("versionsPerSource", form.number_or_null("versions"));
	source_settings::save_config(visit, kConfigApi, config);
	return visit.go(kReleaseSettingsPath, "保存しました");
}

Reply save_source(Visit& visit) {
	const Form& form = visit.form();
	const std::string id = source_settings::id_to_save(visit.variable("id"));
	const Json source = Json::object({
		{ "id", id }, { "name", form.trimmed("name") }, { "kind", form.text("kind") }, { "url", form.trimmed("url") },
		{ "notesUrlTemplate", form.text_or_null("notes") }, { "includePattern", form.text_or_null("pattern") }, { "enabled", form.has("enabled") },
	});
	source_settings::save_config(visit, kConfigApi, source_settings::with_source(visit.get(kConfigApi.address), source));
	return visit.go(address(kReleaseSettingsPath, { { "source", id } }), "保存しました");
}

Reply erase_source(Visit& visit) {
	source_settings::save_config(visit, kConfigApi, source_settings::without_source(visit.get(kConfigApi.address), visit.variable("id")));
	return visit.go(kReleaseSettingsPath, "外しました");
}

}

void add_release_screens(Screens& screens) {
	const std::string path = kReleasePath;
	const std::string settings = kReleaseSettingsPath;
	screens.show(path, show);
	screens.act(path + "/refresh", refresh);
	screens.show(settings, show_settings);
	screens.act(settings, save_settings);
	screens.act(settings + "/sources/{id}/save", save_source);
	screens.act(settings + "/sources/{id}/delete", erase_source);
}

}
