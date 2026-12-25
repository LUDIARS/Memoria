// Domain: service-runtime
#pragma once
//チェーンを始める前に、口が要求を断るときの例外 (spec/interface/common.md「チェーンの口が拒否するときの code」)
#include <stdexcept>
#include <string>
#include <utility>

namespace memoria::server::chains {

class Refusal : public std::runtime_error {
public:
	Refusal(int status, std::string code, const std::string& message) : std::runtime_error(message), status_(status), code_(std::move(code)) {}

	[[nodiscard]] int status() const { return status_; }
	[[nodiscard]] const std::string& code() const { return code_; }

private:
	int status_;
	std::string code_;
};

[[nodiscard]] inline Refusal invalid_argument(const std::string& message) { return { 400, "MEMORIA_INVALID_ARGUMENT", message }; }
[[nodiscard]] inline Refusal forbidden(const std::string& message) { return { 403, "MEMORIA_FORBIDDEN", message }; }
[[nodiscard]] inline Refusal not_found(const std::string& message) { return { 404, "MEMORIA_NOT_FOUND", message }; }
[[nodiscard]] inline Refusal conflict(const std::string& message) { return { 409, "MEMORIA_CONFLICT", message }; }
[[nodiscard]] inline Refusal not_configured(const std::string& message) { return { 409, "MEMORIA_NOT_CONFIGURED", message }; }

}
