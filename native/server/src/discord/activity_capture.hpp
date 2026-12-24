// Domain: discord-integration
#pragma once
//自分の発言・在席・通話・リアクションを、活動の記録に残す (server/discord/activity-capture.ts)
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "discord/channel_book.hpp"

namespace memoria::server::discord {

struct Activity {
	std::string kind;
	std::string ref_id;
	std::string content;
	portus::Json metadata;
};
using RecordActivity = std::function<void(db::Database&, const Activity&)>;

//出来事を届いた順に渡す。前の通話の状態を覚えているので、1 つのスレッドから使う
class ActivityCapture {
public:
	ActivityCapture(db::SharedDatabase& database, const ChannelBook& channels, RecordActivity record, portus::Logger log)
		: database_(database), channels_(channels), record_(std::move(record)), log_(std::move(log)) {}

	void apply(const std::string& event, const portus::Json& data, std::int64_t now_ms);

private:
	void message(const portus::Json& data);
	void presence(const portus::Json& data, std::int64_t now_ms);
	void voice(const portus::Json& data, std::int64_t now_ms);
	void reaction(const portus::Json& data);
	void save(Activity activity) const;

	db::SharedDatabase& database_;
	const ChannelBook& channels_;
	const RecordActivity record_;
	const portus::Logger log_;
	std::map<std::string, portus::Json> voice_channels_;		//"サーバー/人" → いるチャンネル (いなければ null)
	std::map<std::string, std::string> presences_;				//"サーバー/人" → 前の在席。同じ知らせが重ねて届く
};

}
