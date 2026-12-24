// Domain: github-access
#include "github/cli_token.hpp"

#include <lapilli/process.hpp>
#include <portus/text.hpp>

namespace memoria::server::github {

std::string find_cli_token(const EnvLookup& env, const runtime::StopFlag& stop) {
	for (const char* const name : { "MEMORIA_GH_TOKEN", "GITHUB_TOKEN" }) {
		if (const std::string token = env(name).value_or(""); !token.empty()) return token;
	}
	lapilli::process::Spec spec;
	spec.argv = { "gh", "auth", "token" };
	spec.timeout = std::chrono::seconds(10);
	spec.stderr_tail_only = true;
	const lapilli::process::Result result = lapilli::process::run(spec, stop.get());
	if (result.cancelled) throw runtime::Stopped{};
	return result.ok() ? std::string(portus::ecma_trim(result.out)) : "";
}

}
