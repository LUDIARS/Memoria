// Domain: http-api
#include "settings/maps_key.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <string_view>

#include <lapilli/process.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::settings {

using portus::Json;

namespace {

constexpr std::chrono::seconds kTimeout{ 60 };
constexpr std::size_t kMaxOutputBytes = std::size_t{ 8 } << 20;
constexpr std::string_view kMapsServices[] = { "maps", "geocoding", "geolocation", "places" };

constexpr const char* kExecFailed = "exec_failed";

//単位の失敗の種類に使える字にする
std::string kind_of(std::string reason) {
	std::ranges::replace(reason, '_', '-');
	return reason;
}

std::string trimmed(std::string_view text) {
	return std::string(portus::ecma_trim(text));
}

FoundMapsKey failed(const char* reason, std::string error) {
	return { Json::object({ { "ok", false }, { "reason", reason }, { "error", std::move(error) } }), std::nullopt };
}

FoundMapsKey failed(const char* reason, std::string error, const std::string& project) {
	FoundMapsKey found = failed(reason, std::move(error));
	found.reply.set("project", project);
	return found;
}

std::vector<Json> parse_keys(const std::string& text) {
	try {
		return Json::parse(text).items();
	} catch (const portus::JsonError&) {
		return {};
	}
}

const Json::Array& api_targets(const Json& key) {
	return key.at("restrictions").at("apiTargets").items();
}

bool is_for_maps(const Json& key) {
	const auto& targets = api_targets(key);
	return std::any_of(targets.begin(), targets.end(), [](const Json& target) {
		const std::string service = portus::to_lower(target.at("service").as_string());
		return std::any_of(std::begin(kMapsServices), std::end(kMapsServices), [&](std::string_view name) { return service.find(name) != std::string::npos; });
	});
}

const Json& pick_key(const std::vector<Json>& keys) {
	auto found = std::find_if(keys.begin(), keys.end(), is_for_maps);
	if (found == keys.end()) found = std::find_if(keys.begin(), keys.end(), [](const Json& key) { return api_targets(key).empty(); });
	return found == keys.end() ? keys.front() : *found;
}

//"projects/<番号>/locations/global/keys/<id>"。Windows では cmd.exe を通るので、この形の文字だけを次の引数に使う
bool is_resource_name(std::string_view name) {
	return !name.empty() && name.front() != '-' && std::all_of(name.begin(), name.end(), [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_' || c == '.' || c == ':';
	});
}

std::vector<std::string> gcloud_argv(const std::vector<std::string>& args) {
#ifdef _WIN32
	//gcloud は .cmd なので cmd.exe が要る。引数はすべて決まった文か is_resource_name を通ったもの
	std::string line = "gcloud";
	for (const std::string& arg : args) line += " " + arg;
	return { "cmd.exe", "/d", "/s", "/c", line };
#else
	std::vector<std::string> argv = { "gcloud" };
	argv.insert(argv.end(), args.begin(), args.end());
	return argv;
#endif
}

}

MapsKeyMissing::MapsKeyMissing(FoundMapsKey found)
	: chains::Failure(kind_of(found.reply.at("reason").as_string()), found.reply.at("reason").as_string() == kExecFailed, found.reply.at("error").as_string()), found_(std::move(found)) {}

FoundMapsKey find_maps_key(const GcloudCommand& gcloud, const std::function<void(const std::string& key)>& keep, chains::Step& step) {
	const chains::Part tool{ .name = "tool-check" };
	const chains::Part account{ .name = "account", .after = tool.name };
	const chains::Part selection{ .name = "project", .after = account.name };
	const chains::Part listing{ .name = "key-list", .after = selection.name };
	const chains::Part reading{ .name = "key-read", .after = listing.name, .effect = portus::UnitEffect::committed };
	for (const chains::Part& part : { tool, account, selection, listing, reading }) step.plan(part);

	step.run(tool, [&](chains::Step&) {
		if (gcloud({ "--version" }).code != 0) throw MapsKeyMissing(failed("not_installed", "gcloud CLI が PATH に見つかりません"));
	});
	step.run(account, [&](chains::Step&) {
		const CommandResult found = gcloud({ "auth", "list", "--filter=status:ACTIVE", "--format=value(account)" });
		if (found.code != 0 || trimmed(found.out).empty()) throw MapsKeyMissing(failed("not_authenticated", "gcloud auth login が必要です"));
	});
	const std::string project = step.run(selection, [&](chains::Step& unit) {
		std::string name = trimmed(gcloud({ "config", "get-value", "project" }).out);
		if (name.empty() || name == "(unset)") throw MapsKeyMissing(failed("no_project", "`gcloud config set project <PROJECT_ID>` で active project を設定してください"));
		unit.result(Json::object({ { "project", name } }));
		return name;
	});
	struct Picked {
		std::string name;
		Json shown;
	};
	const Picked picked = step.run(listing, [&](chains::Step& unit) {
		const CommandResult list = gcloud({ "services", "api-keys", "list", "--format=json" });
		if (list.code != 0) {
			const std::string error = trimmed(list.err);
			throw MapsKeyMissing(failed(kExecFailed, error.empty() ? "list failed" : error));
		}
		const std::vector<Json> keys = parse_keys(list.out);
		if (keys.empty()) throw MapsKeyMissing(failed("no_keys", "project にまだ API key がありません", project));
		const Json& key = pick_key(keys);
		const std::string& name = key.at("name").as_string();
		if (!is_resource_name(name)) throw MapsKeyMissing(failed("no_keys", "使える key を抽出できませんでした", project));
		Json shown = key.at("displayName").is_null() ? Json(name) : key.at("displayName");
		unit.result(Json::object({ { "picked", shown } }));
		return Picked{ name, std::move(shown) };
	});
	return step.run(reading, [&](chains::Step&) {
		const CommandResult secret = gcloud({ "services", "api-keys", "get-key-string", picked.name, "--format=value(keyString)" });
		const std::string key = trimmed(secret.out);
		if (secret.code != 0 || key.empty()) {
			const std::string error = trimmed(secret.err);
			FoundMapsKey found = failed("no_string", error.empty() ? "keyString を取得できませんでした" : error, project);
			found.reply.set("picked", picked.shown);
			throw MapsKeyMissing(std::move(found));
		}
		keep(key);
		return FoundMapsKey{ Json::object({ { "ok", true }, { "apiKey", key }, { "project", project }, { "picked", picked.shown } }), key };
	});
}

CommandResult run_gcloud(const std::vector<std::string>& args, const runtime::StopFlag& stop) {
	lapilli::process::Spec spec;
	spec.argv = gcloud_argv(args);
	spec.timeout = kTimeout;
	spec.max_stdout = kMaxOutputBytes;
	spec.max_stderr = kMaxOutputBytes;
	const lapilli::process::Result result = lapilli::process::run(spec, stop.get());
	if (result.cancelled) throw runtime::Stopped{};
	return { result.exit_code, portus::utf8_decode_lossy(result.out, false), portus::utf8_decode_lossy(result.err, false) };
}

}
