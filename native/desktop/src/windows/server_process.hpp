// Domain: plugin-framework
#pragma once
//子として起こした本体 (memoria-server)
#include <chrono>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "handles.hpp"
#include "server_layout.hpp"

namespace memoria::desktop {

class ServerProcess {
public:
	//すぐに起こす。added は、いまの環境に足す変数。失敗は WindowsError
	//  自分が落ちたり、強制終了されたりしても、本体と、本体が起こしたものは残らない (Job Object)
	ServerProcess(const ServerLayout& layout, const std::vector<std::pair<std::string, std::string>>& added);
	//まだ動いていれば、すぐに止める
	~ServerProcess() = default;
	ServerProcess(const ServerProcess&) = delete;
	ServerProcess& operator=(const ServerProcess&) = delete;

	[[nodiscard]] DWORD id() const { return id_; }
	[[nodiscard]] bool is_running() const;
	//終わっていれば、終了コード
	[[nodiscard]] std::optional<DWORD> exit_code() const;
	//終わる合図を送り、patience まで待つ。それでも残っていれば、本体が起こしたものごと止める。自分から終わったら true
	bool stop(std::chrono::milliseconds patience);

private:
	UniqueHandle job_;		//閉じると、中のプロセスが全部止まる
	UniqueHandle process_;
	DWORD id_ = 0;
};

}
