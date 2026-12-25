// Domain: discord-integration
#include "discord/posts.hpp"

#include <exception>
#include <utility>

#include "chains/work.hpp"
#include "discord/layout.hpp"
#include "discord/settings.hpp"
#include "js/text.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

chains::Failure not_ready(const std::string& reason) {
	return { "not-ready", true, reason };
}

//送り、送れたかを返す。send は上の 2 つのどちらか
template <class Send>
bool try_to_send(const Desk& desk, const std::string& kind, Send send) {
	try {
		(void)send();
		return true;
	} catch (const chains::Failure& failure) {
		if (failure.problem().kind == "discord-unavailable") desk.log.warn("[discord] could not post to #" + kind + ": " + failure.what());
		return false;
	}
}

}

std::string send_to(const Desk& desk, const std::string& kind, const std::string& text) {
	const settings::Values values = desk.database.with(settings::load);
	const std::string channel_id = channel_id_for(values, kind);
	if (channel_id.empty()) throw not_ready("#" + kind + " がまだありません");
	const std::string self = settings_from(values).self_user_id;
	try {
		if (desk.messenger.is_text_channel(channel_id)) {
			Json message = text_message(js::slice_units(text, kMaxPostUnits));
			message.set("allowed_mentions", Json::object({ { "parse", Json::array() }, { "users", self.empty() ? Json::array() : Json::array({ self }) } }));
			return desk.messenger.send(channel_id, std::move(message));
		}
	} catch (const std::exception& error) {
		throw chains::Failure("discord-unavailable", true, error.what(), portus::UnitEffect::unknown);
	}
	throw not_ready("#" + kind + " に書き込めません");
}

std::string send_announcement(const Desk& desk, const std::string& text) {
	const Settings settings = settings_from(desk.database.with(settings::load));
	if (!settings.announces) throw chains::Failure("turned-off", false, "知らせの投稿を切ってあります");
	//本人が決まっていなくても、Node 版と同じく空白を置く
	const std::string mention = settings.self_user_id.empty() ? "" : "<@" + settings.self_user_id + ">";
	return send_to(desk, "announce", (settings.mentions_self ? mention + " " : "") + "📢 " + text);
}

bool post(const Desk& desk, const std::string& kind, const std::string& text) {
	return try_to_send(desk, kind, [&] { return send_to(desk, kind, text); });
}

bool announce(const Desk& desk, const std::string& text) {
	return try_to_send(desk, "announce", [&] { return send_announcement(desk, text); });
}

}
