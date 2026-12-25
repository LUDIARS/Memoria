// Domain: http-api
#include "settings/maps_key.hpp"

#include "chains/ledger.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server::settings;

namespace {

//一覧だけを差し替えた gcloud。取りに行った鍵の名前を asked に残す
GcloudCommand gcloud_with(const std::string& list, std::string& asked) {
	return [=, &asked](const std::vector<std::string>& args) -> CommandResult {
		if (args.front() == "services" && args[2] == "list") return { 0, list, "" };
		if (args.front() == "services") asked = args[3];
		return { 0, " value \n", "" };
	};
}

FoundMapsKey find(const GcloudCommand& gcloud) {
	const memoria::server::runtime::TempDir dir("memoria-maps-key-test");
	memoria::server::chains::Ledger ledger(dir.path(), portus::Logger{});
	FoundMapsKey found;
	std::string kept;
	try {
		(void)ledger.run_here("lane", "", [&](memoria::server::chains::Step& step) {
			found = find_maps_key(gcloud, [&](const std::string& key) { kept = key; }, step);
			return portus::Json::object();
		});
	} catch (const MapsKeyMissing& missing) {
		found = missing.found();
	}
	CHECK_STR(kept, found.key.value_or(""));
	return found;
}

}

TEST(maps_key_picked, "地図の鍵: 地図の API に限った鍵を先に選ぶ") {
	std::string asked;
	const FoundMapsKey found = find(gcloud_with(R"([null, {"name":"a"}, {"name":"b","restrictions":{"apiTargets":[{"service":"GEOCODING-backend"}]}}])", asked));
	CHECK_STR(asked, "b");
	CHECK_STR(found.key.value_or(""), "value");
	CHECK_STR(found.reply.dump(), R"({"ok":true,"apiKey":"value","project":"value","picked":"b"})");
}

TEST(maps_key_odd_name, "地図の鍵: 形の違う名前は、コマンドの引数に使わない") {
	for (const char* name : { "a & calc", "--impersonate", "a\\\"b", "%PATH%", "" }) {
		std::string asked = "(なし)";
		const FoundMapsKey found = find(gcloud_with("[{\"name\":\"" + std::string(name) + "\"}]", asked));
		CHECK(!found.key);
		CHECK_STR(asked, "(なし)");
		CHECK_STR(found.reply.at("reason").as_string(), "no_keys");
	}
}
