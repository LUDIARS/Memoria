// Domain: memo-and-diary
#pragma once
//日記の行 (diary_entries) と、その大きな列の置き場所
#include <cstddef>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "diary/sidecars.hpp"

namespace memoria::server::diary {

//入れたものだけを書き換える。error だけは、無ければ消す
struct EntryPatch {
	std::string date;
	std::optional<std::string> summary;
	std::optional<std::string> work_content;
	std::optional<double> work_minutes;
	std::optional<std::string> highlights;
	std::optional<std::string> notes;
	std::optional<std::string> status;
	std::optional<std::string> error;
	SidecarPatch large;
};

class Entries {
public:
	explicit Entries(const std::filesystem::path& data_dir) : sidecars_(data_dir / "diary") {}

	//行に metrics と github_commits を足したもの。無ければ null
	[[nodiscard]] portus::Json find(db::Database& db, const std::string& date) const;
	void save(db::Database& db, const EntryPatch& patch) const;
	void remove(db::Database& db, const std::string& date) const;

	//古い版が DB の列に入れていた集計とコミットを、ファイルへ出して列を空にする。出した行の数を返す。
	//全部出し終えてから DB を確定するので、途中で止まったら次の起動でもう一度同じことをする
	std::size_t move_large_columns_to_files(db::Database& db) const;

private:
	Sidecars sidecars_;
};

//start から end までの日 (両端を含む)。古い順
[[nodiscard]] portus::Json list_entries(db::Database& db, const std::string& start, const std::string& end);

}
