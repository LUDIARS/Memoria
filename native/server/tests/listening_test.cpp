// Domain: service-runtime
//待ち受けるアドレス: 決めた所だけに開き、待てなければほかのアドレスに替えない
#include "http/listening.hpp"

#include <chrono>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>

#include <portus/event_loop.hpp>
#include <portus/socket.hpp>

#include "runtime/temp_dir.hpp"
#include "server_program.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

constexpr int kConnectMs = 2000;
constexpr const char* kElsewhere = "192.0.2.1";		//文書用の番地。どの PC にも付いていない

bool is_open(const std::string& address, int port) {
	try {
		portus::close_socket(portus::connect_tcp(address, port, kConnectMs));
		return true;
	} catch (const std::exception&) {
		return false;
	}
}

//接続を受けるのは OS なので、ループを回さなくても、開いているかは分かる
struct Listening {
	explicit Listening(const std::string& address) : http(loop, {}), port(http::listen(http, 0, address, portus::Logger{})) {}
	~Listening() { http.close(); }
	Listening(const Listening&) = delete;
	Listening& operator=(const Listening&) = delete;

	portus::EventLoop loop;
	portus::HttpServer http;
	int port;
};

}

TEST(listening_everywhere, "待ち受け: 何も決めなければ、どのアドレスでも受ける") {
	const Listening server("");
	CHECK(is_open("127.0.0.1", server.port));
	CHECK(is_open("127.0.0.2", server.port));
}

TEST(listening_one, "待ち受け: アドレスを決めれば、そこだけで受ける") {
	const Listening server("127.0.0.1");
	CHECK(is_open("127.0.0.1", server.port));
	CHECK(!is_open("127.0.0.2", server.port));
}

TEST(listening_elsewhere, "待ち受け: この PC に無いアドレスでは、ほかに替えずに失敗する") {
	std::string reason;
	try {
		const Listening server(kElsewhere);
	} catch (const std::runtime_error& error) {
		reason = error.what();
	}
	CHECK(reason.contains(kElsewhere));
}

TEST(listening_url, "待ち受け: 記録には、この PC から開ける番地を出す") {
	CHECK_STR(http::listening_url(5180, ""), "http://localhost:5180");
	CHECK_STR(http::listening_url(5180, "0.0.0.0"), "http://localhost:5180");
	CHECK_STR(http::listening_url(5180, "127.0.0.1"), "http://127.0.0.1:5180");
	CHECK_STR(http::listening_url(5180, "::1"), "http://[::1]:5180");
}

TEST(listening_refused_server, "待ち受け: アドレスとして読めない値では、わけを出し、データの置き場を触らずに終わる") {
	const runtime::TempDir dir("memoria-listening");
	const auto give_up = std::chrono::steady_clock::now() + std::chrono::seconds(60);
	testing_support::ServerProgram server(dir.path(), { { "MEMORIA_LISTEN_ADDRESS", "localhost" } });
	const std::optional<int> code = server.run([&] { return std::chrono::steady_clock::now() > give_up; });
	CHECK(code == 1);
	CHECK(server.output.contains("MEMORIA_LISTEN_ADDRESS is not an IP address"));
	CHECK(std::filesystem::is_empty(dir.path()));
}
