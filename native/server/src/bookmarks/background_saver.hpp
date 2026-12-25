// Domain: memo-and-diary
#pragma once
//返事を待たせずに、裏で URL を保存する
#include <string>

#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "bookmarks/bulk_save.hpp"
#include "push/notice.hpp"

namespace memoria::server::bookmarks {

class BackgroundSaver {
public:
	BackgroundSaver(BulkSaveDeps deps, push::Notify notify, runtime::StopFlag stop, portus::Logger log);

	//すぐ戻る。保存できなければ (待ちが溜まりすぎて捨てたときも)、端末へ知らせる
	void save(const std::string& url);

private:
	void save_now(const std::string& url);
	void report_failure(const std::string& url, const std::string& reason);

	BulkSaveDeps deps_;
	push::Notify notify_;
	runtime::StopFlag stop_;
	portus::Logger log_;
	portus::ThreadPool workers_;		//最後に置く (破棄のときに、動いている仕事が終わるのを待つ)
};

}
