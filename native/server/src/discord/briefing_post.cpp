// Domain: discord-integration
#include "discord/briefing_post.hpp"

#include <exception>

#include "discord/layout.hpp"
#include "js/text.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr const char* kMessagesKey = "briefing.discord.message_ids";
constexpr const char* kChannelKey = "briefing.discord.channel_id";

//前に送ったメッセージ。チャンネルが変わっていれば使わない
std::vector<std::string> previous_messages(const settings::Values& values, const std::string& channel_id) {
	std::vector<std::string> ids;
	if (values.text(kChannelKey) != channel_id) return ids;
	try {
		const Json saved = Json::parse(values.text(kMessagesKey));
		for (const Json& id : saved.items()) {
			if (id.is_string()) ids.push_back(id.as_string());
		}
	} catch (const portus::JsonError&) {
		//壊れていれば、前のものは無いとみなす
	}
	return ids;
}

void remember(db::SharedDatabase& database, const std::string& channel_id, const std::vector<std::string>& messages) {
	Json ids = Json::array();
	for (const std::string& id : messages) ids.push_back(id);
	database.with([&](db::Database& db) { settings::save(db, { { kChannelKey, channel_id }, { kMessagesKey, ids.dump() } }); });
}

bool rewrite(Messenger& messenger, const std::string& channel_id, const std::vector<std::string>& messages, const std::vector<std::string>& parts) {
	try {
		for (std::size_t i = 0; i < parts.size(); ++i) messenger.edit(channel_id, messages[i], text_message(parts[i]));
		return true;
	} catch (const std::exception&) {
		return false;
	}
}

void remove_all(Messenger& messenger, const std::string& channel_id, const std::vector<std::string>& messages) {
	for (const std::string& id : messages) {
		try {
			messenger.remove(channel_id, id);
		} catch (const std::exception&) {
			//もう消えている
		}
	}
}

}

bool post_briefing(const Desk& desk, const std::vector<std::string>& written) {
	std::vector<std::string> parts;
	for (const std::string& part : written) {
		if (!part.empty()) parts.push_back(js::slice_units(part, kMaxPostUnits));
	}
	const settings::Values values = desk.database.with(settings::load);
	const std::string channel_id = channel_id_for(values, "briefing");
	if (parts.empty() || channel_id.empty() || !desk.messenger.is_text_channel(channel_id)) return false;

	const std::vector<std::string> previous = previous_messages(values, channel_id);
	if (previous.size() == parts.size() && rewrite(desk.messenger, channel_id, previous, parts)) {
		remember(desk.database, channel_id, previous);
		return true;
	}
	remove_all(desk.messenger, channel_id, previous);
	std::vector<std::string> sent;
	try {
		for (const std::string& part : parts) sent.push_back(desk.messenger.send(channel_id, text_message(part)));
	} catch (const std::exception& error) {
		desk.log.warn(std::string("[discord] could not post the briefing: ") + error.what());
	}
	//途中で失敗しても、送れた分は覚えて、次に消せるようにする
	if (!sent.empty()) remember(desk.database, channel_id, sent);
	return !sent.empty();
}

}
