// Domain: web-frontend
#pragma once
//API が英語で断ったわけを、画面の言葉にする
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui {

struct RefusalWord {
	std::string_view reason;		//API の "error" の文
	std::string_view text;
};

//visit.send と同じ。words に載っていないわけは、API の文のまま
portus::Json send_in_words(const Visit& visit, const std::string& method, const std::string& address, const std::optional<portus::Json>& body, std::initializer_list<RefusalWord> words);

}
