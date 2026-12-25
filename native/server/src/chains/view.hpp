// Domain: service-runtime
#pragma once
//仕事 1 つを、見ているチェーン 1 つの木へ写す。仕事の中の番号と、チェーンの単位の番号の対応を持つ
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <portus/chain_host.hpp>
#include <portus/chain_tree.hpp>

#include "chains/work.hpp"

namespace memoria::server::chains {

//Thread-safety: not thread-safe。台帳の糸だけが使う
class View {
public:
	View(portus::ChainKey key, std::string root) : key_(std::move(key)), units_{ std::move(root) } {}

	[[nodiscard]] const portus::ChainKey& key() const { return key_; }

	//木がもう受け付けない変化 (取り消しの後の追加など) は捨てる
	void apply(portus::ChainTree& tree, const WorkEvent& event, std::int64_t now_ms);

private:
	void add(portus::ChainTree& tree, const WorkEvent& event, std::int64_t now_ms);
	void finish(portus::ChainTree& tree, const WorkEvent& event, std::int64_t now_ms);

	portus::ChainKey key_;
	std::vector<std::string> units_;	//仕事の中の番号の順。木に入らなかったものは空
};

//見るのをやめるチェーンの、動いている単位を全部閉じる。仕事は、ほかの人のために続く
void close_running_units(portus::ChainTree& tree, std::int64_t now_ms);

}
