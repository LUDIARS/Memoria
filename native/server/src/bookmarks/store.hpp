// Domain: memo-and-diary
#pragma once
//ブックマークの表 (bookmarks・bookmark_categories・accesses)
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::bookmarks {

struct Filter {
	std::optional<std::string> category;
	std::optional<std::string> search;		//題名・URL・要約・メモの部分一致。% と _ も、ただの文字として探す
};

struct Page {
	double limit = 0;
	double offset = 0;
};

//sort は created_desc・created_asc・accessed_desc・accessed_asc・title_asc。知らない名前は created_desc
//  page が無ければ全部。1 件は表の全部の列 + categories
[[nodiscard]] portus::Json list(db::Database& db, const Filter& filter = {}, std::string_view sort = {}, const std::optional<Page>& page = {});
[[nodiscard]] std::int64_t count(db::Database& db, const Filter& filter);

//1 件 (list と同じ形)。無ければ null。id は要求から来た数のまま渡す (NaN はどれにも当たらない)
[[nodiscard]] portus::Json find(db::Database& db, double id);
//同じ URL が何件かあれば、いちばん新しいもの
[[nodiscard]] std::optional<std::int64_t> find_by_url(db::Database& db, std::string_view url);

struct NewBookmark {
	std::string url;
	std::string title;
	std::string html_file;
};
//作った時を、最初に開いた時として数える
std::int64_t insert(db::Database& db, const NewBookmark& bookmark);
//開いたことにはしない
std::int64_t insert_unopened(db::Database& db, const NewBookmark& bookmark);

struct ImportedBookmark {
	std::string url;
	std::string title;
	std::optional<std::string> summary;
	std::string memo;
	std::vector<std::string> categories;
	std::string html_file;		//本文が無ければ空
};
std::int64_t insert_imported(db::Database& db, const ImportedBookmark& bookmark);

void update(db::Database& db, double id, const std::optional<std::string>& memo, const std::optional<std::vector<std::string>>& categories);
//いまの要約を見せたまま、作り直しを待つ印を付ける
void mark_summary_pending(db::Database& db, double id);

struct Summary {
	std::string text;
	std::vector<std::string> categories;
};
//分類は、手で付けたものも含めて入れ替える
void save_summary(db::Database& db, double id, const Summary& summary);
//前の要約と分類は残す
void fail_summary(db::Database& db, double id, std::string_view error);
//作り直しを取り消した。前の要約があれば「済み」に戻し、無ければ、取り消したことを残す
void cancel_summary(db::Database& db, double id);
//要約を頼まなかった印を付ける (待っていたものだけ)。あとから「再要約」で作れる
void skip_summary(db::Database& db, double id);
void skip_pending_summaries(db::Database& db);
//要約を待っているものの番号。古い順
[[nodiscard]] std::vector<double> list_pending(db::Database& db);

//消した行の HTML のファイル名。行が無ければ nullopt
std::optional<std::string> remove(db::Database& db, double id);

void record_access(db::Database& db, std::int64_t id);
[[nodiscard]] portus::Json list_accesses(db::Database& db, double id);

}
