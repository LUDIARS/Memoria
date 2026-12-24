// Domain: discord-integration
#pragma once
//本のコマンドと、★のボタン
#include "discord/interactions.hpp"

namespace memoria::server::discord {

[[nodiscard]] bool is_book_command(const std::string& command);
void run_book_command(const BookActions& books, const Interaction& interaction, Answer& answer);

struct BookRating {
	double book_id = 0;
	int stars = 0;
};
//★のボタンの番号 ("book-rate:12:5") を読む。違うボタンなら nullopt
[[nodiscard]] std::optional<BookRating> read_rating_button(const std::string& button_id);
void rate_book(const BookActions& books, const BookRating& rating, Answer& answer);

}
