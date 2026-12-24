// Domain: web-frontend
#include "ui/ai/screens.hpp"

namespace memoria::server::ui {

void add_ai_screens(Screens& screens) {
	ai_screen::add_recommend_screens(screens);
	ai_screen::add_article_screens(screens);
	ai_screen::add_seed_screens(screens);
	ai_screen::add_advice_screens(screens);
	ai_screen::add_release_screens(screens);
	ai_screen::add_trend_screens(screens);
}

}
