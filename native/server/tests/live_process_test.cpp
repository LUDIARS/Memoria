// Domain: service-runtime
//長く動くプログラムの起こし方: 出力の受け取り、止め方、起こせないとき
#include "runtime/live_process.hpp"

#include <chrono>
#include <filesystem>

#include "test.hpp"

using namespace memoria::server;
using runtime::LiveProcess;

namespace {

runtime::LaunchSpec shell(const std::string& script) {
#ifdef _WIN32
	return { { "cmd.exe", "/c", script }, std::filesystem::temp_directory_path(), lapilli::process::current_environment() };
#else
	return { { "/bin/sh", "-c", script }, std::filesystem::temp_directory_path(), lapilli::process::current_environment() };
#endif
}

struct Seen {
	std::string out;
	std::string err;
	LiveProcess::Receive receive() {
		return [this](LiveProcess::Output kind, std::string_view text) { (kind == LiveProcess::Output::standard ? out : err) += text; };
	}
};

bool never() {
	return false;
}

}

TEST(live_process_output, "起こしたプログラム: 2 つの出力を分けて受け取り、終了コードを返す") {
#ifdef _WIN32
	LiveProcess process(shell("echo out& echo err>&2& exit 3"));
#else
	LiveProcess process(shell("echo out; echo err >&2; exit 3"));
#endif
	Seen seen;
	CHECK(process.pid() > 0);
	CHECK(process.communicate("", seen.receive(), never) == 3);
	CHECK(seen.out.starts_with("out"));
	CHECK(seen.err.starts_with("err"));
}

TEST(live_process_stop, "起こしたプログラム: 頼まれたら途中で止める。終了コードは無い") {
#ifdef _WIN32
	LiveProcess process(shell("ping -n 60 127.0.0.1 >nul"));
#else
	//孫が出力を握ったままでも、組ごと止まるので待ち続けない
	LiveProcess process(shell("sleep 60 & sleep 60"));
#endif
	const auto started = std::chrono::steady_clock::now();
	Seen seen;
	const auto is_due = [&] { return std::chrono::steady_clock::now() - started > std::chrono::milliseconds(200); };
	CHECK(!process.communicate("", seen.receive(), is_due).has_value());
	CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(20));
}

TEST(live_process_unread_input, "起こしたプログラム: 入力を読まずに終わっても、本体は落ちない") {
	LiveProcess process(shell("exit 0"));
	Seen seen;
	CHECK(process.communicate(std::string(4 * 1024 * 1024, 'x'), seen.receive(), never) == 0);
}

TEST(live_process_missing, "起こしたプログラム: 無いプログラムは、Node と同じ文で失敗する") {
	runtime::LaunchSpec spec = shell("");
	spec.argv = { "no-such-program-for-memoria" };
	std::string message;
	try {
		LiveProcess process(spec);
	} catch (const runtime::LaunchError& error) {
		message = error.what();
		CHECK(error.code() < 0);
	}
	CHECK_STR(message, "spawn no-such-program-for-memoria ENOENT");
}
