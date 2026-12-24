// Domain: service-runtime
#pragma once
//終わるときに、待っている仕事 (LLM・子プロセス・通信) を打ち切るための印
#include <atomic>
#include <memory>

namespace memoria::server::runtime {

//App が 1 つ持ち、true にすると、これを見ている待ちがすべて Stopped で戻る。
//portus::FetchRequest::cancel にそのまま渡せる
using StopFlag = std::shared_ptr<const std::atomic<bool>>;

//打ち切られたことを表す例外。わざと std::exception を継がない:
//仕事の catch (const std::exception&) が失敗として DB に書くと、次の起動で入れ直されなくなるため (Node 版は書かずに終わる)
struct Stopped {};

[[nodiscard]] inline bool is_stopped(const StopFlag& flag) {
	return flag && flag->load();
}

}
