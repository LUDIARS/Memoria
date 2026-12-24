// Domain: discord-integration
#include "discord/book_commands.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>

#include "js/coerce.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr std::string_view kRatingPrefix = "book-rate:";
constexpr int kMaxStars = 5;
constexpr int kFavoriteStars = 4;
constexpr int kBlue = 1;
constexpr int kGray = 2;

Json rating_buttons(double book_id) {
	Json buttons = Json::array();
	std::string stars;
	for (int count = 1; count <= kMaxStars; ++count) {
		stars += "★";
		buttons.push_back(button(std::string(kRatingPrefix) + js::to_string(Json(book_id)) + ":" + std::to_string(count), stars, count >= kFavoriteStars ? kBlue : kGray));
	}
	return button_row(std::move(buttons));
}

//Number(text) が整数なら
std::optional<double> whole(std::string_view text) {
	const double number = js::to_number(Json(text));
	return std::isfinite(number) && std::trunc(number) == number ? std::optional(number) : std::nullopt;
}

WrittenBook written_book(const Json& options) {
	WrittenBook book = { .title = options.at("title").as_string(), .author = options.at("author").as_string(), .rating = {}, .memo = {} };
	if (options.at("rating").is_number()) book.rating = options.at("rating").as_number();
	if (options.at("memo").is_string()) book.memo = options.at("memo").as_string();
	return book;
}

}

bool is_book_command(const std::string& command) {
	constexpr std::array<std::string_view, 4> kCommands = { "book", "books", "book-new", "book-suggest" };
	return std::ranges::find(kCommands, command) != kCommands.end();
}

void run_book_command(const BookActions& books, const Interaction& interaction, Answer& answer) {
	const Json& options = interaction.options;
	if (interaction.command == "books") answer.say_privately(books.shelf(options.at("query").as_string()));
	else if (interaction.command == "book") {
		answer.think_privately();
		const AddedBook added = books.add(written_book(options));
		Json message = text_message(added.message);
		message.set("components", added.needs_rating ? rating_buttons(added.id) : Json::array());
		answer.complete(std::move(message));
	} else if (interaction.command == "book-new") {
		answer.think_privately();
		answer.complete(text_message(books.check_releases()));
	} else if (options.at("refresh").as_bool()) {
		answer.think_privately();
		answer.complete(text_message(books.refresh_suggestions()));
	} else answer.say_privately(books.suggestions());
}

std::optional<BookRating> read_rating_button(const std::string& button_id) {
	if (!button_id.starts_with(kRatingPrefix)) return std::nullopt;
	const std::string_view rest = std::string_view(button_id).substr(kRatingPrefix.size());
	const std::size_t colon = rest.find(':');
	if (colon == std::string_view::npos || rest.find(':', colon + 1) != std::string_view::npos) return std::nullopt;
	const std::optional<double> id = whole(rest.substr(0, colon));
	const std::optional<double> stars = whole(rest.substr(colon + 1));
	if (!id || *id <= 0 || !stars || *stars < 1 || *stars > kMaxStars) return std::nullopt;
	return BookRating{ *id, static_cast<int>(*stars) };
}

void rate_book(const BookActions& books, const BookRating& rating, Answer& answer) {
	Json message = text_message(books.rate(rating.book_id, rating.stars).value_or("その本は見つかりませんでした (削除された可能性があります)。"));
	message.set("components", Json::array());
	answer.replace_message(std::move(message));
}

}
