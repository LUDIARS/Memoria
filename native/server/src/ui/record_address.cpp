// Domain: web-frontend
#include "ui/record_address.hpp"

#include "ui/address.hpp"

namespace memoria::server::ui {

std::string record_address(std::string_view kind, std::string_view id) {
	if (kind == "bookmark") return address("/ui/database/bookmarks", { { "open", id } });
	if (kind == "dictionary") return address("/ui/database/dict", { { "open", id } });
	if (kind == "dig") return address("/ui/dig", { { "open", id } });
	if (kind == "cloud") return address("/ui/dig", { { "cloud", id } });
	return "";
}

}
