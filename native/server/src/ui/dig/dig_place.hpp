// Domain: web-frontend
#pragma once
//ディグの画面で開いているもの (テーマ・調べもの・雲)。番地のクエリと行き来する
#include <string>
#include <string_view>

#include "ui/visit.hpp"

namespace memoria::server::ui::dig_screen {

inline constexpr const char* kPath = "/ui/dig";
//開くものを変えたときに差し替える場所。書きかけの問いは残す
inline constexpr std::string_view kPlaceParts = "dig-themes dig-theme dig-history dig-cloud dig-result";

struct DigPlace {
	std::string theme;			//選んでいるテーマ。空なら全部
	std::string opened;			//開いている調べものの番号
	std::string cloud;			//開いているワードクラウドの番号
	std::string engine;			//前に選んだ検索エンジン
	//雲の語から掘った調べものの、元の雲と語。そこから作る雲を、元の雲の子にする
	std::string parent_cloud;
	std::string parent_word;
	bool shows_dropped = false;		//雲の、関係の薄い語も出す

	[[nodiscard]] static DigPlace read(const Visit& visit);
	//この場所を開く番地。action を付けると、この場所のまま押すボタンの送り先 ("/3/delete" → "/ui/dig/3/delete?theme=…")
	[[nodiscard]] std::string address(std::string_view action = {}) const;

	[[nodiscard]] DigPlace with_theme(std::string name) const;		//調べものは閉じる
	[[nodiscard]] DigPlace with_opened(std::string id) const;
	[[nodiscard]] DigPlace with_cloud(std::string id) const;
	[[nodiscard]] DigPlace with_dropped(bool is_shown) const;
};

}
