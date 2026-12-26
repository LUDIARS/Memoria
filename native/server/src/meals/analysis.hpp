// Domain: environment-sensing
#pragma once
//食事の写真と食品の名前を LLM に見せて、内容・カロリー・栄養素を推定させる (server/meals.ts)
#include <filesystem>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::meals {

struct PhotoAnalysis {
	std::string description;
	portus::Json calories;		//数か null
	portus::Json items;			//[{ name, calories }]
	portus::Json nutrients;		//{ protein_g, … }。1 つも分からなければ null
};

//どちらも、失敗は std::exception、stop での打ち切りは runtime::Stopped
[[nodiscard]] PhotoAnalysis analyze_photo(llm::Runner& llm, const std::filesystem::path& photo, const runtime::StopFlag& stop);

struct CalorieEstimate {
	std::optional<double> calories;
	portus::Json nutrients;
};

[[nodiscard]] CalorieEstimate estimate_calories(llm::Runner& llm, const std::string& food_name, const runtime::StopFlag& stop);

}
