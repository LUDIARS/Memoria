// Domain: ai-hub
#pragma once
//任せた仕事の出力のファイル (<data>/agent_logs/run_….log)
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace memoria::server::agents {

class RunLog {
public:
	//新しい名前のファイルを作る。作れなければ std::runtime_error
	explicit RunLog(const std::filesystem::path& data_dir);
	//前に作ったファイルの続きに書く。開けなくても例外は投げない
	RunLog(const std::filesystem::path& data_dir, const std::string& name);

	[[nodiscard]] const std::string& name() const { return name_; }
	//動いている途中でも画面から読めるように、毎回書き出す。書けなくても例外は投げない
	void write(std::string_view text);
	//終わりのほうの、空でない行を最大 6 行
	[[nodiscard]] std::string last_lines() const;

private:
	std::string name_;
	std::filesystem::path path_;
	std::ofstream file_;
};

//ファイルの終わりから tail バイト。無ければ空
[[nodiscard]] std::string read_log(const std::filesystem::path& data_dir, const std::string& name, double tail);

}
