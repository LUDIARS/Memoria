// Domain: service-runtime
#include "chains/operation.hpp"

namespace memoria::server::chains {

portus::ChainOperation Operation::declared() const {
	portus::ChainOperation out;
	out.operation = number;
	out.contract_version = portus::kChainContractVersion;
	out.root_name = root;
	out.wait_ms = wait_ms;
	out.timeout_ms = timeout_ms;
	out.durable = is_durable || is_status_only;
	out.status_only = is_status_only;
	out.cancellable = true;
	out.read_only = is_read_only;
	return out;
}

}
