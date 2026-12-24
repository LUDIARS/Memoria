// Domain: memo-and-diary
#pragma once
//要約が済んだことを、まとめて知らせる (server/lib/queues.ts の makeBookmarkPusher)。続けて保存したときに、1 件ずつ鳴らさない
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

#include <portus/log.hpp>

#include "push/notice.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::bookmarks {

//Thread-safety: thread-safe。notify は鍵の外で呼ぶ
class SummaryNotices {
public:
	static constexpr std::size_t kBatchSize = 5;

	//5 件溜まるか、最初の 1 件から patience が過ぎたら知らせる
	SummaryNotices(push::Notify notify, portus::Logger log, std::chrono::milliseconds patience = std::chrono::minutes(5));

	void add(const std::string& title);
	//知らせていない分は捨てる
	void stop() { timer_.stop(); }

private:
	void flush();

	const push::Notify notify_;
	const std::chrono::milliseconds patience_;
	std::mutex mutex_;
	std::vector<std::string> titles_;
	runtime::PeriodicTask timer_;		//上のものを使うので最後に置く
};

}
