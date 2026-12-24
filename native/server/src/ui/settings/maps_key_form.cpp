// Domain: web-frontend
#include "ui/settings/maps_key_form.hpp"

#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/settings/api/maps";
constexpr const char* kSettingsPath = "/ui/settings/api";
constexpr int kBadRequest = 400;
constexpr int kBadGateway = 502;

struct Reason {
	std::string_view code;
	std::string_view text;
};
constexpr Reason kReasons[] = {
	{ "not_installed", "gcloud が見つかりません" },
	{ "not_authenticated", "先に gcloud auth login を実行してください" },
	{ "no_project", "先に gcloud config set project <PROJECT_ID> を実行してください" },
	{ "no_keys", "プロジェクトに地図の鍵がありません。Cloud Console で作ってください" },
	{ "no_string", "鍵の中身を取れませんでした (権限が足りないかもしれません)" },
	{ "exec_failed", "gcloud の実行に失敗しました" },
};

std::string failure_text(const Json& found) {
	const std::string& code = found.at("reason").as_string();
	std::string text = code;
	for (const Reason& reason : kReasons) {
		if (reason.code == code) text = reason.text;
	}
	const std::string& detail = found.at("error").as_string();
	return detail.empty() ? text : text + ": " + detail;
}

Reply save(Visit& visit) {
	const std::string key = visit.form().trimmed("apiKey");
	if (key.empty()) throw Refused(kBadRequest, "鍵を入力してください");
	visit.send("PATCH", "/api/maps/config", Json::object({ { "apiKey", key } }));
	return visit.back(kSettingsPath, "地図の鍵を保存しました");
}

//見つけた鍵は、サーバが設定に入れる。画面には出さない
Reply find(Visit& visit) {
	const Json found = visit.send("POST", "/api/maps/config/auto-fetch");
	if (!found.at("ok").as_bool()) throw Refused(kBadGateway, failure_text(found));
	return visit.back(kSettingsPath, "「" + plain(found.at("picked")) + "」を保存しました (プロジェクト: " + plain(found.at("project")) + ")");
}

}

Html maps_key_panel(const Visit& visit) {
	const bool is_set = visit.get("/api/maps/config").at("hasKey").as_bool();
	const Html find_button = html(R"(<form class="actions" method="post" action="{}" data-part="maps-key"><button class="ghost" data-while="gcloud に聞いています…">🔧 gcloud から取る</button>
<span class="muted">この PC の gcloud から、いまのプロジェクトの地図の鍵を探して保存します。</span></form>)", Link(std::string(kPath) + "/find"));
	return setting_form({ .id = "maps-key", .title = "🗺 Google Maps API key", .action = kPath,
		.fields = html(R"(<p class="muted">軌跡や食事の地図に使います。Google Cloud Console で Maps JavaScript API・Places API (New)・Geocoding API を使えるようにした鍵を入れてください。
地図はブラウザが直接読み込むので、鍵には API の制限を必ず付けてください。</p>{})",
			secret_field({ .name = "apiKey", .label = "API key", .is_set = is_set, .placeholder = "AIzaSy..." })),
		.after = find_button });
}

void add_maps_key_screens(Screens& screens) {
	const std::string path = kPath;
	screens.act(path, save);
	screens.act(path + "/find", find);
}

}
