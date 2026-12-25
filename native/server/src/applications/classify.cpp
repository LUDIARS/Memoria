// Domain: activity-tracking
#include "applications/classify.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/text.hpp"
#include "llm/reply_json.hpp"

namespace memoria::server::applications {

using portus::Json;

namespace {

constexpr int kReplyTimeoutMs = 60'000;
constexpr std::size_t kMaxTitles = 3;
constexpr std::size_t kMaxShownReply = 200;
constexpr std::string_view kKinds[] = { "game", "work", "browser", "messaging", "media", "creative", "other" };

//process.platform と同じ名前
#if defined(_WIN32)
constexpr const char* kPlatform = "win32";
#elif defined(__APPLE__)
constexpr const char* kPlatform = "darwin";
#else
constexpr const char* kPlatform = "linux";
#endif

std::string prompt_for(const Process& process) {
	std::string prompt = "あなたは PC アプリケーションを辞書化する係です。 次の情報からこの exe を 1 つの JSON オブジェクトで分類してください (前置き不要、 コードフェンス禁止)。\n"
		"スキーマ:\n"
		"{\n"
		"  \"name\": \"人間に分かるアプリ名 (例: Visual Studio Code, Discord, バルダーズゲート3)。日本語名があれば優先\",\n"
		"  \"kind\": \"下記 7 種類のいずれか必須: game | work | browser | messaging | media | creative | other\",\n"
		"  \"description\": \"1 文 (40〜100 文字) で「このアプリで何をするか」\"\n"
		"}\n"
		"kind の定義 (= ユーザの 1 日の集計に使うので **厳格**に判定):\n"
		"- game     : ビデオゲーム本体 (Steam ゲーム / スタンドアロン ゲーム / エミュレータ等)\n"
		"- work     : IDE / ターミナル / Office / 業務ツール / DB クライアント / SSH クライアント等\n"
		"- browser  : Chrome / Edge / Firefox / Brave 等のブラウザ本体\n"
		"- messaging: Discord / Slack / Teams / LINE / Skype / Telegram 等\n"
		"- media    : VLC / Spotify / YouTube アプリ / プレイヤー系\n"
		"- creative : Photoshop / Illustrator / Blender / DAW / 動画編集 等\n"
		"- other    : 上記に当てはまらない (= OS 標準 / システム / 分類困難)\n"
		"例:\n"
		"- \"Code.exe\" → {\"name\":\"Visual Studio Code\",\"kind\":\"work\",\"description\":\"プログラミング向けの軽量エディタ。\"}\n"
		"- \"BG3.exe\"  → {\"name\":\"バルダーズゲート3\",\"kind\":\"game\",\"description\":\"Larian Studios のターン制 RPG。\"}\n"
		"- \"Discord.exe\" → {\"name\":\"Discord\",\"kind\":\"messaging\",\"description\":\"友人とのチャット / 通話アプリ。\"}\n"
		"process_name: " + process.name + "\n"
		"platform: " + kPlatform + "\n";
	if (!process.recent_titles.empty()) {
		prompt += "recent_window_titles:\n";
		for (std::size_t i = 0; i < std::min(process.recent_titles.size(), kMaxTitles); ++i) prompt += "  - " + process.recent_titles[i] + "\n";
	}
	return prompt + "JSON のみを 1 行 (改行込みでも可) で返してください。";
}

Json parse_reply(const std::string& reply) {
	const std::string_view part = llm::json_part(reply);
	if (!portus::starts_with(part, "{") || !portus::ends_with(part, "}")) throw std::runtime_error("classify response not JSON: " + js::slice_units(part, kMaxShownReply));
	try {
		return llm::parse_json(part);
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string("classify response JSON parse: ") + error.what() + " (raw: " + js::slice_units(part, kMaxShownReply) + ")");
	}
}

}

Classification classify(const Process& process, llm::Runner& llm, const runtime::StopFlag& stop) {
	const Json reply = parse_reply(llm.run({ .task = llm::Task::app_classify, .prompt = prompt_for(process), .tools = {}, .timeout_ms = kReplyTimeoutMs, .stop = stop }));
	const auto field = [&](std::string_view key) { return std::string(portus::ecma_trim(reply.at(key).as_string())); };
	Classification found{ field("name"), portus::to_lower(field("kind")), field("description") };
	if (found.name.empty()) throw std::runtime_error("classify response missing name");
	if (std::ranges::find(kKinds, found.kind) == std::end(kKinds)) found.kind = "other";
	return found;
}

}
