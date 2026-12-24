// Domain: plugin-framework
//本体を探す・待つ
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#include "own_server.hpp"
#include "server_layout.hpp"
#include "test.hpp"

using namespace memoria::desktop;
namespace fs = std::filesystem;

namespace {

#ifdef _WIN32
constexpr const char* kServer = "memoria-server.exe";
#else
constexpr const char* kServer = "memoria-server";
#endif

class Folder {
public:
	Folder() : root(fs::path(path_.str()).lexically_normal()) { fs::create_directories(root); }
	~Folder() {
		std::error_code ignored;
		fs::remove_all(root, ignored);
	}
	Folder(const Folder&) = delete;
	Folder& operator=(const Folder&) = delete;

	void put(const fs::path& file) const {
		fs::create_directories((root / file).parent_path());
		std::ofstream(root / file) << "x";
	}

private:
	testing::TempPath path_;

public:
	fs::path root;
};

EnvLookup env_of(std::map<std::string, std::string> values) {
	return [values = std::move(values)](const char* name) -> std::optional<std::string> {
		const auto found = values.find(name);
		return found == values.end() ? std::nullopt : std::optional(found->second);
	};
}

}

TEST(desktop_server_installed, "デスクトップ版: 配る形では、隣の本体と隣の server/ を使う") {
	const Folder at;
	at.put(kServer);
	at.put("server/package.json");
	const ServerSearch search = find_server(env_of({}), at.root / "memoria-desktop.exe");
	CHECK(search.found.has_value());
	if (!search.found) return;
	CHECK(search.found->program == at.root / kServer);
	CHECK(search.found->working_dir == at.root / "server");
}

TEST(desktop_server_build_tree, "デスクトップ版: リポの中のビルドでは、ビルドの本体とリポの server/ を使う") {
	const Folder at;
	at.put("native/desktop/CMakeLists.txt");
	at.put("server/package.json");
	at.put(fs::path("native/build/server/Release") / kServer);
	const ServerSearch by_config = find_server(env_of({}), at.root / "native/build/desktop/Release/memoria-desktop.exe");
	CHECK(by_config.found && by_config.found->program == at.root / "native/build/server/Release" / kServer);
	CHECK(by_config.found && by_config.found->working_dir == at.root / "server");
	at.put(fs::path("native/plain/server") / kServer);
	const ServerSearch plain = find_server(env_of({}), at.root / "native/plain/desktop/memoria-desktop.exe");
	CHECK(plain.found && plain.found->program == at.root / "native/plain/server" / kServer);
}

TEST(desktop_server_env, "デスクトップ版: 環境変数の場所が先。無ければ、理由を返す") {
	const Folder at;
	at.put("other/tool");
	at.put(kServer);
	const std::string program = (at.root / "other" / "tool").string();
	const std::string folder = (at.root / "other").string();
	const ServerSearch chosen = find_server(env_of({ { "MEMORIA_SERVER_BIN", program }, { "MEMORIA_SERVER_DIR", folder } }), at.root / "memoria-desktop.exe");
	CHECK(chosen.found && chosen.found->program == at.root / "other" / "tool");
	CHECK(chosen.found && chosen.found->working_dir == at.root / "other");
	const ServerSearch no_program = find_server(env_of({ { "MEMORIA_SERVER_BIN", folder + "/none" } }), at.root / "memoria-desktop.exe");
	CHECK(!no_program.found && no_program.missing.find("MEMORIA_SERVER_BIN") != std::string::npos);
	const ServerSearch no_folder = find_server(env_of({}), at.root / "memoria-desktop.exe");
	CHECK(!no_folder.found && no_folder.missing.find("MEMORIA_SERVER_DIR") != std::string::npos);
}

TEST(desktop_server_environment, "デスクトップ版: 本体には番号と、決まっていなければ Git Bash の場所を渡す") {
	const Folder at;
	at.put("bash.exe");
	const auto added = server_environment(env_of({}), 5199, { at.root / "none.exe", at.root / "bash.exe" });
	CHECK_EQ(added.size(), std::size_t{ 2 });
	CHECK_STR(added.front().first + "=" + added.front().second, "MEMORIA_PORT=5199");
	CHECK_STR(added.back().first, "CLAUDE_CODE_GIT_BASH_PATH");
	CHECK_EQ(server_environment(env_of({ { "CLAUDE_CODE_GIT_BASH_PATH", "x" } }), 5199, { at.root / "bash.exe" }).size(), std::size_t{ 1 });
	CHECK_EQ(usual_git_bash_places(env_of({ { "USERPROFILE", "u" } })).size(), std::size_t{ 3 });
}

TEST(desktop_server_wait, "デスクトップ版: 本体が答えるまで待ち、やめる合図と時間切れで戻る") {
	using namespace std::chrono_literals;
	int asked = 0;
	const auto on_third = [&] { return ++asked == 3; };
	const auto go_on = [](std::chrono::milliseconds) { return true; };
	CHECK(wait_until_answers(10s, on_third, go_on));
	CHECK_EQ(asked, 3);
	asked = 10;
	CHECK(!wait_until_answers(10s, on_third, [](std::chrono::milliseconds) { return false; }));
	CHECK_EQ(asked, 11);
	CHECK(!wait_until_answers(0ms, on_third, go_on));
}

TEST(desktop_server_silent, "デスクトップ版: 誰もいない番号は、動いていないとみなす。WiFi が無ければ何も送らない") {
	CHECK(!server_answers(9, nullptr));
	CHECK(!check_in_by_wifi(9, std::nullopt, nullptr));
	CHECK(!check_in_by_wifi(9, memoria::server::wifi::Wifi{ std::nullopt, "aa:bb:cc:dd:ee:ff" }, nullptr));
	CHECK_THROWS(check_in_by_wifi(9, memoria::server::wifi::Wifi{ "home", std::nullopt }, nullptr));
}
