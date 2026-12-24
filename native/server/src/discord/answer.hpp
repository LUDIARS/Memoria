// Domain: discord-integration
#pragma once
//interaction (スラッシュコマンドとボタン) 1 つへの返事。最初の返事は 1 度だけで、3 秒のうちに返す
#include <string>

#include <portus/json.hpp>

#include "discord/messenger.hpp"

namespace memoria::server::discord {

struct Interaction {
	std::string id;
	std::string token;
	std::string application_id;
	std::string user_id;
	std::string channel_id;
	std::string command;			//スラッシュコマンドのときだけ
	std::string button_id;			//ボタンのときだけ
	portus::Json options;			//コマンドに書かれたもの。名前 → 値
	portus::Json message;			//ボタンの付いたメッセージ
};
[[nodiscard]] Interaction interaction_from(const portus::Json& data);

class Answer {
public:
	Answer(Messenger& messenger, const Interaction& interaction) : messenger_(messenger), interaction_(interaction) {}

	//もう返事をしていれば、何もしない
	void say(const std::string& text);
	void say_privately(const std::string& text);		//押した本人にだけ見せる
	//時間の掛かる仕事の前に「考え中」にしておき、できたら complete で中身を入れる
	void think();
	void think_privately();
	void complete(portus::Json message);
	//ボタンの付いたメッセージを書き換える
	void replace_message(portus::Json message);

private:
	void answer(int type, const portus::Json& data);

	Messenger& messenger_;
	const Interaction& interaction_;
	bool is_answered_ = false;
};

}
