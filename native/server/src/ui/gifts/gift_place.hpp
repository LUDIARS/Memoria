// Domain: web-frontend
#pragma once
//ユーザーアプリ > ふるさと納税 の、いま見ている所
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::gift_screen {

inline constexpr const char* kPath = "/ui/userapps/furusato";
inline constexpr const char* kApi = "/plugins/furusato-nozei/api";

struct GiftPlace {
	std::string view;		//"gifts"・"wishes"・"advice"・"income"
	std::string year;

	//読めない年は今年にする
	[[nodiscard]] static GiftPlace of(const Visit& visit);
	[[nodiscard]] std::string address() const;
	[[nodiscard]] GiftPlace with_view(std::string next) const { return { std::move(next), year }; }
};

[[nodiscard]] std::string this_year();

}
