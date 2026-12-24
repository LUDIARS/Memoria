// Domain: service-runtime
#pragma once
#include <chrono>

#include "runtime/stop.hpp"

namespace memoria::server::runtime {

//相手を叩き続けないための間。停止の印が立てば Stopped
void wait_for(std::chrono::milliseconds time, const StopFlag& stop);

}
