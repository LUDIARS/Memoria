// Domain: code-volume
#pragma once
//GitHub のコミット 1 つごとの変更行数と、その控えのファイル
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::code_volume {

//検索に使う本人の名前
struct Author {
	bool is_login = true;		//偽ならメールアドレス
	std::string value;
};

struct CommitRef {
	std::string sha;
	std::string repo;		//"owner/name"
};

//{ sha, repo, authoredAt, additions, deletions, files: [{ path, additions, deletions }], filesTruncated }。Node 版の控えと同じ形で、
//コードかどうかは集計のときに files から決める (決め方を変えても、取り直さなくてよい)
using Commit = portus::Json;

//控えのファイル。変更行数は後から変わらないので、1 度取ったものは取り直さない
class CommitCache {
public:
	//ファイルが無ければ空で始める。古い版の控えは読み捨てる。読めなければ std::exception
	explicit CommitCache(std::filesystem::path path);

	[[nodiscard]] const Commit* find(const std::string& sha) const;
	void add(Commit commit);
	void save() const;

private:
	const std::filesystem::path path_;
	std::vector<Commit> commits_;
	std::map<std::string, std::size_t> positions_;
};

}
