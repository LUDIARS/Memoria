// Domain: web-frontend
#pragma once
//ニュース: まとめ・記事の一覧・フィード・興味テーマ・設定
#include "ui/screens.hpp"

namespace memoria::server::ui {

void add_rss_screens(Screens& screens);

namespace rss_screen {

void add_digest_screens(Screens& screens);
void add_article_screens(Screens& screens);
void add_feed_screens(Screens& screens);
void add_interest_screens(Screens& screens);
void add_settings_screens(Screens& screens);

}

}
