// Domain: discord-integration
#include "discord/own_api.hpp"

#include <string_view>

#include <portus/crypto.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "net/public_fetch.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 5 * 60 * 1000;		//しおりは、相手のページを取り終わるまで戻らない
constexpr std::size_t kMaxPhotoBytes = 12 * 1024 * 1024 + 1;		//食事の口の上限。1 バイト超えれば、向こうが理由を返す
constexpr std::size_t kBoundaryBytes = 16;

std::string refused(const char* what, int status) {
	return std::string(what) + " (" + std::to_string(status) + ")";
}

//multipart の見出しの " で囲んだ名前
std::string quoted_name(std::string_view name) {
	std::string out;
	for (const char character : name) {
		if (character == '"') out += "%22";
		else if (character == '\r') out += "%0D";
		else if (character == '\n') out += "%0A";
		else out += character;
	}
	return out;
}

//見出しに書ける文字だけの種類。違えば、種類の分からないものにする
std::string safe_type(const std::string& written) {
	for (const char character : written) {
		if (character < ' ' || character > '~') return "application/octet-stream";
	}
	return written.empty() ? "image/jpeg" : portus::to_lower(written);
}

std::string part(const std::string& boundary, const std::string& disposition, const std::string& more, std::string_view content) {
	std::string out = "--" + boundary + "\r\nContent-Disposition: form-data; " + disposition + "\r\n" + more + "\r\n";
	out += content;
	return out + "\r\n";
}

}

OwnApi::Answer OwnApi::send(const char* method, const std::string& path, const std::string& content_type, std::string body) const {
	portus::FetchRequest request;
	request.method = method;
	request.headers = { { "Content-Type", content_type } };
	request.body = std::move(body);
	request.timeout_ms = kTimeoutMs;
	request.cancel = stop_;
	try {
		const portus::FetchResponse response = portus::fetch(base_ + path, request);
		Json parsed;
		try {
			parsed = Json::parse(portus::utf8_decode_lossy(response.body));
		} catch (const portus::JsonError&) {
			//番号だけで決める
		}
		return { response.status, std::move(parsed) };
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	}
}

OwnApi::Answer OwnApi::send_json(const char* method, const std::string& path, const Json& body) const {
	return send(method, path, "application/json", body.dump());
}

Registered OwnApi::add_task(const NewTask& task) const {
	const Answer answer = send_json("POST", "/api/tasks", Json::object({
		{ "title", task.title }, { "details", task.details }, { "kind", "task" }, { "creator_type", "ai" }, { "due_at", task.due_at }, { "category", task.category },
	}));
	if (!answer.is_ok()) return { refused("タスク作成失敗", answer.status), std::nullopt };
	const Json& id = answer.body.at("task").at("id");
	return { task_card(task, portus::now_ms()), id.is_number() ? std::optional(id.as_number()) : std::nullopt };
}

Registered OwnApi::add_memo(const std::string& text) const {
	const Answer answer = send_json("POST", "/api/tasks", Json::object({
		{ "title", text }, { "details", "" }, { "kind", "task" }, { "creator_type", "ai" }, { "due_at", nullptr }, { "category", "memo" },
	}));
	return { answer.is_ok() ? "メモ登録: " + text : refused("メモ作成失敗", answer.status), std::nullopt };
}

Registered OwnApi::add_bookmark(const std::string& url) const {
	const Answer answer = send_json("POST", "/api/bookmarks/from-url", Json::object({ { "url", url } }));
	if (!answer.is_ok()) return { refused("ブックマーク失敗", answer.status), std::nullopt };
	if (js::truthy(answer.body.at("duplicate"))) return { "既に登録済: " + url, std::nullopt };
	const Json& title = answer.body.at("title");
	return { "ブックマーク登録: " + (title.is_null() ? url : js::to_string(title)), std::nullopt };
}

Registered OwnApi::add_meal(const Photo& photo, const std::string& note) const {
	net::PublicFetchOptions options;
	options.max_bytes = kMaxPhotoBytes;
	options.is_cut = true;
	options.cancel = stop_;
	const net::PublicResponse downloaded = net::fetch_public(photo.url, options);
	if (downloaded.status < 200 || downloaded.status >= 300) return { refused("画像取得失敗", downloaded.status), std::nullopt };
	const std::string boundary = "memoria-" + portus::hex(portus::random_bytes(kBoundaryBytes));
	std::string form = part(boundary, "name=\"photo\"; filename=\"" + quoted_name(photo.name.empty() ? "meal.jpg" : photo.name) + "\"", "Content-Type: " + safe_type(photo.content_type) + "\r\n", downloaded.body);
	if (!note.empty()) form += part(boundary, "name=\"user_note\"", "", note);
	form += "--" + boundary + "--\r\n";
	const Answer answer = send("POST", "/api/meals", "multipart/form-data; boundary=" + boundary, std::move(form));
	return { answer.is_ok() ? "食事を登録しました (解析中)" : refused("食事登録失敗", answer.status), std::nullopt };
}

bool OwnApi::finish_task(double task_id) const {
	return send_json("PATCH", "/api/tasks/" + js::to_string(Json(task_id)), Json::object({ { "status", "done" } })).is_ok();
}

}
