// Domain: web-frontend
#include "ui/old_addresses.hpp"

#include "ui/address.hpp"
#include "ui/tab_list.hpp"

namespace memoria::server::ui {

std::string screen_for_old_address(const Visit& visit) {
	const std::string tab = visit.query("tab");
	if (tab == "dig") return address("/ui/dig", { { "open", visit.query("dig") } });
	if (tab == "diary") return address("/ui/diary", { { "date", visit.query("date") } });
	if (tab == "bookmarks" || tab == "weather") return "/ui/database/" + tab;
	if (tab == "rss") return "/ui/rss/discover";		//「好みの記事が見つかりました」の知らせだけが使う
	const Tab* const known = find_tab(tab);
	return home_of(known ? *known : *find_tab(kFirstTab));
}

}
