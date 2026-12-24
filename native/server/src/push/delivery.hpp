// Domain: service-runtime
#pragma once
//1 つの端末へ、暗号化した知らせを送る (npm の web-push の sendNotification)。暗号化と署名は Portus
#include <functional>
#include <stdexcept>
#include <string>

#include <portus/http_message.hpp>
#include <portus/push.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::push {

//Push サービスが受け取らなかった
class DeliveryRefused : public std::runtime_error {
public:
	explicit DeliveryRefused(int status) : std::runtime_error("Received unexpected response code"), status_(status) {}
	[[nodiscard]] int status() const { return status_; }

private:
	int status_;
};

//url へ POST して状態を返す
using Post = std::function<int(const std::string& url, const portus::HeaderList& headers, const std::string& body)>;

//購読の URL は画面から届くので、公開の https の相手にだけ送る。転送には従わない。
//環境変数 MEMORIA_PUSH_SERVICE_BASE があれば、どの相手への分もそこへ送る (見比べの偽の相手のため)
[[nodiscard]] Post push_service(const EnvLookup& env, runtime::StopFlag stop);

//2xx 以外は DeliveryRefused。鍵の形や通信の失敗は std::exception
void deliver(const portus::PushSubscription& target, const std::string& payload, const portus::VapidKeys& sender, const Post& post);

}
