// Domain: web-frontend
#pragma once
//AI: おすすめ・AI 記事・記事ネタ・AI アドバイス・更新クローラー・トレンド
#include "ui/screens.hpp"

namespace memoria::server::ui {

void add_ai_screens(Screens& screens);

namespace ai_screen {

void add_recommend_screens(Screens& screens);
void add_article_screens(Screens& screens);
void add_seed_screens(Screens& screens);
void add_advice_screens(Screens& screens);
void add_release_screens(Screens& screens);
void add_trend_screens(Screens& screens);

}

}
