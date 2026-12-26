// Domain: service-runtime
//チェーンの記録は一つの本体だけが持つ: 後から来た本体は待ち、空かなければ何も触らずに終わる。落ちた本体は邪魔をしない
#include <chrono>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "chains/record_store.hpp"
#include "runtime/temp_dir.hpp"
#include "server_program.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace std::chrono_literals;

namespace {

constexpr std::chrono::seconds kLongEnough{ 60 };		//遅い検査機でも、起動が終わるまで待てる長さ

portus::ChainRecord sample_record() {
	portus::ChainRecord record;
	record.key = { .service = "user", .chain = "0193a1b2-0000-7000-8000-000000000001", .call = "1" };
	record.subject = "user";
	record.operation = 0x1000;
	record.contract_version = portus::kChainContractVersion;
	record.digest = portus::chain_request_digest(record.operation, record.contract_version, portus::Json::object());
	record.deadline_ms = 1;
	record.envelope.chain = record.key.chain;
	record.envelope.call = record.key.call;
	record.envelope.seq = 1;
	portus::ChainUnit root;
	root.unit = "1";
	root.name = "report";
	root.seq = 1;
	record.envelope.trace.push_back(root);
	return record;
}

bool can_own(const std::filesystem::path& data_dir) {
	try {
		const chains::RecordStore store(data_dir, 0ms);
		return true;
	} catch (const std::runtime_error&) {
		return false;
	}
}

}

TEST(chain_owner_alone, "チェーンの記録: 開いている間は、ほかから開けない。閉じれば、書いたものごと次が開ける") {
	const runtime::TempDir dir("memoria-owner");
	{
		chains::RecordStore first(dir.path());
		CHECK(!can_own(dir.path()));
		first.save(sample_record());
		CHECK(!can_own(dir.path()));
	}
	chains::RecordStore next(dir.path(), 0ms);
	CHECK_EQ(next.load_all().size(), 1U);
	CHECK(!can_own(dir.path()));
}

TEST(chain_owner_waits, "チェーンの記録: 前の本体が終わるのを待って開く") {
	const runtime::TempDir dir("memoria-owner");
	std::optional<chains::RecordStore> first(std::in_place, dir.path());
	std::thread ending([&] {
		std::this_thread::sleep_for(300ms);
		first.reset();
	});
	bool is_opened = false;
	try {
		const chains::RecordStore next(dir.path(), kLongEnough);
		is_opened = true;
	} catch (const std::runtime_error&) {
		is_opened = false;
	}
	ending.join();
	CHECK(is_opened);
}

TEST(chain_owner_second_server, "チェーンの記録: 後から起こした本体は、データの置き場を触らずに終わる") {
	const runtime::TempDir dir("memoria-owner");
	chains::RecordStore first(dir.path());
	const auto give_up = std::chrono::steady_clock::now() + kLongEnough;
	testing_support::ServerProgram second(dir.path());
	const std::optional<int> code = second.run([&] { return std::chrono::steady_clock::now() > give_up; });
	CHECK(code == 1);
	CHECK(second.output.contains("another Memoria is running with the same data folder"));
	CHECK(!std::filesystem::exists(dir.path() / "memoria.db"));
	first.save(sample_record());
	CHECK_EQ(first.load_all().size(), 1U);
}

TEST(chain_owner_killed_server, "チェーンの記録: 本体が落ちれば、すぐ次が開ける") {
	const runtime::TempDir dir("memoria-owner");
	testing_support::ServerProgram killed(dir.path());
	const auto give_up = std::chrono::steady_clock::now() + kLongEnough;
	bool was_owned = false;
	const std::optional<int> code = killed.run([&] {
		was_owned = std::filesystem::exists(dir.path() / "memoria.db") && !can_own(dir.path());		//DB は、記録の持ち主になってから作る
		return was_owned || std::chrono::steady_clock::now() > give_up;
	});
	CHECK(was_owned && !code);
	bool is_opened = false;
	try {
		const chains::RecordStore next(dir.path(), 2s);
		is_opened = true;
	} catch (const std::runtime_error&) {
		is_opened = false;
	}
	CHECK(is_opened);
}
