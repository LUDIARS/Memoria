// Domain: line-integration
#include "line_relay/conversation.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <string>
#include <vector>

#include "line_relay/commands.hpp"
#include "line_relay/links.hpp"
#include "line_relay/messages.hpp"
#include "line_relay/pending.hpp"
#include "line_relay/text.hpp"

namespace memoria::server::line_relay {

namespace {

constexpr std::size_t kTasksShown = 10;
constexpr std::size_t kTaskTitleShown = 60;
constexpr std::size_t kMaxTaskTitle = 200;
constexpr std::size_t kMaxDiaryLine = 1000;

const std::string kUsage =
	"Memoria でできること:\n"
	"・タスク ○○ … タスクを 1 件足す\n"
	"・きょうのタスク … 今日の未完了タスクを見る\n"
	"・にっき ○○ … 今日の日記に一言足す";
const std::string kLinkGuide =
	"このトークはまだ Memoria とつながっていません。"
	"Memoria の設定「🏠 帰宅・出発 / LINE」の「LINE 連携 (Concordia 経由)」で 6 桁のコードを出して、"
	"「つなぐ 123456」のように送ってください。";

Answer say(const std::string& text) {
	Answer out;
	out.messages.push_back(text_message(text));
	return out;
}

class Conversation {
public:
	Conversation(const ConversationDeps& deps, const std::string& talk, std::int64_t now_ms) : deps_(deps), talk_(talk), now_ms_(now_ms) {}

	Answer hear(const std::string& text) const {
		const Command command = parse_command(text);
		if (command.type == CommandType::link) return link(command.argument);
		if (!is_linked()) return say(kLinkGuide);
		switch (command.type) {
			case CommandType::today_tasks: return today_tasks();
			case CommandType::task: return ask_to_add_task(command.argument);
			case CommandType::diary: return ask_to_add_diary(command.argument);
			case CommandType::link: case CommandType::unknown: break;
		}
		return say(kUsage);
	}

	Answer press(const std::string& data) const {
		if (!is_linked()) return say(kLinkGuide);
		const std::optional<ConfirmAnswer> pressed = parse_answer(data);
		if (!pressed) return say("このボタンは使えません。");
		const std::optional<Pending> pending = deps_.database.with([&](db::Database& db) { return take_pending(db, talk_, pressed->pending_id, now_ms_); });
		if (!pending) return say("このボタンはもう使えません。もう一度送ってください。");
		if (!pressed->is_yes) return say("やめました。");
		return carry_out(*pending);
	}

	Answer greet() const { return say("Memoria です。\n" + (is_linked() ? kUsage : kLinkGuide)); }

	Answer leave() const {
		Answer out;
		out.is_unlinked = deps_.database.with([&](db::Database& db) { return forget_talk(db, talk_); });
		return out;
	}

private:
	[[nodiscard]] bool is_linked() const {
		return deps_.database.with([&](db::Database& db) { return line_relay::is_linked(db, talk_); });
	}

	Answer link(const std::string& code) const {
		switch (deps_.database.with([&](db::Database& db) { return redeem_link_code(db, talk_, code, now_ms_); })) {
			case Redeemed::linked: {
				Answer out = say("Memoria とつながりました。\n" + kUsage);
				out.is_linked = true;
				return out;
			}
			case Redeemed::expired: return say("このコードは有効期限が切れています。Memoria の設定で新しいコードを出してください。");
			case Redeemed::used: return say("このコードはもう使われています。Memoria の設定で新しいコードを出してください。");
			case Redeemed::unknown: break;
		}
		return {};		//「つなぐ」はほかのサービスへも回るので、知らないコードには黙る
	}

	Answer today_tasks() const {
		const std::vector<std::string> titles = deps_.actions.list_today_tasks(now_ms_);
		if (titles.empty()) return say("今日締切・期限切れの未完了タスクはありません。");
		std::string text = "今日の未完了タスク (" + std::to_string(titles.size()) + " 件)";
		for (std::size_t i = 0; i < std::min(titles.size(), kTasksShown); ++i) text += "\n・" + first_characters(one_line(titles[i]), kTaskTitleShown);
		if (titles.size() > kTasksShown) text += "\n…ほか " + std::to_string(titles.size() - kTasksShown) + " 件";
		return say(text);
	}

	Answer ask_to_add_task(const std::string& title) const {
		if (title.empty()) return say("「タスク 牛乳を買う」のように、足したいことを続けて送ってください。");
		if (count_characters(title) > kMaxTaskTitle) return say("タスクは " + std::to_string(kMaxTaskTitle) + " 文字以内で送ってください。");
		return ask(PendingAction::task, title, "「" + title + "」をタスクに足しますか？");
	}

	Answer ask_to_add_diary(const std::string& line) const {
		if (line.empty()) return say("「にっき 散歩した」のように、足したいことを続けて送ってください。");
		if (count_characters(line) > kMaxDiaryLine) return say("日記は " + std::to_string(kMaxDiaryLine) + " 文字以内で送ってください。");
		return ask(PendingAction::diary, line, "今日の日記に足しますか？\n「" + line + "」");
	}

	Answer ask(PendingAction action, const std::string& text, const std::string& question) const {
		const std::string id = deps_.database.with([&](db::Database& db) { return add_pending(db, talk_, action, text, now_ms_); });
		Answer out;
		out.messages.push_back(confirm_message(question, id));
		return out;
	}

	Answer carry_out(const Pending& pending) const {
		const bool is_task = pending.action == PendingAction::task;
		try {
			if (is_task) return say("「" + deps_.actions.create_task(pending.text, pending.id, now_ms_) + "」をタスクに足しました。");
			deps_.actions.append_diary(pending.text, now_ms_);
			return say("今日の日記に足しました。");
		} catch (const std::exception&) {
			deps_.log.warn(std::string("[line-relay] ") + (is_task ? "task" : "diary") + " failed");		//理由の文には題名が入りうるので出さない
			return say("うまく足せませんでした。少し待ってからもう一度送ってください。");
		}
	}

	const ConversationDeps& deps_;
	const std::string& talk_;
	const std::int64_t now_ms_;
};

}

Answer answer(const ConversationDeps& deps, const Event& event, std::int64_t now_ms) {
	const Conversation conversation(deps, event.talk, now_ms);
	switch (event.type) {
		case EventType::text: return conversation.hear(event.content);
		case EventType::postback: return conversation.press(event.content);
		case EventType::greeting: return conversation.greet();
		case EventType::leave: return conversation.leave();
		case EventType::members: break;
	}
	return {};
}

}
