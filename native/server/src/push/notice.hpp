// Domain: service-runtime
#pragma once
//利用者への知らせ (server/notifications.ts の sendNotificationToAll に渡すもの)
#include <functional>
#include <string>

namespace memoria::server::push {

struct Notice {
	std::string title;
	std::string body;
	std::string tag;		//同じ印の知らせは、端末で 1 つにまとまる
	std::string url;		//押したときに開く画面
};

//登録された端末のすべてへ、裏で送る。届かなくても例外は投げない
using Notify = std::function<void(const Notice&)>;

}
