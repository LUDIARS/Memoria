// Domain: web-frontend
#pragma once
//フィードの登録・探し方・一覧
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::rss_screen {

//サイトから探したもの
struct FoundFeeds {
	std::string site;
	std::optional<portus::Json> items;		//まだ探していなければ nullopt
};

[[nodiscard]] Html feed_view(const Visit& visit, const portus::Json& feeds, const portus::Json& presets, const FoundFeeds& found);

}
