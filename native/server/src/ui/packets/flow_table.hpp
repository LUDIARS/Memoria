// Domain: web-frontend
#pragma once
//通信の記録: 相手の番地とポートの表
#include <cstddef>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::packet_screen {

//offset 番目から少しずつ出す。続きの番地は next に入れる (offset は付け足す)
struct FlowTable {
	std::string_view id;		//<tbody> の id。続きはここへ足される
	const portus::Json& flows;
	std::string address;
	std::size_t offset = 0;
	std::size_t page_size = 30;
	bool names_processes = false;		//宛先の表では、つないでいたプロセスの名前も出す
};
[[nodiscard]] Html flow_table(const FlowTable& table);

}
