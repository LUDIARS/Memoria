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
constexpr const char* kActioFailure = "actio-unavailable";
constexpr const char* kStorageFailure = "storage-failed";
const std::string kSomethingFailed = "うまくできませんでした。少し待ってからもう一度送ってください。";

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

Answer say_failure(const std::string& text, const char* failure) {
	Answer out = say(text);
	out.failure = failure;
	return out;
}

class Conversation {
public:
	Conversation(const ConversationDeps& deps, const std::string& talk, const Moment& at) : deps_(deps), talk_(talk), at_(at) {}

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
		const std::optional<Pending> pending = deps_.database.with([&](db::Database& db) { return find_pending(db, talk_, pressed->pending_id, at_.now_ms); });
		//タスクの確認待ちは、足し終わるまで残す。相手 (Actio) の答えが分からないまま終わっても、同じ番号で送り直せば二つにならない
		if (pending && pressed->is_yes && pending->action == PendingAction::task) return add_task(*pending);
		if (!deps_.database.with([&](db::Database& db) { return take_pending(db, talk_, pressed->pending_id, at_.now_ms); })) return say("このボタンはもう使えません。もう一度送ってください。");
		return pressed->is_yes ? add_diary(*pending) : say("やめました。");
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
		switch (deps_.database.with([&](db::Database& db) { return redeem_link_code(db, talk_, code, at_.now_ms); })) {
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
		std::vector<std::string> titles;
		try {
			titles = deps_.actions.list_today_tasks(at_);
		} catch (const std::exception&) {
			deps_.log.warn("[line-relay] today's tasks failed");
			return say_failure(kSomethingFailed, kActioFailure);
		}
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
		const std::string id = deps_.database.with([&](db::Database& db) { return add_pending(db, talk_, action, text, at_.now_ms); });
		Answer out;
		out.messages.push_back(confirm_message(question, id));
		return out;
	}

	Answer add_task(const Pending& pending) const {
		std::string title;
		try {
			title = deps_.actions.create_task(pending.text, pending.id, at_);
		} catch (const std::exception&) {
			deps_.log.warn("[line-relay] task failed");		//理由の文には題名が入りうるので出さない
			Answer out;
			out.messages.push_back(confirm_message("足せたか確かめられませんでした。少し待ってから、もう一度「はい」を押してください (同じタスクは二つになりません)。", pending.id));
			out.failure = kActioFailure;
			return out;
		}
		deps_.database.with([&](db::Database& db) { remove_pending(db, pending.id); });
		return say("「" + title + "」をタスクに足しました。");
	}

	Answer add_diary(const Pending& pending) const {
		try {
			deps_.actions.append_diary(pending.text, at_.now_ms);
			return say("今日の日記に足しました。");
		} catch (const std::exception&) {
			deps_.log.warn("[line-relay] diary failed");
			return say_failure("うまく足せませんでした。少し待ってからもう一度送ってください。", kStorageFailure);
		}
	}

	const ConversationDeps& deps_;
	const std::string& talk_;
	const Moment at_;
};

}

namespace {

Answer answer_one(const ConversationDeps& deps, const Event& event, const Moment& at) {
	const Conversation conversation(deps, event.talk, at);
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

Answer answer(const ConversationDeps& deps, const Event& event, const Moment& at) {
	try {
		return answer_one(deps, event, at);
	} catch (const std::exception&) {
		deps.log.warn("[line-relay] event failed");		//理由の文には本文が入りうるので出さない
		Answer out = say_failure(kSomethingFailed, kStorageFailure);
		if (!event.reply_token) out.messages = portus::Json::array();
		return out;
	}
}

}
