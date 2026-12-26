// Domain: service-link
#pragma once
//Memoria が呼ばれるときの番号と断り方、1 度だけ答える操作の組み立て (spec/interface/service-link.md「呼ばれる操作」)
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <celeritas/operation.hpp>
#include <portus/json.hpp>
#include <portus/log.hpp>

namespace memoria::server::service_link {

inline constexpr std::uint16_t kContractVersion = 1;

enum class OperationNumber : std::uint16_t {
	diary_section_read = 0x0e01,
	diary_section_put = 0x0e02,
	note_import_text = 0x0e03,
	ai_article_import = 0x0e04,
	notification_send = 0x0e05,
};

enum class ErrorCode : std::uint16_t {
	version_unsupported = 0x0e01,
	unauthenticated = 0x0e02,
	forbidden = 0x0e03,
	invalid_argument = 0x0e04,
	busy = 0x0e05,
	unavailable = 0x0e06,
	not_found = 0x0e07,
	tabula_unavailable = 0x0e08,
};

//要求を断る。文には、日記や記事の中身を入れない
class Refused : public std::runtime_error {
public:
	Refused(ErrorCode code, bool is_retryable, const std::string& message) : std::runtime_error(message), code_(code), is_retryable_(is_retryable) {}

	[[nodiscard]] ErrorCode code() const { return code_; }
	[[nodiscard]] bool is_retryable() const { return is_retryable_; }

private:
	ErrorCode code_;
	bool is_retryable_;
};

//相手のサービスに、その権限 (Cernere の登録の「資源:動作」) があるか
using HasScope = std::function<bool(const std::string& service, std::string_view scope)>;

struct SingleCall {
	OperationNumber number;
	std::string scope;					//要る権限。無い相手は FORBIDDEN
	std::vector<std::string> fields;	//params の必須の項目。どれも文字列
	std::vector<std::string> optional_fields = {};	//省いてもよい文字列の項目。どちらにも無い key があれば断る
	std::size_t at_once;				//同時に進める数。超えたら BUSY
	//service は呼んだサービス。働き手の糸から同時に呼ばれる。Refused のほかの例外は UNAVAILABLE になり、文は記録にだけ残す
	std::function<portus::Json(const portus::Json& params, const std::string& service)> answer;
};

[[nodiscard]] celeritas::Operation single_call(SingleCall call, HasScope has_scope, portus::Logger log);

}
