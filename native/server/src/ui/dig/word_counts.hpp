// Domain: web-frontend
#pragma once
//文から、図に出す語を数える (前の画面の digCloudTokenize)
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace memoria::server::ui::dig_screen {

//語と回数。初めに出てきた順
class WordCounts {
public:
	struct Item {
		std::string key;		//英字は小文字
		std::string word;		//初めに出てきた書き方
		int count = 0;
	};

	void add(const std::string& key, const std::string& word, int count);
	[[nodiscard]] bool contains(const std::string& key) const { return places_.contains(key); }
	[[nodiscard]] const std::vector<Item>& items() const { return items_; }

private:
	std::vector<Item> items_;
	std::unordered_map<std::string, std::size_t> places_;
};

//英字の語は 3〜24 文字、かなと漢字の続きは 2〜12 文字。それより長いものは語でなく文とみなす。ありふれた語は除く
[[nodiscard]] WordCounts count_words(std::string_view text);

//画面の見た目を決めるための、文字の見分け
[[nodiscard]] bool has_japanese(std::string_view word);
//数字・大文字まじり・短いカタカナの語は、具体的なもの (製品名や版) とみなす
[[nodiscard]] bool looks_concrete(std::string_view word);

}
