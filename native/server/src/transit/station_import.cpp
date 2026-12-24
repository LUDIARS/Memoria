// Domain: transit-rides
#include "transit/station_import.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "net/known_service.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::transit {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kBetweenRequests{ 400 };		//無料の相手を叩き続けない
constexpr std::size_t kProgressEvery = 50;

constexpr const char* kPrefectures[] = {
	"北海道", "青森県", "岩手県", "宮城県", "秋田県", "山形県", "福島県",
	"茨城県", "栃木県", "群馬県", "埼玉県", "千葉県", "東京都", "神奈川県",
	"新潟県", "富山県", "石川県", "福井県", "山梨県", "長野県",
	"岐阜県", "静岡県", "愛知県", "三重県",
	"滋賀県", "京都府", "大阪府", "兵庫県", "奈良県", "和歌山県",
	"鳥取県", "島根県", "岡山県", "広島県", "山口県",
	"徳島県", "香川県", "愛媛県", "高知県",
	"福岡県", "佐賀県", "長崎県", "熊本県", "大分県", "宮崎県", "鹿児島県", "沖縄県",
};

class Importer {
public:
	explicit Importer(const StationImportDeps& deps)
		: deps_(deps), base_(net::service_base(deps.env, "MEMORIA_HEARTRAILS_BASE", "https://express.heartrails.com") + "/api/json?method=") {}

	void run() {
		const std::vector<std::string> lines = collect_lines();
		deps_.log.info("[stations] 路線収集: " + std::to_string(lines.size()) + " unique line(s)");
		for (std::size_t i = 0; i < lines.size(); ++i) {
			const Json answer = ask("getStations&line=", lines[i]);
			try {
				imported_ += deps_.database.with([&](db::Database& db) { return save(db, answer.at("station")); });
			} catch (const std::exception& error) {
				fail(lines[i], error);
			}
			if ((i + 1) % kProgressEvery == 0) deps_.log.info("[stations] 進捗: " + std::to_string(i + 1) + "/" + std::to_string(lines.size()) + " line(s), " + std::to_string(imported_) + " 駅まで取込");
			runtime::wait_for(kBetweenRequests, deps_.stop);
		}
		deps_.log.info("[stations] 取込完了: " + std::to_string(imported_) + " 駅 / errors=" + std::to_string(errors_));
	}

private:
	//県をまたぐ路線は、県ごとの一覧に何度も出てくる
	std::vector<std::string> collect_lines() {
		std::vector<std::string> lines;
		for (const char* prefecture : kPrefectures) {
			const Json answer = ask("getLines&prefecture=", prefecture);
			for (const Json& line : answer.at("line").items()) {
				std::string name = js::to_string(line);
				if (std::ranges::find(lines, name) == lines.end()) lines.push_back(std::move(name));
			}
			runtime::wait_for(kBetweenRequests, deps_.stop);
		}
		return lines;
	}

	//response の中身。失敗したら数えて null を返し、次へ進む
	Json ask(const std::string& method, const std::string& subject) {
		try {
			const portus::FetchResponse response = net::call_service({ .url = base_ + method + portus::percent_encode_component(subject), .headers = {}, .body = {} }, deps_.stop);
			if (!response.ok()) throw std::runtime_error("HTTP " + std::to_string(response.status));
			return net::service_json(response).at("response");
		} catch (const std::exception& error) {
			fail(subject, error);
			return {};
		}
	}

	void fail(const std::string& subject, const std::exception& error) {
		++errors_;
		deps_.log.warn("[stations] " + subject + ": " + error.what());
	}

	//1 路線の分。途中で失敗したら、その路線は 1 駅も入れない
	static std::int64_t save(db::Database& db, const Json& stations) {
		std::int64_t added = 0;
		lapilli::sqlite::Transaction tx(db);
		for (const Json& station : stations.items()) {
			const Json& longitude = station.at("x");
			const Json& latitude = station.at("y");
			if (!js::truthy(station.at("name")) || !js::truthy(station.at("line")) || !longitude.is_number() || !latitude.is_number()) continue;
			const bool is_terminal = !js::truthy(station.at("prev")) || !js::truthy(station.at("next"));
			added += db::execute(db, R"sql(
				INSERT OR IGNORE INTO stations
				  (name, line, prefecture, lat, lon, postal, prev_station, next_station, is_terminal)
				VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?))sql",
				{ station.at("name"), station.at("line"), station.at("prefecture"), latitude, longitude, station.at("postal"), station.at("prev"), station.at("next"), is_terminal ? 1 : 0 }).changes;
		}
		tx.commit();
		return added;
	}

	const StationImportDeps& deps_;
	const std::string base_;
	std::int64_t imported_ = 0;
	int errors_ = 0;
};

}

void import_stations_if_empty(const StationImportDeps& deps) {
	const bool has_stations = deps.database.with([](db::Database& db) {
		return db.prepare("SELECT 1 FROM stations LIMIT 1").first([](const auto&) { return true; }).value_or(false);
	});
	if (has_stations) return;
	deps.log.info("[stations] HeartRails Express から駅の一覧を取り込みます (数分かかります)");
	Importer(deps).run();
}

}
