// Domain: discord-integration
#include "discord/interactions.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <string_view>
#include <utility>

#include <portus/util.hpp>

#include "discord/book_commands.hpp"
#include "discord/message_router.hpp"
#include "discord/settings.hpp"
#include "discord/task_links.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "js/lower_case.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr const char* kNotAllowed = "この操作は許可されていません。";
constexpr std::size_t kMaxListed = 20;
constexpr std::size_t kMaxDetailsUnits = 100;
constexpr std::size_t kMaxAnswerUnits = 2000;

bool contains(const Json& text, const std::string& lowered) {
	return js::to_lower_case(text.as_string()).find(lowered) != std::string::npos;
}

std::string task_lines(const Json& task) {
	const std::string& due = task.at("due_at").as_string();
	const std::string& category = task.at("category").as_string();
	std::string text = std::string("\n") + (task.at("status").as_string() == "doing" ? "▶" : "・") + " #" + js::to_string(task.at("id")) + (category.empty() ? "" : " [" + category + "]") + " "
		+ task.at("title").as_string() + (due.empty() ? "" : " 期日:" + js::slice_units(due, 10));
	if (!task.at("details").as_string().empty()) {
		const std::string details = js::collapse_whitespace(task.at("details").as_string());
		const std::string shown = js::slice_units(details, kMaxDetailsUnits);
		text += "\n    " + shown + (shown.size() < details.size() ? "…" : "");
	}
	return text;
}

//済んでいないタスクのうち、言葉に当たるもの。言葉が無ければ今日が期限のもの
std::string found_tasks_text(const InteractionDeps& deps, const std::string& query, std::int64_t now_ms) {
	constexpr double kMaxRead = 200;
	const std::string today = js::local_date(now_ms);
	const std::string lowered = js::to_lower_case(query);
	std::vector<Json> tasks = deps.list_tasks(kMaxRead);
	std::erase_if(tasks, [&](const Json& task) {
		if (task.at("status").as_string() == "done") return true;
		if (query.empty()) return !task.at("due_at").as_string().starts_with(today);
		return !contains(task.at("title"), lowered) && !contains(task.at("details"), lowered) && !contains(task.at("category"), lowered);
	});
	const std::string label = query.empty() ? "今日期限 (" + today + ")" : "\"" + query + "\" の検索結果";
	if (tasks.empty()) return "(" + label + " — 該当タスクなし)";
	std::string text = "**Memoria タスク — " + label + "**\n";
	for (std::size_t i = 0; i < std::min(tasks.size(), kMaxListed); ++i) text += task_lines(tasks[i]);
	if (tasks.size() > kMaxListed) text += "\n\n…他 " + std::to_string(tasks.size() - kMaxListed) + " 件";
	return js::slice_units(text + "\n\n" + std::to_string(tasks.size()) + " 件", kMaxAnswerUnits);
}

void run_command(const InteractionDeps& deps, const Settings& settings, const Interaction& interaction, Answer& answer) {
	const std::string& command = interaction.command;
	const Json& options = interaction.options;
	if (command == "recommend") {
		if (!settings.handles_recommendations) return answer.say_privately("おすすめは無効化されています");
		answer.think();
		answer.complete(text_message(recommendations_text(deps.recommendations)));
	} else if (command == "task") {
		answer.say(deps.api.add_task({ .title = options.at("text").as_string(), .details = {}, .due_at = options.at("due"), .category = {} }).summary);
	} else if (command == "memo") {
		answer.say(deps.api.add_memo(options.at("text").as_string()).summary);
	} else if (command == "mmtask" || is_book_command(command)) {
		if (!settings.is_self(interaction.user_id)) return answer.say_privately(kNotAllowed);
		if (command == "mmtask") answer.say_privately(found_tasks_text(deps, options.at("query").as_string(), portus::now_ms()));
		else run_book_command(deps.books, interaction, answer);
	}
}

//「完了」のボタン
void finish_task(const InteractionDeps& deps, const Interaction& interaction, Answer& answer) {
	const double task_id = js::to_number(Json(std::string_view(interaction.button_id).substr(std::string_view(kFinishTaskButton).size())));
	if (!std::isfinite(task_id) || task_id <= 0) return answer.say_privately("タスクIDが不正です。");
	const std::string& message_id = interaction.message.at("id").as_string();
	const std::optional<TaskLink> link = deps.desk.database.with([&](db::Database& db) { return link_of_reply(db, message_id); });
	if (!link || link->task_id != task_id) return answer.say_privately("対応するタスクが見つかりません。");
	if (!deps.api.finish_task(task_id)) return answer.say_privately("タスク完了に失敗しました。");

	//ここからは飾り。失敗しても、済みにしたことは変わらない
	const auto try_step = [&](const char* what, const auto& step) {
		try {
			step();
		} catch (const std::exception& error) {
			deps.desk.log.warn(std::string("[discord] ") + what + ": " + error.what());
		}
	};
	Messenger& messenger = deps.desk.messenger;
	try_step("could not mark the message", [&] { messenger.add_check_mark(interaction.channel_id, link->source_message_id); });
	try_step("could not answer the button", [&] {
		Json message = text_message(interaction.message.at("content").as_string() + "\n\n✅ 完了にしました");
		message.set("components", Json::array());
		answer.replace_message(std::move(message));
	});
	try_step("could not delete the reply", [&] { messenger.remove(interaction.channel_id, message_id); });
	deps.desk.database.with([&](db::Database& db) { forget_link(db, task_id); });
}

void run(const InteractionDeps& deps, const Interaction& interaction, Answer& answer) {
	const Settings settings = settings_from(deps.desk.database.with(settings::load));
	if (interaction.button_id.empty()) return run_command(deps, settings, interaction, answer);
	const std::optional<BookRating> rating = read_rating_button(interaction.button_id);
	const bool finishes_task = interaction.button_id.starts_with(kFinishTaskButton);
	if (!rating && !finishes_task) return;
	if (!settings.is_self(interaction.user_id)) return answer.say_privately(kNotAllowed);
	if (rating) rate_book(deps.books, *rating, answer);
	else finish_task(deps, interaction, answer);
}

}

void handle_interaction(const InteractionDeps& deps, const Interaction& interaction) {
	Answer answer(deps.desk.messenger, interaction);
	try {
		run(deps, interaction, answer);
	} catch (const std::exception& error) {
		deps.desk.log.warn(std::string("[discord] interaction failed: ") + error.what());
		answer.say_privately(interaction.button_id.starts_with(kFinishTaskButton) ? "処理に失敗しました。" : "処理に失敗しました");
	}
}

}
