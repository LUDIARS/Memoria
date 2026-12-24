// Domain: discord-integration
#pragma once
//登録は、画面と同じ Memoria の口 (HTTP) を通す (server/discord/http.ts と actions/)。確かめ・記録・解析の始まり方が、どこから登録しても同じになる
#include <optional>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "discord/task_card.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::discord {

//発言から作ったもの
struct Registered {
	std::string summary;				//返信する文
	std::optional<double> task_id;		//タスクを作ったときだけ
};

struct Photo {
	std::string url;
	std::string name;
	std::string content_type;
};

class OwnApi {
public:
	OwnApi(int port, runtime::StopFlag stop) : base_("http://127.0.0.1:" + std::to_string(port)), stop_(std::move(stop)) {}

	//断られたら、その番号を書いた文を返す。つながらなければ std::exception、停止は runtime::Stopped
	[[nodiscard]] Registered add_task(const NewTask& task) const;
	[[nodiscard]] Registered add_memo(const std::string& text) const;
	[[nodiscard]] Registered add_bookmark(const std::string& url) const;
	[[nodiscard]] Registered add_meal(const Photo& photo, const std::string& note) const;
	//済みにできたか
	[[nodiscard]] bool finish_task(double task_id) const;

private:
	struct Answer {
		int status = 0;
		portus::Json body;
		[[nodiscard]] bool is_ok() const { return status >= 200 && status < 300; }
	};
	[[nodiscard]] Answer send(const char* method, const std::string& path, const std::string& content_type, std::string body) const;
	[[nodiscard]] Answer send_json(const char* method, const std::string& path, const portus::Json& body) const;

	std::string base_;
	runtime::StopFlag stop_;
};

}
