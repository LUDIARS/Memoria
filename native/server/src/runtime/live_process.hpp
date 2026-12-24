// Domain: service-runtime
#pragma once
//長く動くプログラムを起こし、出したものを届いた順に受け取る (Node の spawn)。シェルは通さない。
//終わってから結果をまとめて受け取ればよい仕事は lapilli::process::run を使う
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <filesystem>

#include <lapilli/process.hpp>

namespace memoria::server::runtime {

struct LaunchSpec {
	std::vector<std::string> argv;		//argv[0] は実行ファイルのパスか、PATH から探す名前
	std::filesystem::path cwd;
	lapilli::process::EnvList env;		//これだけを渡す (本体の環境は引き継がない)
};

//起こせなかった。文は Node と同じ "spawn claude ENOENT"
class LaunchError : public std::runtime_error {
public:
	LaunchError(const std::string& program, const std::string& errno_name, int code) : std::runtime_error("spawn " + program + " " + errno_name), code_(code) {}
	//Node が「終了コード」として渡す負の数 (-2 など)
	[[nodiscard]] int code() const { return code_; }

private:
	int code_;
};

class LiveProcess {
public:
	enum class Output { standard, error };
	using Receive = std::function<void(Output, std::string_view)>;

	//すぐに起こす。失敗は LaunchError
	explicit LiveProcess(const LaunchSpec& spec);
	//まだ動いていれば、孫まで止める
	~LiveProcess();
	LiveProcess(const LiveProcess&) = delete;
	LiveProcess& operator=(const LiveProcess&) = delete;

	[[nodiscard]] long pid() const;

	//input を標準入力へ流しながら、出力が全部閉じて本体が終わるまで receive へ渡す。1 度だけ、起こしたのとは別のスレッドから呼んでもよい。
	//should_kill は短い間隔で見る。真になったら、孫まで止めて戻る。
	//戻り値は終了コード。止めたときと、合図で終わったときは nullopt。receive は例外を投げないこと
	std::optional<int> communicate(std::string_view input, const Receive& receive, const std::function<bool()>& should_kill);

private:
	struct State;
	std::unique_ptr<State> state_;
};

}
