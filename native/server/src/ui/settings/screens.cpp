// Domain: web-frontend
#include "ui/settings/screens.hpp"

#include "ui/settings/ai_screens.hpp"
#include "ui/settings/connection_screens.hpp"
#include "ui/settings/discord_screens.hpp"
#include "ui/settings/home_screens.hpp"
#include "ui/settings/personal_screens.hpp"
#include "ui/settings/setup_screens.hpp"

namespace memoria::server::ui {

void add_settings_screens(Screens& screens) {
	add_ai_settings_screens(screens);
	add_connection_settings_screens(screens);
	add_personal_settings_screens(screens);
	add_discord_settings_screens(screens);
	add_home_settings_screens(screens);
	add_setup_screens(screens);
}

}
