// Domain: ai-hub
#pragma once
//Concordia に頼んだ委託を、終わるまで追う。頼むこと、見守ること、取り下げることを、1 本の糸で順に進める
//  行 (agent_runs) に残した文と委託の番号だけで続けられるので、本体が止まっても、次の起動で続きから追う
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "activity/events.hpp"
#include "agents/delegation.hpp"
#include "agents/run_log.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::agents {

struct DelegationDeps {
	db::SharedDatabase& database;
	std::filesystem::path data_dir;
	std::function<void(db::Database&, const activity::NewEvent&)> record;
	std::unique_ptr<DelegationApi> api;
	portus::Logger log;
	std::chrono::milliseconds first_retry = std::chrono::seconds(1);		//続けて届かなければ、倍にしながら longest_retry まで
	std::chrono::milliseconds longest_retry = std::chrono::minutes(1);
};

//Thread-safety: thread-safe。stop は、委託の知らせの中から呼ばない
class Delegations {
public:
	explicit Delegations(DelegationDeps deps);
	~Delegations();
	Delegations(const Delegations&) = delete;
	Delegations& operator=(const Delegations&) = delete;

	//行を足して、頼み始める。相手の答えは待たない。頼めない形なら std::runtime_error (文は利用者に見せる)
	[[nodiscard]] portus::Json start(const portus::Json& task, const portus::Json& project);
	//前の本体が追っていたものを、続きから追う。追い始めた数を返す。起動のときに 1 度だけ呼ぶ
	std::size_t resume();
	//取り下げを頼む。結果は行に出る。追っていないものなら false
	[[nodiscard]] bool cancel(std::int64_t run_id);
	[[nodiscard]] bool is_following(std::int64_t run_id);
	//追うのをやめる。委託は続く
	void stop();

private:
	using Clock = std::chrono::steady_clock;

	struct Followed {
		Submission submission;
		std::string log_name;
		std::string delegation_id = {};			//空なら、まだ受け付けられていない
		std::optional<Delegation> seen = {};		//行に書いた最後の姿
		bool may_have_arrived = false;		//頼みが、相手に届いたかもしれない
		bool is_withdrawing = false;
		bool is_watched = false;
		std::uint64_t watch = 0;
		std::uint64_t turn = 0;				//見守りの回。前の回から遅れて来た知らせを捨てる
		Clock::time_point due = Clock::time_point::min();
		std::chrono::milliseconds retry{ 0 };
	};
	using Task = std::function<void()>;

	void run();
	void post(Task task);
	void follow(std::int64_t run_id, Followed followed);

	//ここから下は、追う糸だけが呼ぶ
	void advance(std::int64_t run_id);
	void submit(std::int64_t run_id, Followed& followed);
	void withdraw(std::int64_t run_id, Followed& followed);
	void watch(std::int64_t run_id, Followed& followed);
	void on_watch_ended(std::int64_t run_id, std::uint64_t turn, const std::optional<DelegationRefusal>& refusal);
	void retry_later(Followed& followed) const;
	//委託の今の姿を行に書く。終わっていれば追うのをやめる
	void accept(std::int64_t run_id, const Delegation& delegation);
	void settle(std::int64_t run_id, std::string_view status, const std::string& summary);
	void tell(std::int64_t run_id, const Followed& followed, const std::string& text);
	void write_log(const Followed& followed, const std::string& text) const;
	void note(const std::string& kind, const std::string& content, std::int64_t run_id);
	[[nodiscard]] Followed* find(std::int64_t run_id);

	const DelegationDeps deps_;
	std::mutex mutex_;
	std::condition_variable has_work_;
	std::deque<Task> tasks_;
	std::map<std::int64_t, Followed> followed_;		//足し引きは mutex_ の中。中身は追う糸だけが触る
	bool is_stopping_ = false;
	std::thread thread_;
};

}
