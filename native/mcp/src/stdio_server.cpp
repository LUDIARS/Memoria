// Domain: plugin-framework
#include "stdio_server.hpp"

#include <istream>
#include <mutex>
#include <optional>
#include <ostream>
#include <string>
#include <utility>

#include <portus/thread_pool.hpp>

#include "byte_order_mark.hpp"
#include "protocol.hpp"

namespace memoria::mcp {

namespace {

constexpr std::size_t kWorkers = 4;
constexpr std::size_t kMaxLineBytes = 10 * 1024 * 1024;		//Node 版の部品と同じ

//1 行を読む (改行は含めない)。閉じていれば nullopt。長すぎる行は、その行だけを捨てて空にする
std::optional<std::string> read_line(std::istream& input) {
	std::string line;
	bool is_too_long = false;
	for (char c = '\0'; input.get(c);) {
		if (c == '\n') {
			if (line.ends_with('\r')) line.pop_back();
			return is_too_long ? std::string() : line;
		}
		if (line.size() >= kMaxLineBytes) is_too_long = true;
		else line += c;
	}
	return std::nullopt;		//改行の無い最後の行は、まだ途中とみなす
}

}

void serve_stdio(const MemoriaClient& memoria, std::istream& input, std::ostream& output) {
	std::mutex writing;
	const auto reply = [&](const Call& call) {
		const std::string line = answer(memoria, call);
		const std::lock_guard lock(writing);
		output << line << '\n' << std::flush;
	};
	portus::ThreadPool workers(kWorkers);		//破棄するときに、受けた仕事を終える
	while (std::optional<std::string> line = read_line(input)) {
		std::optional<Call> call = read_call(without_byte_order_mark(*line));
		if (!call) continue;
		const bool is_queued = needs_memoria(*call) && workers.submit([&reply, call = *call] { reply(call); });
		if (!is_queued) reply(*call);
	}
}

}
