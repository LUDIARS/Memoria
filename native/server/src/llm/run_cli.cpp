// Domain: ai-hub
#include "llm/run_cli.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

#include <lapilli/one_shot.hpp>
#include <portus/text.hpp>

#include "js/text.hpp"
#include "llm/codex_events.hpp"

namespace memoria::server::llm {

namespace {

namespace process = lapilli::process;
namespace one_shot = lapilli::one_shot;

//上限を決めていない仕事でも、暴走した CLI にメモリを使い切らせない
constexpr std::size_t kDefaultMaxOutputBytes = std::size_t{ 32 } << 20;
constexpr std::size_t kErrorUnits = 400;

//起こすプログラムと引数・環境を決める
process::Spec launch_spec(const CliRequest& request) {
	process::Spec spec;
	spec.env_mode = process::EnvMode::replace;
	if (request.provider != Provider::claude && request.provider != Provider::codex) {
		spec.argv = { request.bin };
		spec.argv.insert(spec.argv.end(), request.args.begin(), request.args.end());
		spec.env = request.env;
		return spec;
	}
	one_shot::PrepareOptions options;
	options.policy = one_shot::Policy::allow_node_entry;	//npm で入れた CLI も Node 版と同じに動かす
	options.env = request.env;
	try {
		one_shot::Launch launch = one_shot::prepare(request.bin, request.args, options);
		spec.argv = { launch.file };
		spec.argv.insert(spec.argv.end(), launch.args.begin(), launch.args.end());
		spec.env = std::move(launch.env);
	} catch (const one_shot::OneShotError& error) {
		throw std::runtime_error("spawn " + request.bin + ": " + error.what());
	}
	return spec;
}

std::string spawn_failure(const process::SpawnError& error, const std::string& program) {
	const bool is_plain = error.kind == process::SpawnErrorKind::not_found || error.kind == process::SpawnErrorKind::not_executable;
	return is_plain ? "spawn " + program + " " + error.errno_name : error.message;
}

}

std::string run_cli(const CliRequest& request) {
	const std::string label(info(request.provider).name);
	const std::size_t limit = request.max_output_bytes.value_or(kDefaultMaxOutputBytes);
	process::Spec spec = launch_spec(request);
	spec.cwd = request.cwd;
	spec.stdin_data = request.prompt;
	spec.timeout = std::chrono::milliseconds(std::max(request.timeout_ms, 1));
	spec.max_stdout = limit;
	spec.max_stderr = limit;

	const process::Result result = process::run(spec, request.stop.get());
	if (result.cancelled) throw runtime::Stopped{};
	if (result.spawn_error) throw std::runtime_error(label + " CLI: " + spawn_failure(*result.spawn_error, spec.argv.front()));
	if (result.timed_out) throw std::runtime_error(label + " CLI timed out after " + std::to_string(request.timeout_ms) + "ms");
	if (result.output_overflow || result.out.size() + result.err.size() > limit) throw std::runtime_error(label + " CLI output limit exceeded");
	if (result.exit_code != 0) {
		std::string message = label + " CLI exited " + (result.signal == 0 ? std::to_string(result.exit_code) : "null");
		if (!request.max_output_bytes) message += ": " + js::slice_units(portus::utf8_decode_lossy(result.err, false), kErrorUnits);
		throw std::runtime_error(message);
	}
	const std::string output = portus::utf8_decode_lossy(result.out, false);
	return request.provider == Provider::codex ? last_codex_message(output) : output;
}

}
