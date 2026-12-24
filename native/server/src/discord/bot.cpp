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

PostedNews Bot::post_news() {
	return is_ready_ ? discord::post_news(live_->desk(), deps_.find_digest) : PostedNews{ false, "not_ready" };
}

PostedRecommendations Bot::post_recommendations() {
	return is_ready_ ? discord::post_recommendations(live_->desk(), deps_.recommendations) : PostedRecommendations{};
}

}
