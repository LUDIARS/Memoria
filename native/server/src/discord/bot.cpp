// Domain: discord-integration
#include "discord/bot.hpp"

#include <utility>

#include "discord/briefing_post.hpp"
#include "discord/live_bot.hpp"
#include "discord/settings.hpp"

namespace memoria::server::discord {

Bot::Bot(BotDeps deps) : deps_(std::move(deps)) {}

Bot::~Bot() {
	stop();
}

void Bot::start() {
	if (live_) return;
	const settings::Values values = deps_.database.with(settings::load);
	if (const std::string missing = missing_setting(values, deps_.env); !missing.empty()) {
		deps_.log.info("[discord] 起動 skip: " + missing);
		return;
	}
	live_ = std::make_unique<Live>(deps_, token_from(values, deps_.env), is_ready_);
	live_->start();
}

void Bot::stop() {
	if (live_) live_->stop();
}

bool Bot::post(const std::string& kind, const std::string& text) {
	return is_ready_ && discord::post(live_->desk(), kind, text);
}

bool Bot::announce(const std::string& text) {
	return is_ready_ && discord::announce(live_->desk(), text);
}

bool Bot::post_briefing(const std::vector<std::string>& parts) {
	return is_ready_ && discord::post_briefing(live_->desk(), parts);
}

PostedNews Bot::post_news(const FindDigest& find_digest) {
	return is_ready_ ? discord::post_news(live_->desk(), find_digest) : PostedNews{ false, "not_ready" };
}

PostedRecommendations Bot::post_recommendations() {
	return is_ready_ ? discord::post_recommendations(live_->desk(), deps_.recommendations, deps_.chains) : PostedRecommendations{};
}

void Bot::start_announcement(const std::string& text, const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this, text](chains::Step& step) {
		return step.run({ .name = "message", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) {
			if (!is_ready_) throw chains::Failure("not-ready", true, "Bot がつながっていません");
			portus::Json sent = portus::Json::object({ { "messageId", send_announcement(live_->desk(), text) } });
			unit.result(sent);
			return sent;
		});
	});
}

void Bot::start_recommendations(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) { return recommend_and_post(live_->desk(), deps_.recommendations, step); });
}

std::optional<std::string> Bot::why_no_recommendations() const {
	return is_ready_ ? deps_.recommendations.why_unavailable() : std::optional<std::string>("Bot がつながっていません");
}

}
