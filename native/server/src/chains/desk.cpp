// Domain: service-runtime
#include "chains/desk.hpp"

#include <algorithm>
#include <exception>

#include <portus/id.hpp>

namespace memoria::server::chains {

using portus::ChainDestination;
using portus::ChainError;
using portus::ChainHostOutput;
using portus::ChainKey;
using portus::ChainPeer;
using portus::ChainTree;

namespace {

constexpr const char* kBrowser = "browser";
constexpr std::size_t kMaxHttpWaits = 8;			//これより多くの要求が答えを待っていたら、次は待たせずに途中の姿で答える (糸を空けておく)
constexpr std::int64_t kSaveAgainMs = 1000;
constexpr int kPolicyViolation = 1008;

portus::ChainHostOptions host_options() {
	portus::ChainHostOptions options;
	options.max_body_bytes = portus::kChainJsonMaxEnvelopeBytes;
	return options;
}

ChainDestination http_destination(std::uint64_t connection) {
	return { .connection = connection, .request_id = 1, .encoding = portus::ChainEncoding::json, .answer_only = true };
}

ChainPeer browser_as(const std::string& subject) {
	return { .service = kBrowser, .subject = subject };
}

}

std::string_view subject_of(bool is_same_machine) {
	return is_same_machine ? "same-machine" : "";
}

Desk::Desk(RecordStore& store, portus::Logger log) : store_(store), log_(std::move(log)), host_(host_options()) {}

void Desk::restore(const std::map<std::uint16_t, Operation>& operations, std::int64_t now_ms) {
	ChainHostOutput out;
	for (const portus::ChainRecord& record : store_.load_all()) {
		const auto operation = operations.find(record.operation);
		//もう無い操作の記録は、読む人もいない
		if (operation == operations.end() || !host_.restore(record, operation->second.declared(), now_ms, out)) out.forget.push_back(record.key);
	}
	settle(std::move(out), now_ms);
}

//---- 仕事

void Desk::add_work(std::uint64_t id, WorkName name, std::shared_ptr<WorkSignals> signals, bool is_shared) {
	works_.emplace(id, RunningWork{ .name = std::move(name), .signals = std::move(signals), .is_shared = is_shared });
}

void Desk::report(std::uint64_t work, WorkEvent event, std::int64_t now_ms) {
	const auto found = works_.find(work);
	if (found == works_.end()) return;
	ChainHostOutput out;
	apply_to_views(found->second, event, now_ms, out);
	const bool is_ended = event.node == 0 && event.kind != WorkEvent::Kind::started && event.kind != WorkEvent::Kind::result;
	if (is_ended) works_.erase(found);
	else found->second.events.push_back(std::move(event));
	settle(std::move(out), now_ms);
}

void Desk::drop_work(std::uint64_t work, std::int64_t now_ms) {
	WorkEvent event{ .kind = WorkEvent::Kind::failed, .problem = { "interrupted", true, std::nullopt }, .effect = portus::UnitEffect::unknown };
	report(work, std::move(event), now_ms);
}

void Desk::set_record(std::uint64_t work, std::string record) {
	if (const auto found = works_.find(work); found != works_.end()) found->second.record = std::move(record);
}

Desk::RunningWork* Desk::joinable(const WorkName& name) {
	if (name.target.empty()) return nullptr;
	const auto found = std::find_if(works_.rbegin(), works_.rend(), [&](const auto& item) {
		const RunningWork& work = item.second;
		return !work.is_stopping && work.name.lane == name.lane && work.name.target == name.target;
	});
	return found == works_.rend() ? nullptr : &found->second;
}

std::size_t Desk::count_running(const std::string& lane) const {
	return static_cast<std::size_t>(std::ranges::count_if(works_, [&](const auto& item) { return item.second.name.lane == lane; }));
}

void Desk::show_from_start(RunningWork& work, View view, std::int64_t now_ms) {
	if (ChainTree* tree = host_.tree(view.key())) {
		for (const WorkEvent& event : work.events) view.apply(*tree, event, now_ms);
	}
	work.views.push_back(std::move(view));
}

void Desk::apply_to_views(RunningWork& work, const WorkEvent& event, std::int64_t now_ms, ChainHostOutput& out) {
	for (View& view : work.views) {
		ChainTree* tree = host_.tree(view.key());
		if (!tree) continue;
		view.apply(*tree, event, now_ms);
		host_.flush(view.key(), now_ms, out);
	}
}

void Desk::review_works(std::int64_t now_ms, ChainHostOutput& out) {
	for (auto& [id, work] : works_) review(work, now_ms, out);
}

void Desk::review(RunningWork& work, std::int64_t now_ms, ChainHostOutput& out) {
	const auto is_over = [&](const View& view) {
		const ChainTree* tree = host_.tree(view.key());
		return !tree || tree->finished();
	};
	const bool had_views = !work.views.empty();
	std::erase_if(work.views, is_over);
	for (std::size_t i = 0; i < work.views.size() && !work.is_stopping;) {
		const ChainKey key = work.views[i].key();
		ChainTree& tree = *host_.tree(key);
		const bool has_others = work.is_shared || work.views.size() > 1;
		if (!tree.cancel_requested() || !has_others) {
			++i;
			continue;
		}
		close_running_units(tree, now_ms);
		host_.flush(key, now_ms, out);
		work.views.erase(work.views.begin() + static_cast<std::ptrdiff_t>(i));
	}
	const bool is_unwanted = std::ranges::all_of(work.views, [&](const View& view) { return host_.tree(view.key())->cancel_requested(); });
	if (work.is_shared || work.is_stopping || !had_views || !is_unwanted) return;
	work.is_stopping = true;
	work.signals->is_cancelled = true;
	*work.signals->stop = true;
}

//---- 受付

void Desk::start(const StartRequest& request, HttpAnswer answer, const OpenWork& open, std::int64_t now_ms) {
	const Operation& operation = *request.operation;
	const ChainKey key{ kBrowser, request.context.chain, request.context.call };
	portus::ChainContext context = request.context;
	if (connections_.http_count() >= kMaxHttpWaits) context.wait_ms = 1;
	const std::uint64_t connection = connections_.add_http(std::move(answer));

	RunningWork* work = joinable({ operation.lane, request.target });
	//知っているチェーンの送り直しは、混んでいても今の姿で答える
	if (!host_.tree(key) && !work && count_running(operation.lane) >= operation.max_running) {
		connections_.answer(connection, portus::chain_http_refusal(ChainError::busy));
		return;
	}
	ChainHostOutput out;
	const std::string subject(subject_of(operation.is_same_machine_only));
	const portus::ChainAdmission admission = host_.accept(browser_as(subject), operation.declared(), context, request.digest, http_destination(connection), now_ms, out);
	if (admission.kind == portus::ChainAdmission::Kind::refused) {
		connections_.answer(connection, portus::chain_http_refusal(admission.error));
	} else if (admission.kind == portus::ChainAdmission::Kind::started) {
		if (!work) {
			auto [id, signals] = open();
			work = &works_.emplace(id, RunningWork{ .name = { operation.lane, request.target }, .signals = std::move(signals) }).first->second;
		}
		show_from_start(*work, View(key, key.call), now_ms);
		host_.flush(key, now_ms, out);
	}
	settle(std::move(out), now_ms);
}

std::optional<ChainKey> Desk::watch(const Operation& operation, const std::string& target, std::int64_t now_ms) {
	const auto found = std::find_if(works_.rbegin(), works_.rend(), [&](const auto& item) {
		const RunningWork& work = item.second;
		return !work.is_stopping && work.name.lane == operation.lane && (work.name.target == target || work.record == target);
	});
	if (target.empty() || found == works_.rend()) return std::nullopt;
	RunningWork& work = found->second;
	for (const View& view : work.views) {
		const ChainTree* tree = host_.tree(view.key());
		if (tree && !tree->finished() && !tree->cancel_requested()) return view.key();
	}
	const ChainKey key{ kBrowser, portus::uuidv4(), "1" };
	const std::string digest = portus::chain_request_digest(operation.number, portus::kChainContractVersion, portus::Json::object({ { "target", target } }));
	const std::uint64_t nobody = connections_.add_http(HttpAnswer());		//始める要求の答えは、誰も待っていない
	const portus::ChainContext context{ .chain = key.chain, .wait_ms = 1, .deadline_ms = {} };
	ChainHostOutput out;
	const portus::ChainAdmission admission = host_.accept(browser_as(std::string(subject_of(operation.is_same_machine_only))), operation.declared(), context, digest, http_destination(nobody), now_ms, out);
	const bool is_started = admission.kind == portus::ChainAdmission::Kind::started;
	if (is_started) {
		show_from_start(work, View(key, key.call), now_ms);
		host_.flush(key, now_ms, out);
	} else {
		connections_.remove(nobody);
	}
	settle(std::move(out), now_ms);
	return is_started ? std::optional(key) : std::nullopt;
}

void Desk::read(const std::string& subject, const portus::ReadChainRequest& request, HttpAnswer answer, std::int64_t now_ms) {
	const std::uint64_t connection = connections_.add_http(std::move(answer));
	ChainHostOutput out;
	if (const auto error = host_.read(browser_as(subject), request, http_destination(connection), now_ms, out)) {
		connections_.answer(connection, portus::chain_http_refusal(*error));
	}
	settle(std::move(out), now_ms);
}

void Desk::cancel(const std::string& subject, const portus::CancelChainRequest& request, HttpAnswer answer, std::int64_t now_ms) {
	const portus::ChainHost::CancelResult result = cancel_saved(subject, request, now_ms);
	answer.set_value(result.error ? portus::chain_http_refusal(*result.error) : portus::chain_http_cancel_answer(result.reply));
}

portus::ChainHost::CancelResult Desk::cancel_saved(const std::string& subject, const portus::CancelChainRequest& request, std::int64_t now_ms) {
	ChainHostOutput out;
	portus::ChainHost::CancelResult result = host_.cancel(browser_as(subject), request, now_ms, out);
	settle(std::move(out), now_ms);
	//取り消しは残してから答える。書けなければ、同じ取り消しを出し直してもらう
	if (!result.error && unsaved_.contains({ kBrowser, request.chain, request.call })) result.error = ChainError::unavailable;
	return result;
}

//---- 画面

void Desk::remove_screen(std::uint64_t id) {
	connections_.remove(id);
	host_.drop_connection(id);
}

void Desk::receive(std::uint64_t screen_id, const std::string& text, std::int64_t now_ms) {
	Screen* screen = connections_.screen(screen_id);
	if (!screen) return;
	using Message = portus::ChainScreenMessage;
	const Message message = portus::parse_chain_screen_message(text);
	if (message.kind == Message::Kind::other) return;
	if (message.kind == Message::Kind::broken || screen->waiting.contains(message.request_id)) {
		screen->socket->close(kPolicyViolation, "bad chain message");
		remove_screen(screen_id);
		return;
	}
	const auto refuse = [&](const portus::ChainNotice& notice) { screen->socket->send(portus::chain_screen_error(message.request_id, notice)); };
	if (message.kind == Message::Kind::refused) {
		refuse({ portus::to_string(ChainError::invalid_argument), false, message.problem });
	} else if (const auto* reading = std::get_if<portus::ReadChainRequest>(&message.request)) {
		screen->waiting.insert(message.request_id);
		ChainHostOutput out;
		const ChainDestination to{ .connection = screen_id, .request_id = message.request_id, .encoding = portus::ChainEncoding::json };
		if (const auto error = host_.read(browser_as(screen->subject), *reading, to, now_ms, out)) {
			screen->waiting.erase(message.request_id);
			refuse(portus::chain_notice(*error));
		}
		settle(std::move(out), now_ms);
	} else if (const auto* cancelling = std::get_if<portus::CancelChainRequest>(&message.request)) {
		const portus::ChainHost::CancelResult result = cancel_saved(screen->subject, *cancelling, now_ms);
		if (result.error) refuse(portus::chain_notice(*result.error));
		else screen->socket->send(portus::chain_screen_cancel_answer(message.request_id, result.reply));
	}
}

//---- 時計と保存

void Desk::tick(std::int64_t now_ms) {
	ChainHostOutput out;
	host_.poll(now_ms, out);
	if (!unsaved_.empty() && save_again_ms_ <= now_ms) out.save.assign(unsaved_.begin(), unsaved_.end());
	settle(std::move(out), now_ms);
}

std::optional<std::int64_t> Desk::next_due() const {
	const std::optional<std::int64_t> due = host_.next_due();
	if (unsaved_.empty()) return due;
	return std::min(due.value_or(save_again_ms_), save_again_ms_);
}

void Desk::settle(ChainHostOutput out, std::int64_t now_ms) {
	//保存すると送れるものが増え、見る人がいなくなると仕事が止まる。変わらなくなるまで回す
	while (true) {
		carry_out(out);
		ChainHostOutput next;
		for (const ChainKey& key : out.save) save(key, now_ms, next);
		review_works(now_ms, next);
		if (next.frames.empty() && next.released.empty() && next.save.empty() && next.forget.empty() && next.check.empty()) return;
		out = std::move(next);
	}
}

void Desk::carry_out(const ChainHostOutput& out) {
	for (const portus::ChainOutgoing& frame : out.frames) connections_.deliver(frame);
	for (const ChainDestination& destination : out.released) connections_.release(destination);
	//止めるかどうかは review が木の取り消しの印で決めるので、知らせは受け取るだけにする
	for (const ChainKey& key : out.check) {
		if (ChainTree* tree = host_.tree(key)) (void)tree->take_stops();
	}
	for (const ChainKey& key : out.forget) {
		unsaved_.erase(key);
		try {
			store_.forget(key);
		} catch (const std::exception& error) {
			log_.warn(std::string("[chains] cannot forget a record: ") + error.what());
		}
	}
}

void Desk::save(const ChainKey& key, std::int64_t now_ms, ChainHostOutput& out) {
	const std::optional<portus::ChainRecord> record = host_.record(key);
	if (!record) return;
	try {
		store_.save(*record);
	} catch (const std::exception& error) {
		log_.warn(std::string("[chains] cannot save a record: ") + error.what());
		unsaved_.insert(key);
		save_again_ms_ = now_ms + kSaveAgainMs;
		return;
	}
	unsaved_.erase(key);
	host_.saved(key, record->envelope.seq, now_ms, out);
}

}
