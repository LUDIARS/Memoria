// Domain: web-frontend
#pragma once
//時間のかかる画面の答え。すぐに終わらなければ 202 と番号を返して手を離し、終わりをチェーンで知らせて、答えは後から渡す。
//画面の処理 (Screens の handler) は、待つことを知らずに書いてよい。待てるのは、頼みに kLateHeader を付けた ui.js だけ
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include <portus/http.hpp>

#include "chains/ledger.hpp"

namespace memoria::server::ui {

inline constexpr std::string_view kLateHeader = "x-memoria-late-answer";
inline constexpr const char* kLatePath = "/ui/answers/{id}";

//Thread-safety: thread-safe。ledger の start より前に作り、ledger より先に破棄しない (仕事が使う)
class LateAnswers {
public:
	using Answer = std::function<portus::Reply(portus::RequestContext&)>;

	explicit LateAnswers(chains::Ledger& ledger);

	//1 秒まで待って終わればその答え、終わらなければ 202 の案内
	[[nodiscard]] portus::Reply give(portus::RequestContext& ctx, const Answer& answer);
	//GET kLatePath。まだなら同じ案内、できていれば答え (1 度だけ)
	[[nodiscard]] portus::Reply take(portus::RequestContext& ctx);

private:
	struct Late;

	[[nodiscard]] portus::Reply not_yet(const std::string& id) const;
	void forget_old();		//mutex_ を持って呼ぶ

	chains::Ledger& ledger_;
	std::mutex mutex_;
	std::map<std::string, std::shared_ptr<Late>> waiting_;
};

}
