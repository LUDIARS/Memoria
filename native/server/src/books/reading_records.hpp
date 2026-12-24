// Domain: books
#pragma once
//読んだ本の記録のファイルを読む (server/books/import-parse.ts)。Kindle のデータの書き出し・ブクログ・読書メーターの CSV と、Kindle の My Clippings.txt
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::books {

struct ReadingRecord {
	std::string title;
	std::vector<std::string> authors;
	std::optional<std::string> isbn13;
	std::optional<std::string> asin;
	std::optional<std::string> read_on;
};

enum class RecordFormat { automatic, csv, clippings };

[[nodiscard]] std::vector<ReadingRecord> read_records(std::string_view text, RecordFormat format);

//引用符の中の改行・カンマ・二重の引用符も読む。空の行は落とす
[[nodiscard]] std::vector<std::vector<std::string>> read_csv(std::string_view text);

}
