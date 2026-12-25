// Domain: network-monitor
#include "packet_monitor/inspection.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/ip_address.hpp"
#include "runtime/live_process.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;

namespace {

constexpr std::size_t kMaxTextUnits = 256 * 1024;
constexpr std::size_t kMaxErrorBytes = 64 * 1024;
constexpr std::size_t kErrorLines = 5;
constexpr std::chrono::seconds kStopGrace{ 2 };		//tshark は決めた長さで自分で終わる。終わらないときだけ、この後に止める
constexpr const char* kUsualTshark = "C:\\Program Files\\Wireshark\\tshark.exe";

bool is_letter_or_digit(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

//点で区切った 1 つ
bool is_host_label(std::string_view label) {
	constexpr std::size_t kMaxLabel = 63;
	return !label.empty() && label.size() <= kMaxLabel && is_letter_or_digit(label.front()) && is_letter_or_digit(label.back())
		&& std::ranges::all_of(label, [](char c) { return is_letter_or_digit(c) || c == '-'; });
}

bool is_host_name(std::string_view name) {
	constexpr std::size_t kMaxName = 253;
	if (name.size() > kMaxName) return false;
	if (name.ends_with('.')) name.remove_suffix(1);
	const std::vector<std::string> labels = portus::split(name, '.');
	if (labels.empty() || !std::ranges::all_of(labels, is_host_label)) return false;
	//最後が数字だけのものは、崩れた IPv4 とみなす
	return !std::ranges::all_of(labels.back(), [](char c) { return c >= '0' && c <= '9'; });
}

bool is_ip_literal(const std::string& target) {
	return net::parse_ip_address(target).has_value();
}

std::string display_filter(const std::string& target) {
	if (is_ip_literal(target)) return "ip.addr == " + target;
	const std::string quoted = "\"" + target + "\"";
	return "tls.handshake.extensions_server_name == " + quoted + " or http.host == " + quoted + " or dns.qry.name == " + quoted;
}

//(text.match(/^Frame \d+: /gm) || []).length
std::size_t count_frames(std::string_view text) {
	constexpr std::string_view kMark = "Frame ";
	const auto is_digit = [&](std::size_t at) { return at < text.size() && text[at] >= '0' && text[at] <= '9'; };
	std::size_t count = 0;
	for (std::size_t at = text.find(kMark); at != std::string_view::npos; at = text.find(kMark, at + 1)) {
		if (at > 0 && text[at - 1] != '\n' && text[at - 1] != '\r') continue;
		std::size_t end = at + kMark.size();
		if (!is_digit(end)) continue;
		while (is_digit(end)) ++end;
		if (text.substr(end).starts_with(": ")) ++count;
	}
	return count;
}

std::string last_lines(std::string_view text) {
	const std::string_view trimmed = portus::ecma_trim(text);
	std::size_t start = trimmed.size();
	for (std::size_t i = 0; i < kErrorLines && start != std::string_view::npos && start != 0; ++i) start = trimmed.rfind('\n', start - 1);
	return std::string(start == std::string_view::npos || start == 0 ? trimmed : trimmed.substr(start + 1));
}

//tshark の出したもの。大きすぎれば頭だけを残し、止めるように伝える
class Output {
public:
	void receive(runtime::LiveProcess::Output kind, std::string_view text) {
		if (kind == runtime::LiveProcess::Output::error) {
			error_ += text;
			if (error_.size() > kMaxErrorBytes) error_.erase(0, error_.size() - kMaxErrorBytes);
			return;
		}
		if (is_full()) return;
		text_ += text;
		//UTF-16 の数え方。続きのバイトは数えず、4 バイトの文字は 2 つに数える
		for (const char c : text) {
			const auto byte = static_cast<unsigned char>(c);
			if ((byte & 0xC0) != 0x80) units_ += byte >= 0xF0 ? 2 : 1;
		}
	}

	[[nodiscard]] bool is_full() const { return units_ > kMaxTextUnits; }
	[[nodiscard]] std::string text() const {
		const std::string decoded = portus::utf8_decode_lossy(text_, false);
		return is_full() ? js::slice_units(decoded, kMaxTextUnits) + "\n... (truncated)" : decoded;
	}
	[[nodiscard]] std::string error() const { return last_lines(portus::utf8_decode_lossy(error_, false)); }

private:
	std::string text_;
	std::string error_;
	std::size_t units_ = 0;
};

struct Outcome {
	std::string text;
	std::string error;		//起こせなかった理由か、標準エラーの終わり
	std::optional<int> exit_code;
	bool is_launched = false;
};

Outcome run_tshark(const runtime::LaunchSpec& spec, std::chrono::milliseconds patience, const runtime::StopFlag& stop) {
	Outcome outcome;
	try {
		runtime::LiveProcess process(spec);
		Output output;
		const auto deadline = std::chrono::steady_clock::now() + patience;
		outcome.exit_code = process.communicate("", [&](runtime::LiveProcess::Output kind, std::string_view text) { output.receive(kind, text); },
			[&] { return output.is_full() || runtime::is_stopped(stop) || std::chrono::steady_clock::now() >= deadline; });
		outcome.is_launched = true;
		outcome.text = output.text();
		outcome.error = output.error();
	} catch (const runtime::LaunchError& error) {
		outcome.error = error.what();
	}
	if (runtime::is_stopped(stop)) throw runtime::Stopped{};
	return outcome;
}

Json failure_of(const Outcome& outcome, bool has_text) {
	if (outcome.is_launched && has_text) return Json();
	if (!outcome.error.empty()) return outcome.error;
	if (outcome.exit_code.value_or(0) != 0) return "tshark exited " + std::to_string(*outcome.exit_code);
	return "対象のパケットを観測できませんでした";
}

}

bool is_inspectable(const std::string& target) {
	return is_ip_literal(target) || is_host_name(target);
}

std::string find_tshark(const EnvLookup& env) {
	std::error_code error;
	if (const std::optional<std::string> written = env("MEMORIA_TSHARK_BIN"); written && !written->empty() && std::filesystem::exists(shared::path_from_utf8(*written), error)) return *written;
	return std::filesystem::exists(kUsualTshark, error) ? kUsualTshark : "tshark";
}

Inspection inspect(const std::string& tshark, const InspectionRequest& request, const runtime::StopFlag& stop) {
	const std::string capture_filter = "host " + request.target;
	const std::string display = display_filter(request.target);
	const runtime::LaunchSpec spec{
		.argv = {
			tshark, "-i", js::to_string(Json(request.adapter_index)), "-l", "-n", "-c", js::to_string(Json(request.max_packets)),
			"-a", "duration:" + js::to_string(Json(request.max_seconds)), "-f", capture_filter, "-Y", display, "-V",
		},
		.cwd = std::filesystem::current_path(), .env = lapilli::process::current_environment(),
	};
	const auto capture_time = std::chrono::milliseconds(static_cast<std::int64_t>(request.max_seconds * 1000));
	const Outcome outcome = run_tshark(spec, capture_time + kStopGrace, stop);
	const std::string text(portus::ecma_trim(outcome.text));
	const bool has_failed = text.empty() && (!outcome.is_launched || outcome.exit_code.value_or(0) != 0);
	return { Json::object({
		{ "target", request.target }, { "adapter_index", request.adapter_index }, { "bpf_filter", capture_filter }, { "display_filter", display },
		{ "max_packets", request.max_packets }, { "max_seconds", request.max_seconds }, { "finished_at", portus::iso_time(portus::now_ms()) },
		{ "packets", count_frames(outcome.text) }, { "text", text }, { "error", failure_of(outcome, !text.empty()) },
	}), !has_failed ? "" : outcome.is_launched ? "tshark-failed" : "tshark-missing" };
}

std::string InspectionCache::key_of(const InspectionRequest& request) {
	return js::to_string(Json(request.adapter_index)) + "|" + request.target;
}

std::optional<Json> InspectionCache::find(const InspectionRequest& request) const {
	const std::lock_guard lock(mutex_);
	const auto found = kept_.find(key_of(request));
	return found == kept_.end() ? std::nullopt : std::optional(found->second);
}

void InspectionCache::keep(const InspectionRequest& request, const Json& result) {
	const std::lock_guard lock(mutex_);
	kept_.insert_or_assign(key_of(request), result);
}

void InspectionCache::clear() {
	const std::lock_guard lock(mutex_);
	kept_.clear();
}

}
