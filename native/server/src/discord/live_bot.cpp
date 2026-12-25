// Domain: discord-integration
#include "discord/live_bot.hpp"

#include <chrono>
#include <exception>
#include <stdexcept>
#include <utility>

#include <portus/util.hpp>

#include "discord/commands.hpp"
#include "discord/layout.hpp"
#include "discord/settings.hpp"
#include "net/known_service.hpp"

namespace memoria::server::discord {

using portus::Json;
using runtime::PeriodicTask;

namespace {

constexpr const char* kOfficialApi = "https://discord.com/api";
constexpr const char* kApiVersion = "/v10";
constexpr std::chrono::seconds kGuildPatience{ 15 };
constexpr std::size_t kTalkWorkers = 2;
constexpr std::size_t kAnswerWorkers = 4;
constexpr std::size_t kMaxWaitingWork = 64;
constexpr std::size_t kMaxWaitingEvents = 4096;
constexpr int kUnauthorized = 401;

}

Bot::Live::Live(const BotDeps& deps, const std::string& token, std::atomic<bool>& is_ready)
	: deps_(deps), is_ready_(is_ready),
	  api_base_(net::service_base(deps.env, "MEMORIA_DISCORD_API_BASE", kOfficialApi)),
	  rest_({ .base = api_base_ + kApiVersion, .token = token, .stop = deps.stop, .log = deps.log }),
	  messenger_(rest_, channels_),
	  desk_{ deps.database, messenger_, deps.log },
	  own_api_(deps.own_port, deps.stop),
	  router_{ desk_, channels_, own_api_, deps.llm, deps.recommendations },
	  interactions_{ desk_, own_api_, deps.list_tasks, deps.recommendations, deps.books },
	  events_(channels_, ActivityCapture(deps.database, channels_, deps.record, deps.log), handlers(), deps.log),
	  guild_wait_("discord guild wait", [this] { hand_over(ordered_, "the end of the wait", [this] { events_.stop_waiting(portus::now_ms()); }); }, deps.log),
	  monitor_("discord monitor", [this] {
		  if (settings_from(deps_.database.with(settings::load)).shows_monitor) refresh_monitor(desk_, deps_.count_due_tasks, portus::now_ms());
	  }, deps.log),
	  news_("discord news", [this] { post_news_at(desk_, deps_.find_digest, portus::now_ms()); }, deps.log),
	  diary_("discord diary", [this] { post_diary_at(desk_, deps_.find_diary, portus::now_ms()); }, deps.log),
	  morning_recommendations_("discord recommend", [this] { post_recommendations_at(desk_, deps_.recommendations, deps_.chains, portus::now_ms()); }, deps.log),
	  books_("discord books", [this] { deps_.announce_books([this](const std::string& text) { return discord::announce(desk_, text); }); }, deps.log),
	  talks_(std::make_unique<portus::ThreadPool>(kTalkWorkers, kMaxWaitingWork)),
	  answers_(std::make_unique<portus::ThreadPool>(kAnswerWorkers, kMaxWaitingWork)),
	  ordered_(std::make_unique<portus::ThreadPool>(1, kMaxWaitingEvents)),
	  gateway_({
		  .token = token, .find_url = [this] { return find_gateway(); },
		  .on_event = [this](GatewayEvent event) {
			  if (event.type == "READY") guild_wait_.schedule({ .first_delay = kGuildPatience });
			  hand_over(ordered_, event.type.c_str(), [this, event = std::move(event)] { events_.receive(event, portus::now_ms()); });
		  },
		  .allows_plain_text = api_base_ != kOfficialApi, .log = deps.log,
	  }) {}

void Bot::Live::stop() {
	is_ready_ = false;
	gateway_.stop();
	guild_wait_.stop();
	ordered_.reset();		//ここから先、下の 2 つへ新しい仕事は来ない
	for (PeriodicTask* task : { &monitor_, &news_, &diary_, &morning_recommendations_, &books_ }) task->stop();
	answers_.reset();
	talks_.reset();
}

EventHandlers Bot::Live::handlers() {
	return {
		.on_ready = [this](const std::string& application_id) { become_ready(application_id); },
		.on_message = [this](const Json& data) { hand_over(talks_, "a message", [this, data] { handle_message(router_, data); }); },
		.on_reaction = [this](const Json& data) { hand_over(talks_, "a reaction", [this, data] { handle_reaction(router_, data); }); },
		.on_interaction = [this](const Json& data) { hand_over(answers_, "an interaction", [this, data] { handle_interaction(interactions_, interaction_from(data)); }); },
	};
}

std::optional<std::string> Bot::Live::find_gateway() {
	try {
		const Json found = rest_.call({ .method = "GET", .path = "/gateway/bot", .bucket = "GET /gateway/bot" });
		//使い切ってから始めると、Discord が token を取り上げる
		const Json* const remaining = found.at("session_start_limit").find("remaining");
		if (remaining && remaining->as_number(1) < 1) throw std::runtime_error("no session starts are left today");
		return found.at("url").as_string();
	} catch (const RestError& error) {
		if (error.status() == kUnauthorized) return std::nullopt;
		throw;
	}
}

void Bot::Live::become_ready(const std::string& application_id) {
	guild_wait_.pause();
	const std::string guild_id = settings_from(deps_.database.with(settings::load)).guild_id;
	is_ready_ = true;
	if (!channels_.knows_guild(guild_id)) {
		deps_.log.warn("[discord] guild " + guild_id + " not found");
		return;
	}
	hand_over(answers_, "the preparation", [this, application_id] { prepare_guild(application_id); });
}

void Bot::Live::prepare_guild(const std::string& application_id) {
	try {
		ensure_layout(desk_.database, messenger_, channels_);
		messenger_.set_commands(application_id, settings_from(desk_.database.with(settings::load)).guild_id, command_list());
	} catch (const std::exception& error) {
		deps_.log.warn(std::string("[discord] layout / slash registration failed: ") + error.what());
	}
	start_schedules();
}

void Bot::Live::start_schedules() {
	constexpr std::chrono::minutes kMinute{ 1 };
	constexpr PeriodicTask::Schedule kEveryMinute{ .first_delay = kMinute, .interval = kMinute };
	monitor_.schedule({ .interval = kMinute });
	for (PeriodicTask* task : { &news_, &diary_, &morning_recommendations_ }) task->schedule(kEveryMinute);
	books_.schedule({ .first_delay = std::chrono::seconds(90), .interval = std::chrono::minutes(10) });
}

void Bot::Live::hand_over(std::unique_ptr<portus::ThreadPool>& workers, const char* what, std::function<void()> work) {
	const bool is_taken = workers && workers->submit([log = deps_.log, stop = deps_.stop, work = std::move(work)] {
		if (runtime::is_stopped(stop)) return;
		try {
			work();
		} catch (const runtime::Stopped&) {
			log.debug("[discord] interrupted by shutdown");
		} catch (const std::exception& error) {
			log.warn(std::string("[discord] failed: ") + error.what());
		}
	});
	if (!is_taken) deps_.log.warn(std::string("[discord] too busy, dropped ") + what);
}

}
