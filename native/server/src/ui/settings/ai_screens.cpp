// Domain: web-frontend
#include "ui/settings/ai_screens.hpp"

#include <string>
#include <utility>

#include <portus/json.hpp>

#include "ui/settings/auto_flags.hpp"
#include "ui/settings/model_rows.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/settings/ai";
constexpr const char* kLlmApi = "/api/llm/config";
constexpr const char* kFlagsApi = "/api/privacy/settings";

Html program_fields(const Json& config) {
	const Json& bins = config.at("bins");
	Html fields = text_field({ .name = "claude", .label = "claude", .value = bins.at("claude").as_string(), .placeholder = "claude" });
	fields += text_field({ .name = "gemini", .label = "gemini", .value = bins.at("gemini").as_string(), .placeholder = "gemini" });
	fields += text_field({ .name = "codex", .label = "codex", .value = bins.at("codex").as_string(), .placeholder = "codex" });
	fields += text_field({ .name = "git_bash_path", .label = "git-bash (Windows だけ)", .value = config.at("git_bash_path").as_string(), .placeholder = "C:\\Program Files\\Git\\bin\\bash.exe" });
	return html(R"(<p class="muted">コマンドの場所です。名前だけで動くなら、そのままで構いません。git-bash は、Windows で Claude CLI が見つけられないときだけ書きます (空なら環境変数 <code>CLAUDE_CODE_GIT_BASH_PATH</code>)。</p><div class="fields">{}</div>)", fields);
}

Reply show(Visit& visit) {
	const Json llm = visit.get(kLlmApi);
	const Json flags = visit.get(kFlagsApi).at("settings");
	const Json& runtime = llm.at("runtime");

	Html body = setting_form({ .id = "auto-flags", .title = "🚦 AI の自動処理", .action = std::string(kPath) + "/auto",
		.fields = html(R"(<p class="muted">AI をまだ用意していないときや、記録だけを溜めたいときは切ってください。切っても、各画面の「再要約」「日記を生成」などのボタンは使えます。</p>{}<h3>この PC の記録</h3>{}{})",
			auto_flag_fields(flags), check_field("activity_app_sampling_enabled", "💻 PC アプリ使用統計 (30 秒おきに、いちばん前のアプリの名前を残す)", flags.at("activity_app_sampling_enabled").as_bool()),
			check_field("activity_steam_enabled", "🎮 Steam プレイ統計 (1 時間おきに、最近遊んだゲームを取る)", flags.at("activity_steam_enabled").as_bool())) });
	body += setting_form({ .id = "models", .title = "🤖 仕事ごとの LLM とモデル", .action = std::string(kPath) + "/models",
		.fields = html(R"(<p class="muted">次の仕事から効きます。検索などの道具が要る仕事で、道具を使えない LLM を選ぶと、道具なしで動きます。</p>{})", model_rows(llm)) });
	body += setting_form({ .id = "programs", .title = "🐚 CLI の場所", .action = std::string(kPath) + "/programs", .fields = program_fields(llm.at("config")) });
	body += html(R"(<section class="panel"><h2>🖥 この Memoria</h2><dl class="facts"><dt>ポート</dt><dd>{}</dd><dt>データ</dt><dd><code>{}</code></dd><dt>OS</dt><dd>{}</dd></dl></section>)",
		static_cast<int>(runtime.at("port").as_number()), runtime.at("data_dir").as_string(), runtime.at("platform").as_string());
	return visit.show({ .tab = "settings", .sub = "ai", .body = body, .styles = { "settings.css" }, .scripts = { "settings.js" } });
}

Reply save_flags(Visit& visit) {
	Json body = auto_flag_patch(visit.form());
	const Json records = checks_of(visit.form(), { "activity_app_sampling_enabled", "activity_steam_enabled" });
	for (const auto& [name, value] : records.members()) body.set(name, value);
	visit.send("PATCH", kFlagsApi, body);
	return visit.go(kPath, "保存しました");
}

Reply save_models(Visit& visit) {
	visit.send("PATCH", kLlmApi, Json::object({ { "tasks", chosen_models(visit.form(), visit.get(kLlmApi)) } }));
	return visit.go(kPath, "保存しました。次の仕事から効きます");
}

Reply save_programs(Visit& visit) {
	const auto path_or = [&](const char* name) {
		std::string path = visit.form().trimmed(name);
		return path.empty() ? std::string(name) : path;
	};
	visit.send("PATCH", kLlmApi, Json::object({
		{ "bins", Json::object({ { "claude", path_or("claude") }, { "gemini", path_or("gemini") }, { "codex", path_or("codex") } }) }, { "git_bash_path", visit.form().trimmed("git_bash_path") },
	}));
	return visit.go(kPath, "保存しました");
}

}

void add_ai_settings_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/auto", save_flags);
	screens.act(path + "/models", save_models);
	screens.act(path + "/programs", save_programs);
}

}
