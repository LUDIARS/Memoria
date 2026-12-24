// Domain: network-monitor
#pragma once
//番地から名前を引く (DNS の逆引き)。答えの遅い番地があっても画面を待たせないよう、決めた長さだけ待つ
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace memoria::server::packet_monitor {

//名前。無ければ空
using ReverseLookup = std::function<std::string(const std::string& address)>;

//OS に聞く。答えが返るまで待つ (途中では止められない)
[[nodiscard]] std::string system_reverse_lookup(const std::string& address);

class ReverseNames {
public:
	explicit ReverseNames(ReverseLookup lookup);

	//番地 → 名前 (引けなければ空)。答えは、時間切れも含めて本体が終わるまで覚えておく。ignore_known なら覚えているものも引き直す
	[[nodiscard]] std::unordered_map<std::string, std::string> names_of(const std::vector<std::string>& addresses, std::chrono::milliseconds patience, bool ignore_known = false);

private:
	struct State;
	//OS への問い合わせは止められないので、時間切れのあとも裏で続く。そのときに触ってよいものだけを、一緒に持たせる
	const std::shared_ptr<State> state_;
};

}
