// Domain: discord-integration
#pragma once
//動いている Bot の組み立て: つなぎ・出来事の受け持ち・決まった間隔の仕事
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include <portus/thread_pool.hpp>

#include "discord/bot.hpp"
#include "discord/event_desk.hpp"
#include "discord/gateway.hpp"
#include "discord/message_router.hpp"
#include "discord/rest.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::discord {

class Bot::Live {
public:
	Live(const BotDeps& deps, const std::string& token, std::atomic<bool>& is_ready);

	void start() { gateway_.start(); }
	void stop();
	[[nodiscard]] const Desk& desk() const { return desk_; }

private:
	[[nodiscard]] EventHandlers handlers();
	[[nodiscard]] std::optional<std::string> find_gateway();
	void become_ready(const std::string& application_id);
	void prepare_guild(const std::string& application_id);
	void start_schedules();
	//裏で動かす。溜まりすぎていれば、記録を残して捨てる
	void hand_over(std::unique_ptr<portus::ThreadPool>& workers, const char* what, std::function<void()> work);

	const BotDeps& deps_;
	std::atomic<bool>& is_ready_;
	const std::string api_base_;
	Rest rest_;
	ChannelBook channels_;
	Messenger messenger_;
	const Desk desk_;
	const OwnApi own_api_;
	const RouterDeps router_;
	const InteractionDeps interactions_;
	EventDesk events_;
	runtime::PeriodicTask guild_wait_;
	runtime::PeriodicTask monitor_;		//どれかが長く掛かっても、ほかの時刻を逃さないように分ける
	runtime::PeriodicTask news_;
	runtime::PeriodicTask diary_;
	runtime::PeriodicTask morning_recommendations_;
	runtime::PeriodicTask books_;
	std::unique_ptr<portus::ThreadPool> talks_;		//発言の登録 (LLM を待つ)
	std::unique_ptr<portus::ThreadPool> answers_;	//コマンドとボタン。3 秒のうちに返すので、上のものと分ける
	std::unique_ptr<portus::ThreadPool> ordered_;	//出来事を届いた順に受ける 1 本
	Gateway gateway_;								//上の全部へ渡すので最後に置く
};

}
