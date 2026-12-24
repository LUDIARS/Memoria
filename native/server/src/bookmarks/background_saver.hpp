// Domain: memo-and-diary
#pragma once
//返事を待たせずに、裏で URL を保存する
#include <string>

#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "bookmarks/bulk_save.hpp"

namespace memoria::server::bookmarks {

class BackgroundSaver {
public:
	BackgroundSaver(BulkSaveDeps deps, portus::Logger log);

	//待ちが溜まりすぎていれば、記録だけ残して捨てる
	void save(const std::string& url);

private:
	void save_now(const std::string& url);

	BulkSaveDeps deps_;
	portus::Logger log_;
	portus::ThreadPool workers_;		//最後に置く (破棄のときに、動いている仕事が終わるのを待つ)
};

}
