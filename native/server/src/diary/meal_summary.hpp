// Domain: memo-and-diary
#pragma once
//1 日の食事: カロリーと栄養素の合計
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

struct MealSummary {
	portus::Json meals;				//食べた順
	portus::Json total_calories;	//食事が 1 つも無ければ null
	portus::Json nutrients;			//栄養素の分かる食事が無ければ null
	portus::Json pfc_label;			//"P:20% / F:30% / C:50%"。出せなければ null
};

[[nodiscard]] MealSummary summarize_meals(db::Database& db, const std::string& date);

}
