// Domain: service-link
#pragma once
//ほかのサービスが、利用者の端末へ知らせを出す操作。中身の決まりは POST /api/notifications と同じ
#include <celeritas/operation.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "notifications/routes.hpp"
#include "service_link/contract.hpp"

namespace memoria::server::service_link {

struct NoticeDeps {
	notifications::Deliver deliver;
	chains::Ledger& chains;		//接続より長く生かす
	portus::Logger log;
};

//受けたら、送り終わるのを待たずに答える。同じサービスの同じ request_id は一度だけ送り、再起動しても 1 日は覚えている
[[nodiscard]] celeritas::Operation notice_operation(const NoticeDeps& deps, HasScope has_scope);

}
