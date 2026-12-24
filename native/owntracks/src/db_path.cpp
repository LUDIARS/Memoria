// Domain: location-and-presence
#include "db_path.hpp"

#include <filesystem>

#include "memoria/shared/path_text.hpp"

namespace memoria::owntracks {

namespace fs = std::filesystem;
using shared::path_from_utf8;
using shared::utf8_from_path;

std::string resolve_db_path(const std::string& cwd, const std::string& db_path) {
	//replace(/^\.\//, '') は 1 回だけ "./" を落とす。正規化で "." は消えるので結果は変わらないが、
	//  "././x" のような入力でも TS と同じ手順になるよう写しておく
	std::string p = db_path;
	if (p.compare(0, 2, "./") == 0) p.erase(0, 2);

	const fs::path given = path_from_utf8(p);
	//path.resolve と同じく、字面だけで "." と ".." を畳む (シンボリックリンクは辿らない)
	fs::path out = given.is_absolute() ? given.lexically_normal() : (path_from_utf8(cwd) / ".." / given).lexically_normal();
	std::string s = utf8_from_path(out);
	//Node は root 以外の末尾の区切りを残さない ("" や "." を渡すとディレクトリ名で終わる)
	while (s.size() > 1 && (s.back() == '/' || s.back() == '\\') && path_from_utf8(s) != path_from_utf8(s).root_path()) s.pop_back();
	return s;
}

std::string current_directory() {
	return utf8_from_path(fs::current_path());
}

}
