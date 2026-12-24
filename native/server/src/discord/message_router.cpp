// Domain: discord-integration
#include "discord/message_router.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <optional>
#include <string_view>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "discord/layout.hpp"
#include "discord/task_links.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/utf8.hpp"
#include "llm/reply_json.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr int kGreen = 3;
constexpr int kClassifyTimeoutMs = 30'000;

struct Message {
	std::string id;
	std::string channel_id;
	std::string text;
	Channel channel;
	std::optional<Photo> photo;
};

struct Reading {
	std::string action = "none";
	NewTask task;
};

const Json& author_id_of(const Json& message) {
	return message.at("author").at("id");
}

bool is_managed(const settings::Values& values, const Settings& settings, const Channel& channel) {
	const std::string category = values.text(kCategoryKey);
	if (category.empty() || channel.parent_id != category) return false;
	const std::array<std::pair<const char*, bool>, 5> kinds = { {
		{ "task", settings.handles_tasks }, { "memo", settings.handles_memos }, { "bookmark", settings.handles_bookmarks }, { "meal", settings.handles_meals }, { "recommend", settings.handles_recommendations },
	} };
	return std::ranges::any_of(kinds, [&](const auto& kind) { return kind.second && channel_id_for(values, kind.first) == channel.id; });
}

std::optional<Photo> first_photo(const Json& attachments) {
	for (const Json& file : attachments.items()) {
		const std::string& type = file.at("content_type").as_string();
		if (type.starts_with("image/")) return Photo{ file.at("url").as_string(), file.at("filename").as_string(), type };
	}
	return std::nullopt;
}

//何をしてほしいのかを LLM に読ませる。読めなければ "none"
Reading read_intent(llm::Runner& llm, const std::string& text) {
	Reading reading;
	reading.task.title = text;
	const std::string prompt =
		"あなたはライフログ Bot のルーターです。次のメッセージを task/memo/bookmark/recommend のいずれかに分類し、JSON のみで答えてください。\n"
		"task=締切のある予定/やること, memo=締切のないメモ, recommend=おすすめ要求, bookmark=保存したいURL。\n"
		"task の場合は内容を解釈して title(簡潔な見出し) / category(下記ルール) / due_at(ISO8601 か null) / details(補足、無ければ空) を埋めること。\n"
		"【カテゴリ命名ルール】"
		" (1)人間が手で行う確認・検証・チェック・レビュー作業は\"確認作業\"を必ず含める。"
		" (2)プロジェクト開発タスクはプロジェクト正式名をカテゴリにする"
		" (例: PrivateGame / Tirocinium / Memoria / Discutere / Concordia 等。略称・「開発」接尾語は使わない)。"
		" (3)複数カテゴリはカンマ区切り。(4)上記に当てはまらなければ空。\n"
		"形式: {\"action\":\"task|memo|bookmark|recommend|none\",\"title\":\"...\",\"due_at\":\"ISO8601 or null\",\"category\":\"...\",\"details\":\"...\"}\n\nメッセージ: " + text;
	try {
		const std::string reply = llm.run({ .task = llm::Task::discord_route, .prompt = prompt, .tools = {}, .timeout_ms = kClassifyTimeoutMs });
		const Json read = llm::parse_json(llm::json_part(reply));
		constexpr std::array<std::string_view, 4> kActions = { "task", "memo", "bookmark", "recommend" };
		const std::string& action = read.at("action").as_string();
		if (std::ranges::find(kActions, action) != kActions.end()) reading.action = action;
		if (const std::string& title = read.at("title").as_string(); !title.empty()) reading.task.title = title;
		reading.task.details = read.at("details").as_string();
		if (read.at("category").is_string()) reading.task.category = read.at("category");
		if (read.at("due_at").is_string()) reading.task.due_at = read.at("due_at");
	} catch (const std::exception&) {
		return { .action = "none", .task = { .title = text } };
	}
	return reading;
}

//登録したら、返信する中身。何もしないなら nullopt
std::optional<Registered> register_message(const RouterDeps& deps, const Settings& settings, const Message& message) {
	const OwnApi& api = deps.api;
	const std::string& text = message.text;
	const std::string& place = message.channel.name;
	const std::string url = first_web_address(text);
	if (place == "task" && settings.handles_tasks) {
		return api.add_task(settings.uses_ai && !text.empty() ? read_intent(deps.llm, text).task : NewTask{ .title = text });
	}
	if (place == "memo" && settings.handles_memos) return api.add_memo(text);
	if (place == "bookmark" && settings.handles_bookmarks && !url.empty()) return api.add_bookmark(url);
	if (message.photo && settings.handles_meals) return api.add_meal(*message.photo, text);
	if (!url.empty() && settings.handles_bookmarks) return api.add_bookmark(url);
	if (!settings.uses_ai || text.empty()) return std::nullopt;

	const Reading reading = read_intent(deps.llm, text);
	if (reading.action == "task" && settings.handles_tasks) return api.add_task(reading.task);
	if (reading.action == "memo" && settings.handles_memos) return api.add_memo(reading.task.title);
	if (reading.action == "recommend" && settings.handles_recommendations) return Registered{ recommendations_text(deps.recommendations), std::nullopt };
	return std::nullopt;
}

