// Domain: location-and-presence
#include "wifi/current.hpp"

#include <chrono>
#include <cstddef>

#include <lapilli/process.hpp>
#include <portus/text.hpp>

#include "net/interfaces.hpp"
#include "wifi/wired.hpp"

namespace memoria::server::wifi {

namespace {

constexpr std::chrono::seconds kTimeout{ 8 };		//時間のかかる命令は、1 回の問い合わせに 1 つ。画面は 10 秒で諦める
constexpr std::size_t kMaxOutput = 1024 * 1024;

}

RunCommand os_commands(const std::atomic<bool>& stop) {
	return [&stop](const std::vector<std::string>& argv) -> std::optional<std::string> {
		lapilli::process::Spec spec;
		spec.argv = argv;
		spec.timeout = kTimeout;
		spec.max_stdout = kMaxOutput;
		spec.max_stderr = kMaxOutput;
		const lapilli::process::Result result = lapilli::process::run(spec, &stop);
		if (!result.ok()) return std::nullopt;
		return portus::utf8_decode_lossy(result.out, false);
	};
}

std::optional<Wifi> current_wifi(const std::atomic<bool>& stop) {
	const RunCommand run = os_commands(stop);
#ifdef _WIN32
	return windows_wifi(run);
#else
	return linux_wifi(run);
#endif
}

bool is_wired_now() {
	return has_wired_connection(net::active_interfaces());
}

const char* platform_name() {
#ifdef _WIN32
	return "win32";
#else
	return "linux";
#endif
}

}
