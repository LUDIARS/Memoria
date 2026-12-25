// Domain: books
//読んだ本の記録の取り込み (CSV と Kindle のメモ)
#include "../fuzz_input.hpp"
#include "books/names.hpp"
#include "books/reading_records.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	for (const books::RecordFormat format : { books::RecordFormat::automatic, books::RecordFormat::csv, books::RecordFormat::clippings }) {
		for (const books::ReadingRecord& record : books::read_records(text, format)) {
			if (record.isbn13) fuzz::require(books::normalize_isbn13(*record.isbn13) == record.isbn13, "ISBN を直し直すと変わる");
			(void)books::title_key(record.title);
			(void)books::guess_series(record.title);
		}
	}
	(void)books::normalize_date(text);
	(void)books::clean_authors({ text });
	return 0;
}
