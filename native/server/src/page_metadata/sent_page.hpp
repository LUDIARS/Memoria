// Domain: feed-ingestion
#pragma once
//ブラウザの拡張が送ってきた HTML から、リンクカードの材料を覚える
#include <string>

#include "db/shared_database.hpp"

namespace memoria::server::page_metadata {

//利用者が見ていたままの HTML なので、サーバが取りに行って得た材料より優先する。title は、HTML に題名が無いときに使う
//  url が URL として読めなければ std::invalid_argument
void remember_sent_page(db::SharedDatabase& database, const std::string& url, const std::string& title, const std::string& html);

}
