// Domain: service-runtime
#pragma once
//裏の仕事を頼む口。頼む側 (しおり・閲覧の記録・食事など) はこの関数だけを知り、中身はその仕事の領域が入れる (app.cpp で繋ぐ)
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace memoria::server::jobs {

//空の関数を呼ぶと失敗するので、組み立てのときに app.cpp が全部を入れる
struct Requests {
	std::function<void(double bookmark_id)> summary;
	std::function<void(double cloud_id, const std::string& docs, const std::string& label)> word_cloud;
	std::function<void(double session_id, const std::string& query, const std::string& search_engine, const std::optional<std::string>& theme)> dig;
	std::function<void(const std::string& date, const std::string& improve)> diary;
	std::function<void(const std::string& week_start)> weekly;
	std::function<void(double meal_id)> meal_vision;
	//addition_index が -1 なら食事そのもの、0 以上なら追加した品
	std::function<void(double meal_id, int addition_index, const std::string& food_name)> meal_calorie;
	//次の 3 つは、初めて見たものだけを積む
	std::function<void(const std::string& url)> page_metadata;
	std::function<void(const std::string& url)> domain;
	std::function<void(const std::string& process_name, const std::vector<std::string>& recent_titles)> application;
};

}
