// Domain: service-runtime
#pragma once
//チェーンで始める操作の宣言 (spec/interface/ の各領域に書いた値)
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include <portus/chain_host.hpp>
#include <portus/http.hpp>

#include "chains/work.hpp"

namespace memoria::server::chains {

struct Operation {
	std::uint16_t number = 0;				//本体の中だけの番号。表は spec/interface/common.md。変えると、残した記録が読めなくなる
	std::string root;						//根の単位の名前
	std::int64_t timeout_ms = 0;
	std::string lane;						//同時に進める数を数える組。相乗りの相手も、この中から探す
	std::size_t max_running = 1;			//組の中で、待っているものも合わせて受ける数 (今の口と時計からの分も数える)
	bool is_same_machine_only = false;		//この端末からだけ始められる口。結果も、この端末からだけ読める
	bool is_durable = false;				//副作用がある。再起動の後に、もう一度は動かさない
	bool is_status_only = false;			//結果に残してはいけない値がある
	bool is_read_only = false;				//何も書かない
	std::int64_t wait_ms = portus::kChainDefaultWaitMs;

	[[nodiscard]] portus::ChainOperation declared() const;
};

//検査が済んだ頼み
struct Order {
	std::string target;							//同じ組と対象の仕事が動いていれば、そこへ相乗りする。空なら相乗りしない
	std::function<void(const WorkPtr&)> launch;	//新しい仕事を列に積む。相乗りのときは呼ばない。要求の糸で呼ばれるので、待たない
};

//params は本文の項目と path の値。断るときは Refusal を投げる
using Prepare = std::function<Order(const portus::RequestContext&, const portus::Json& params)>;

}
