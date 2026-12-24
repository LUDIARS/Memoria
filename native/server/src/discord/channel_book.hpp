// Domain: discord-integration
#pragma once
//見えているサーバーとチャンネルの控え。Gateway の出来事で新しくする
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::discord {

inline constexpr int kTextChannel = 0;
inline constexpr int kCategory = 4;

struct Channel {
	std::string id;
	std::string guild_id;		//直接のメッセージなら空
	std::string parent_id;		//入っているカテゴリ。無ければ空
	std::string name;
	int type = kTextChannel;
};

[[nodiscard]] Channel channel_from(const portus::Json& written, const std::string& guild_id);

//Thread-safety: thread-safe
class ChannelBook {
public:
	//サーバーとチャンネルについての出来事なら、控えを直す
	void apply(const std::string& event, const portus::Json& data);
	void add(Channel channel);

	[[nodiscard]] bool knows_guild(const std::string& guild_id) const;
	[[nodiscard]] std::optional<Channel> find(const std::string& id) const;
	//同じ名前がいくつかあれば、先に見つけたもの
	[[nodiscard]] std::optional<Channel> find_named(const std::string& guild_id, int type, const std::string& name, const std::optional<std::string>& parent_id) const;

private:
	void replace_guild(const portus::Json& guild);

	mutable std::mutex mutex_;
	std::set<std::string> guilds_;
	std::map<std::string, Channel> channels_;
};

}
