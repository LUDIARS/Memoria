// Domain: persistence
#pragma once
//1 本の接続を、鍵を掛けて皆で使う。Node 版の本体は 1 つのスレッドで DB を触っていたので、それと同じ「一度に 1 人」にする
//  鍵を持ったまま、通信や LLM の返事を待たない (ほかの要求がすべて止まる)
#include <concepts>
#include <mutex>
#include <utility>

#include "db/schema/schema.hpp"

namespace memoria::server::db {

//Thread-safety: thread-safe。再入はできない (fn の中から with を呼ばない)
class SharedDatabase {
public:
	explicit SharedDatabase(Database database) : database_(std::move(database)) {}
	SharedDatabase(const SharedDatabase&) = delete;
	SharedDatabase& operator=(const SharedDatabase&) = delete;

	//fn(Database&) を鍵の中で呼ぶ。fn から Database や Statement を持ち出さない。入れ子に呼ばない (止まる)
	template <std::invocable<Database&> F>
	decltype(auto) with(F&& fn) {
		const std::lock_guard lock(mutex_);
		return std::forward<F>(fn)(database_);
	}

private:
	std::mutex mutex_;
	Database database_;
};

}
