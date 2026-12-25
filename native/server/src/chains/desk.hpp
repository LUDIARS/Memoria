// Domain: service-runtime
#pragma once
//台帳の中身。受け付けたチェーン、動いている仕事、答えの届け先を結び付ける (糸と時計は ledger.hpp)
//  状態の決まり (識別・push・保持・保存の順) は portus::ChainHost が持つ
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/chain_host.hpp>
#include <portus/chain_json.hpp>
#include <portus/log.hpp>

#include "chains/connections.hpp"
#include "chains/operation.hpp"
#include "chains/record_store.hpp"
#include "chains/view.hpp"
#include "chains/work.hpp"

namespace memoria::server::chains {

//仕事の見分け。相乗りの相手は、同じ lane と target の中でいちばん新しいもの
struct WorkName {
	std::string lane;
	std::string target;
};

//この端末からの画面は、この端末だけの口で始めたチェーンも読める
[[nodiscard]] std::string_view subject_of(bool is_same_machine);

//検査が済んだ、チェーンを始める要求
struct StartRequest {
	const Operation* operation = nullptr;
	portus::ChainContext context;
	std::string digest;
	std::string target;
};

//Thread-safety: not thread-safe。台帳の糸だけが使う。時刻は UNIX エポックのミリ秒
class Desk {
public:
	Desk(RecordStore& store, portus::Logger log);

	//残した記録を戻す。操作の宣言は番号で引く。受付を始める前に呼ぶ
	void restore(const std::map<std::uint16_t, Operation>& operations, std::int64_t now_ms);

	//is_shared: チェーンのほかにも頼んだ人 (今の口や時計) がいて、見る人がいなくなっても続ける
	void add_work(std::uint64_t id, WorkName name, std::shared_ptr<WorkSignals> signals, bool is_shared);
	void report(std::uint64_t work, WorkEvent event, std::int64_t now_ms);
	//終わりを知らせないまま捨てられた
	void drop_work(std::uint64_t work, std::int64_t now_ms);

	void set_record(std::uint64_t work, std::string record);

	//今動いている仕事を見るチェーン。target は仕事の対象か、結果を書く行の番号。空なら、同じ組のいちばん新しいもの。
	//誰かが見ているものがあればそれを、無ければ operation の形で新しく作って返す。動いていなければ nullopt で、仕事は始めない
	[[nodiscard]] std::optional<portus::ChainKey> watch(const Operation& operation, const std::string& target, std::int64_t now_ms);

	//新しい仕事が要れば open を呼んで結び付ける (open は仕事の番号と印を返す)。断るときも答えは answer へ返す
	using OpenWork = std::function<std::pair<std::uint64_t, std::shared_ptr<WorkSignals>>()>;
	void start(const StartRequest& request, HttpAnswer answer, const OpenWork& open, std::int64_t now_ms);
	void read(const std::string& subject, const portus::ReadChainRequest& request, HttpAnswer answer, std::int64_t now_ms);
	void cancel(const std::string& subject, const portus::CancelChainRequest& request, HttpAnswer answer, std::int64_t now_ms);

	void add_screen(std::uint64_t id, Screen screen) { connections_.add_screen(id, std::move(screen)); }
	void remove_screen(std::uint64_t id);
	void receive(std::uint64_t screen, const std::string& text, std::int64_t now_ms);

	void tick(std::int64_t now_ms);
	[[nodiscard]] std::optional<std::int64_t> next_due() const;
	//待っている要求と画面を全部手放す
	void close() { connections_.clear(); }

private:
	struct RunningWork {
		WorkName name;
		std::shared_ptr<WorkSignals> signals;
		std::string record = {};
		bool is_shared = false;
		bool is_stopping = false;
		std::vector<WorkEvent> events = {};		//あとから見る人へ写し直す
		std::vector<View> views = {};
	};

	[[nodiscard]] RunningWork* joinable(const WorkName& name);
	[[nodiscard]] std::size_t count_running(const std::string& lane) const;
	void show_from_start(RunningWork& work, View view, std::int64_t now_ms);
	void apply_to_views(RunningWork& work, const WorkEvent& event, std::int64_t now_ms, portus::ChainHostOutput& out);
	//見る人のいなくなった仕事を止める。取り消したチェーンだけを閉じる
	void review_works(std::int64_t now_ms, portus::ChainHostOutput& out);
	void review(RunningWork& work, std::int64_t now_ms, portus::ChainHostOutput& out);
	portus::ChainHost::CancelResult cancel_saved(const std::string& subject, const portus::CancelChainRequest& request, std::int64_t now_ms);

	//送る・保存する・消す。どの変化の後にも呼ぶ
	void settle(portus::ChainHostOutput out, std::int64_t now_ms);
	void carry_out(const portus::ChainHostOutput& out);
	void save(const portus::ChainKey& key, std::int64_t now_ms, portus::ChainHostOutput& out);

	RecordStore& store_;
	const portus::Logger log_;
	portus::ChainHost host_;
	Connections connections_;
	std::map<std::uint64_t, RunningWork> works_;	//番号の順 = 頼まれた順
	std::set<portus::ChainKey> unsaved_;			//書けなかった。時間を置いて書き直す
	std::int64_t save_again_ms_ = 0;
};

}
