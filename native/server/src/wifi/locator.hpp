// Domain: location-and-presence
#pragma once
//この PC の居場所を、周りの WiFi から決まった間隔で調べる (server/wifi-location.ts の startWifiLocation)。
//  スマホが手元に無い間も、大体の居場所が残るようにするためのもの。netsh を使うので Windows だけ
#include <chrono>
#include <cstddef>
#include <functional>
#include <string>

#include <portus/log.hpp>

#include "config.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"
#include "wifi/geolocation.hpp"
#include "wifi/report.hpp"

namespace memoria::server::wifi {

struct LocatorSettings {
	std::string api_key;					//MEMORIA_GOOGLE_GEOLOCATION_API_KEY。空なら動かさない
	bool is_off = false;					//MEMORIA_WIFI_LOCATION=off
	std::chrono::seconds interval{ 600 };	//MEMORIA_WIFI_INTERVAL_SEC (60 秒から)
	double min_access_points = 2;			//MEMORIA_WIFI_MIN_AP (1 から)。1 つだけでは当てにならない
	std::string device_id = "pc-wifi";		//MEMORIA_WIFI_DEVICE_ID
	std::string user_id = "me";				//MEMORIA_USER_ID
};
//読めない数は既定に戻す
[[nodiscard]] LocatorSettings read_locator_settings(const EnvLookup& env);

struct FoundPosition {
	Position position;
	std::size_t access_points = 0;
	std::string device_id;
	std::string user_id;
};

struct LocatorDeps {
	EnvLookup env;
	RunCommand run;
	runtime::StopFlag stop;
	std::function<void(const FoundPosition&)> report;
	portus::Logger log;
};

class Locator {
public:
	explicit Locator(LocatorDeps deps);

	void start();
	//1 回だけ調べて report へ渡す。調べられなければ理由を投げる
	void locate_once() const;
	//動いているものを待つ。App の停止の印を立ててから呼ぶ
	void stop() { task_.stop(); }

private:
	const LocatorDeps deps_;
	const LocatorSettings settings_;
	runtime::PeriodicTask task_;
};

}
