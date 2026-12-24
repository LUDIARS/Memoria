// Domain: discord-integration
#include "discord/monitor.hpp"

#include <string>
#include <utility>

#include "discord/layout.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr const char* kMessageKey = "features.discord.monitor.message_id";
constexpr int kNotFound = 404;
constexpr int kColor = 0x5865f2;

Json field(const char* name, const std::string& value) {
	return Json::object({ { "name", name }, { "value", value }, { "inline", true } });
}

Json card(std::size_t due_tasks, std::int64_t now_ms) {
	return Json::object({ { "embeds", Json::array({ Json::object({
		{ "title", "🟢 Memoria Monitor" }, { "color", kColor },
		{ "fields", Json::array({ field("状態", "🟢 稼働中"), field("今日が締切のタスク", std::to_string(due_tasks) + " 件") }) },
		{ "footer", Json::object({ { "text", "最終更新" } }) }, { "timestamp", js::iso_string(static_cast<double>(now_ms)) },
	}) }) } });
}

}

void refresh_monitor(const Desk& desk, const CountDueTasks& count_due_tasks, std::int64_t now_ms) {
	const settings::Values values = desk.database.with(settings::load);
	const std::string channel_id = channel_id_for(values, "monitor");
	if (channel_id.empty() || !desk.messenger.is_text_channel(channel_id)) return;
	Json message = card(count_due_tasks(now_ms), now_ms);
	if (const std::string shown = values.text(kMessageKey); !shown.empty()) {
		try {
			desk.messenger.edit(channel_id, shown, message);
			return;
		} catch (const RestError& error) {
			//消されていたら、新しく置く
			if (error.status() != kNotFound) throw;
		}
	}
	const std::string id = desk.messenger.send(channel_id, std::move(message));
	desk.database.with([&](db::Database& db) { settings::save(db, { { kMessageKey, id } }); });
}

}
