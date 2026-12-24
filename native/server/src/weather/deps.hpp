// Domain: environment-sensing
#pragma once
//天気の処理が皆で使うもの
#include "blackbox/engine.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::weather {

struct WeatherDeps {
	db::SharedDatabase& database;
	blackbox::Engine& engine;
	llm::Runner& llm;
	EnvLookup env;
	runtime::StopFlag stop;
};

}
