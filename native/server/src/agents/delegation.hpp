// Domain: ai-hub
#pragma once
//Concordia への委託の契約 (0x0c)。持ち主が Concordia の画面で承認するまで AI は動かず、任せる相手もそこで選ばれる
//  運ぶ部品 (concordia_delegation.hpp) と、委託を追う側 (delegations.hpp) が、ここの形だけを通して話す
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::agents {

inline constexpr std::uint16_t kSubmitDelegation = 0x0c01;
inline constexpr std::uint16_t kWatchDelegation = 0x0c02;
inline constexpr std::uint16_t kWithdrawDelegation = 0x0c04;
inline constexpr std::uint16_t kDelegationContract = 1;

inline constexpr std::uint16_t kConcordiaUnauthenticated = 0x0c02;
inline constexpr std::uint16_t kConcordiaForbidden = 0x0c03;
inline constexpr std::uint16_t kProjectUnregistered = 0x0c07;
inline constexpr std::uint16_t kDelegationConflict = 0x0c08;
inline constexpr std::uint16_t kDelegationNotFound = 0x0c09;

//頼む中身。同じ request_key で送り直すときは、一字も変えない
struct Submission {
	std::string request_key;
	std::string project;		//Concordia に登録した名前
	std::string title;
	std::string body;
	std::string reference;
};
[[nodiscard]] portus::Json to_json(const Submission& submission);

//任せる文。題とプロジェクトの名前は、行に残した文だけから頼みを組み直せるように、頭の 2 行に置く。
//Concordia が受ける長さを超えていれば std::runtime_error (文は利用者に見せる)
[[nodiscard]] std::string delegation_body(const portus::Json& task, const portus::Json& project);
//agent_runs の行から頼みを組む。行が同じなら、いつ組んでも同じものになる
[[nodiscard]] Submission submission_of(const portus::Json& run);

//委託の今の姿
struct Delegation {
	std::string id;
	std::string state;
	std::string reason = {};
	std::string summary = {};
	std::string result_url = {};
	bool operator==(const Delegation&) const = default;
};
//応答の delegation を読む。形が合わなければ nullopt
[[nodiscard]] std::optional<Delegation> read_delegation(const portus::Json& json);

//委託の状態を、任せた作業の行ではどう見せるか
struct OutlookView {
	std::string_view status;	//agent_runs.status
	std::string_view text;		//summary の頭
	bool is_over = false;
};
//知らない状態は、まだ終わっていないと読む
[[nodiscard]] OutlookView outlook_of(std::string_view state);

//相手に断られたとき
struct DelegationRefusal {
	std::uint16_t code = 0;
	bool is_retryable = false;
	std::string message;
};

struct DelegationAnswer {
	std::optional<Delegation> delegation = {};
	bool is_withdrawn = false;					//取り下げへの答え
	std::optional<DelegationRefusal> refusal = {};
	std::string failure = {};						//上のどちらも無いとき。答えが届かなかった
	bool may_have_arrived = true;				//偽なら、相手には確かに届いていない
};

struct DelegationWatcher {
	std::function<void(const Delegation&)> changed;
	//見守りが終わった。委託が終わったとは限らない (期限、相手の再起動)。断られたのなら理由が入る
	std::function<void(const std::optional<DelegationRefusal>&)> ended;
};

//Thread-safety: 実装は thread-safe。submit と withdraw は答えを待つ。watcher はどの糸からも呼ばれるので、中で待たない
class DelegationApi {
public:
	DelegationApi() = default;
	virtual ~DelegationApi() = default;
	DelegationApi(const DelegationApi&) = delete;
	DelegationApi& operator=(const DelegationApi&) = delete;

	[[nodiscard]] virtual DelegationAnswer submit(const Submission& submission) = 0;
	[[nodiscard]] virtual DelegationAnswer withdraw(const std::string& id) = 0;
	[[nodiscard]] virtual std::uint64_t watch(const std::string& id, DelegationWatcher watcher) = 0;
	virtual void forget(std::uint64_t watch) = 0;
	//見守りをすべてやめ、待っている要求も戻す
	virtual void stop() = 0;
};

}
