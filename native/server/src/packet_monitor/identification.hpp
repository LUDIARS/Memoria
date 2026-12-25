// Domain: network-monitor
#pragma once
//宛先とプロセスが何なのかを、LLM に推し量らせる: 依頼文と、返事の読み方
#include <string>

#include <portus/json.hpp>

namespace memoria::server::packet_monitor {

//body は画面から届いた観測の情報。target は前後の空白を除いた宛先
[[nodiscard]] std::string endpoint_prompt(const std::string& target, const portus::Json& body);
//返事の中に、読める JSON のオブジェクトがあるか
[[nodiscard]] bool has_answer(const std::string& reply);
//{ name, confidence, reasoning, raw }。読めなければ name は "Unknown"
[[nodiscard]] portus::Json read_endpoint_reply(const std::string& reply);

[[nodiscard]] std::string process_prompt(const std::string& process, const portus::Json& body);
//{ vendor, product, category, description, expected_behavior, confidence, raw }
[[nodiscard]] portus::Json read_process_reply(const std::string& reply);

}
