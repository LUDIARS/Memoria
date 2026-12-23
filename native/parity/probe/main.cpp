//見比べの道具の C++ 側。標準入力の JSON にある仕事を順に動かし、結果を JSON で標準出力へ書く。Node 側は native/parity/lib/node-probe.mjs
//  { "openaiBaseUrl", "runs": [{ "settings", "task", "prompt", "tools", "timeoutMs" }], "queue": { "historyLimit", "jobs": [{ "meta", "error" }] } }
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <future>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <memoria/shared/env.hpp>
#include <portus/json.hpp>

#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "settings/store.hpp"

namespace {

using namespace memoria::server;
using portus::Json;

llm::Task find_task(const std::string& name) {
	const auto tasks = llm::all_tasks();
	const auto found = std::find_if(tasks.begin(), tasks.end(), [&](const llm::TaskInfo& task) { return task.name == name; });
	if (found == tasks.end()) throw std::invalid_argument("unknown task: " + name);
	return found->task;
}

settings::Values values_of(const Json& object) {
	std::map<std::string, std::string, std::less<>> values;
	for (const auto& [key, value] : object.members()) values.emplace(key, value.as_string());
	return settings::Values(std::move(values));
}

llm::Request request_of(const Json& run) {
	llm::Request request;
	request.task = find_task(run.at("task").as_string());
	request.prompt = run.at("prompt").as_string();
	if (const Json* tools = run.find("tools")) {
		request.tools.emplace();
		for (const Json& tool : tools->items()) request.tools->push_back(tool.as_string());
	}
	if (const Json* timeout = run.find("timeoutMs")) request.timeout_ms = static_cast<int>(timeout->as_number());
	return request;
}

Json run_llm(const Json& input) {
	settings::Values values = values_of(Json::object());
	llm::RunnerOptions options;
	options.config = [&values] { return llm::load_config(values, memoria::shared::read_env); };
	options.openai_base_url = input.at("openaiBaseUrl").as_string();
	llm::Runner runner(std::move(options));
	Json results = Json::array();
	for (const Json& run : input.at("runs").items()) {
		values = values_of(run.at("settings"));
		try {
			results.push_back(Json::object({ { "reply", runner.run(request_of(run)) } }));
		} catch (const std::exception& error) {
			results.push_back(Json::object({ { "error", error.what() } }));
		}
	}
	return results;
}

//先頭の仕事を止めたまま 1 回、全部終わってからもう 1 回覗く
Json run_queue(const Json& input) {
	jobs::FifoQueue queue(portus::Logger{}, static_cast<std::size_t>(input.at("historyLimit").as_number()));
	std::promise<void> gate;
	const std::shared_future<void> opened = gate.get_future().share();
	std::vector<std::future<void>> finished;
	for (const Json& job : input.at("jobs").items()) {
		finished.push_back(queue.enqueue(job.at("meta"), [opened, error = job.at("error")] {
			opened.wait();
			if (error.is_string()) throw std::runtime_error(error.as_string());
		}));
	}
	while (!queue.status().is_running) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	Json out = Json::array({ queue.snapshot() });
	gate.set_value();
	for (const auto& one : finished) one.wait();
	out.push_back(queue.snapshot());
	return out;
}

}

int main() {
	try {
		const std::string text{ std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>() };
		const Json input = Json::parse(text);
		Json out = Json::object({ { "runs", run_llm(input) } });
		if (const Json* queue = input.find("queue")) out.set("queue", run_queue(*queue));
		std::cout << out.dump() << std::endl;
		return 0;
	} catch (const std::exception& error) {
		std::fprintf(stderr, "memoria-parity-probe: %s\n", error.what());
		return 1;
	}
}
