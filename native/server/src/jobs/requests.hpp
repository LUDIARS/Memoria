// Domain: service-runtime
#pragma once
//裏の仕事を頼む口。頼む側 (しおり・閲覧の記録など) はこの関数だけを知り、中身はその仕事の領域が入れる (app.cpp で繋ぐ)
#include <functional>
#include <string>
#include <vector>

namespace memoria::server::jobs {

//空の関数を呼ぶと失敗するので、組み立てのときに app.cpp が全部を入れる
struct Requests {
	std::function<void(double bookmark_id)> summary;
	std::function<void(const std::string& date, const std::string& improve)> diary;
	std::function<void(const std::string& week_start)> weekly;
	//次の 3 つは、初めて見たものだけを積む
	std::function<void(const std::string& url)> page_metadata;
	std::function<void(const std::string& url)> domain;
	std::function<void(const std::string& process_name, const std::vector<std::string>& recent_titles)> application;
};

}