//飾りの失敗で、済みにしたことまで取り消さない
template <class Step>
void try_step(const RouterDeps& deps, const char* what, const Step& step) {
	try {
		step();
	} catch (const std::exception& error) {
		deps.desk.log.warn(std::string("[discord] ") + what + ": " + error.what());
	}
}

//元の発言に印を付け、Bot の返信を消す
bool finish_linked_task(const RouterDeps& deps, const TaskLink& link, const std::string& channel_id) {
	if (!deps.api.finish_task(link.task_id)) return false;
	Messenger& messenger = deps.desk.messenger;
	try_step(deps, "could not mark the message", [&] { messenger.add_check_mark(channel_id, link.source_message_id); });
	if (!link.reply_message_id.empty()) try_step(deps, "could not delete the reply", [&] { messenger.remove(channel_id, link.reply_message_id); });
	deps.desk.database.with([&](db::Database& db) { forget_link(db, link.task_id); });
	return true;
}

//Bot の「登録しました」に返信したら、そのタスクを済みにする
bool finish_by_reply(const RouterDeps& deps, const Settings& settings, const Json& data) {
	const std::string& replied = data.at("message_reference").at("message_id").as_string();
	if (!settings.handles_tasks || replied.empty()) return false;
	const std::optional<TaskLink> link = deps.desk.database.with([&](db::Database& db) { return link_of_reply(db, replied); });
	return link && finish_linked_task(deps, *link, data.at("channel_id").as_string());
}

std::string reply_with(const RouterDeps& deps, const Message& message, const Registered& made) {
	Json reply = text_message(made.summary);
	if (made.task_id) reply.set("components", button_row(Json::array({ button(kFinishTaskButton + js::to_string(Json(*made.task_id)), "完了", kGreen) })));
	try {
		return deps.desk.messenger.reply_to(message.channel_id, message.id, std::move(reply));
	} catch (const std::exception& error) {
		deps.desk.log.warn(std::string("[discord] could not reply: ") + error.what());
		return "";
	}
}

}

std::string first_web_address(const std::string& text) {
	for (std::size_t at = text.find("http"); at != std::string::npos; at = text.find("http", at + 1)) {
		std::size_t start = at + 4;
		if (start < text.size() && text[start] == 's') ++start;
		if (text.compare(start, 3, "://") != 0) continue;
		start += 3;
		std::size_t end = start;
		while (end < text.size() && js::whitespace_at(text, end) == 0 && std::string_view("<>\"')").find(text[end]) == std::string_view::npos) ++end;
		if (end > start) return text.substr(at, end - at);
	}
	return "";
}

void handle_message(const RouterDeps& deps, const Json& data) {
	const settings::Values values = deps.desk.database.with(settings::load);
	const Settings settings = settings_from(values);
	if (data.at("author").at("bot").as_bool() || !settings.is_self(author_id_of(data).as_string())) return;
	if (finish_by_reply(deps, settings, data)) return;

	const std::optional<Channel> channel = deps.channels.find(data.at("channel_id").as_string());
	if (!channel || !is_managed(values, settings, *channel)) return;
	const Message message = {
		.id = data.at("id").as_string(), .channel_id = channel->id, .text = std::string(portus::ecma_trim(data.at("content").as_string())), .channel = *channel, .photo = first_photo(data.at("attachments")),
	};
	const std::optional<Registered> made = register_message(deps, settings, message);
	if (!made) return;
	const std::string reply_id = reply_with(deps, message, *made);
	if (!made->task_id) return;
	const TaskLink link = { *made->task_id, message.channel_id, message.id, reply_id, js::iso_string(static_cast<double>(portus::now_ms())) };
	deps.desk.database.with([&](db::Database& db) { remember_link(db, link); });
}

void handle_reaction(const RouterDeps& deps, const Json& data) {
	const Json& member = data.at("member").at("user").at("id");
	const Settings settings = settings_from(deps.desk.database.with(settings::load));
	if (!settings.is_self((member.is_string() ? member : data.at("user_id")).as_string())) return;
	constexpr std::array<std::string_view, 4> kChecks = { "✅", "☑️", "✔️", "white_check_mark" };
	if (std::ranges::find(kChecks, data.at("emoji").at("name").as_string()) == kChecks.end()) return;
	const std::optional<TaskLink> link = deps.desk.database.with([&](db::Database& db) { return link_of_source(db, data.at("message_id").as_string()); });
	if (link) (void)finish_linked_task(deps, *link, data.at("channel_id").as_string());
}

}
