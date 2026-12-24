// Domain: network-monitor
#pragma once
//利用者が「見た上で問題ない」と印を付けた宛先。<data>/packet-monitor-registered.json に残す
#include <cstddef>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

namespace memoria::server::packet_monitor {

//Thread-safety: thread-safe
class RegisteredEndpoints {
public:
	RegisteredEndpoints(const std::filesystem::path& data_dir, portus::Logger log);

	//名前の順
	[[nodiscard]] portus::Json list() const;
	[[nodiscard]] bool contains(const std::string& key) const;
	//足した 1 件を返す。同じ名前があれば置き換える
	portus::Json add(const std::string& key, const std::string& note);
	//あったか
	bool remove(const std::string& key);

private:
	struct NameOrder {
		bool operator()(const std::string& left, const std::string& right) const;
	};

	[[nodiscard]] portus::Json list_all() const;		//鍵を持って呼ぶ
	void save() const;									//同上

	const std::filesystem::path path_;
	const portus::Logger log_;
	mutable std::mutex mutex_;
	std::map<std::string, portus::Json, NameOrder> entries_;		//ファイルに書かれた項目は、知らないものも残す
};

}
