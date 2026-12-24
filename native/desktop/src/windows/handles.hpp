// Domain: plugin-framework
#pragma once
//閉じ忘れない HANDLE
#include <utility>

#include <windows.h>

namespace memoria::desktop {

class UniqueHandle {
public:
	UniqueHandle() = default;
	explicit UniqueHandle(HANDLE value) : value_(value == INVALID_HANDLE_VALUE ? nullptr : value) {}
	UniqueHandle(UniqueHandle&& other) noexcept : value_(std::exchange(other.value_, nullptr)) {}
	UniqueHandle& operator=(UniqueHandle&& other) noexcept {
		if (this != &other) {
			reset();
			value_ = std::exchange(other.value_, nullptr);
		}
		return *this;
	}
	~UniqueHandle() { reset(); }

	[[nodiscard]] HANDLE get() const { return value_; }
	explicit operator bool() const { return value_ != nullptr; }
	void reset() {
		if (value_ != nullptr) CloseHandle(std::exchange(value_, nullptr));
	}

private:
	HANDLE value_ = nullptr;
};

}
