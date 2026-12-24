// Domain: discord-integration
#include "discord/posts.hpp"

#include <exception>
#include <utility>

#include "discord/layout.hpp"
#include "discord/settings.hpp"
#include "js/text.hpp"

namespace memoria::server::discord {

using portus::Json;

bool post(const Desk& desk, const std::string& kind, const std::string& text) {
	const settings::Values values = desk.database.with(settings::load);
	const std::string channel_id = channel_id_for(values, kind);
	if (channel_id.empty()) return false;
	const std::string self = settings_from(values).self_user_id;
	try {
		if (!desk.messenger.is_text_channel(channel_id)) return false;
		Json message = text_message(js::slice_units(text, kMaxPostUnits));
		message.set("allowed_mentions", Json::object({ { "parse", Json::array() }, { "users", self.empty() ? Json::array() : Json::array({ self }) } }));
		desk.messenger.send(channel_id, std::move(message));
		return true;
	} catch (const std::exception& error) {
		desk.log.warn("[discord] could not post to #" + kind + ": " + error.what());
		return false;
	}
}

bool announce(const Desk& desk, const std::string& text) {
	const Settings settings = settings_from(desk.database.with(settings::load));
	if (!settings.announces) return false;
	//本人が決まっていなくても、Node 版と同じく空白を置く
	const std::string mention = settings.self_user_id.empty() ? "" : "<@" + settings.self_user_id + ">";
	return post(desk, "announce", (settings.mentions_self ? mention + " " : "") + "📢 " + text);
}

}
