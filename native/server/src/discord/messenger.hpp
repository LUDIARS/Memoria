// Domain: discord-integration
#pragma once
//メッセージを送る・直す・消すなど、Discord へ頼むこと。断られたら RestError (rest.hpp)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "discord/channel_book.hpp"
#include "discord/rest.hpp"

namespace memoria::server::discord {

inline constexpr std::size_t kMaxPostUnits = 1900;		//1 通は 2000 字まで

//{ content }
[[nodiscard]] portus::Json text_message(const std::string& text);
//押せるもの 1 つ。style は 1 = 青、2 = 灰、3 = 緑
[[nodiscard]] portus::Json button(const std::string& id, const std::string& label, int style);
//ボタンを横に並べたもの (メッセージの components)
[[nodiscard]] portus::Json button_row(portus::Json buttons);

class Messenger {
public:
	Messenger(Rest& rest, ChannelBook& channels) : rest_(rest), channels_(channels) {}

	//控えに無ければ聞く。見えなければ nullopt
	[[nodiscard]] std::optional<Channel> find_channel(const std::string& id);
	//書き込める普通のチャンネルか
	[[nodiscard]] bool is_text_channel(const std::string& id);
	[[nodiscard]] std::string create_channel(const std::string& guild_id, const std::string& name, int type, const std::optional<std::string>& parent_id);
	//サーバーのスラッシュコマンドを、まるごと入れ替える
	void set_commands(const std::string& application_id, const std::string& guild_id, portus::Json commands);

	//どの投稿でも、本文に混ざった @everyone などは展開させない。展開してよい相手は message の allowed_mentions に書く
	//戻り値はメッセージの番号
	std::string send(const std::string& channel_id, portus::Json message);
	std::string reply_to(const std::string& channel_id, const std::string& message_id, portus::Json message);
	void edit(const std::string& channel_id, const std::string& message_id, portus::Json message);
	void remove(const std::string& channel_id, const std::string& message_id);
	void add_check_mark(const std::string& channel_id, const std::string& message_id);

	//interaction への最初の返事 (type は Discord の番号) と、後からの書き換え
	void answer(const std::string& interaction_id, const std::string& token, int type, const std::optional<portus::Json>& data);
	void edit_answer(const std::string& application_id, const std::string& token, portus::Json message);

private:
	Rest& rest_;
	ChannelBook& channels_;
};

}
