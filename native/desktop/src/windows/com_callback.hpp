// Domain: plugin-framework
#pragma once
//WebView2 からの呼び戻しを、関数で受ける。1 つの関数しか持たない COM の interface (…Handler) 用
#include <atomic>
#include <exception>
#include <functional>
#include <utility>

#include <windows.h>
//windows.h の後に置く
#include <unknwn.h>
#include <wrl/client.h>

#include "windows_error.hpp"

namespace memoria::desktop {

using Microsoft::WRL::ComPtr;

namespace detail {

template <class Interface, class Method>
class ComCallback;

template <class Interface, class... Arguments>
class ComCallback<Interface, HRESULT (STDMETHODCALLTYPE Interface::*)(Arguments...)> final : public Interface {
public:
	using Work = std::function<HRESULT(Arguments...)>;

	ComCallback(REFIID id, Work work) : id_(id), work_(std::move(work)) {}

	ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
	ULONG STDMETHODCALLTYPE Release() override {
		const ULONG left = --references_;
		if (left == 0) delete this;
		return left;
	}
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID wanted, void** found) override {
		if (found == nullptr) return E_POINTER;
		if (!IsEqualIID(wanted, id_) && !IsEqualIID(wanted, IID_IUnknown)) {
			*found = nullptr;
			return E_NOINTERFACE;
		}
		*found = static_cast<Interface*>(this);
		AddRef();
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE Invoke(Arguments... arguments) override {
		try {
			return work_(arguments...);
		} catch (const std::exception& error) {
			report_failure("a WebView2 callback failed", error.what());		//例外は、COM を越えて投げられない
			return E_FAIL;
		}
	}

private:
	~ComCallback() = default;

	std::atomic<ULONG> references_{ 0 };
	IID id_;
	Work work_;
};

}

//work の引数は Interface::Invoke と同じ。id は IID_<Interface>
template <class Interface, class Work>
[[nodiscard]] ComPtr<Interface> com_callback(REFIID id, Work work) {
	return ComPtr<Interface>(new detail::ComCallback<Interface, decltype(&Interface::Invoke)>(id, std::move(work)));
}

//新しい Runtime にしか無い interface を頼む。無ければ空
template <class Wanted, class From>
[[nodiscard]] ComPtr<Wanted> newer_interface(const ComPtr<From>& from, REFIID id) {
	ComPtr<Wanted> found;
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): QueryInterface は行き先を void** で受け取る COM の決まり (§C2.5)
	if (from) from->QueryInterface(id, reinterpret_cast<void**>(found.GetAddressOf()));
	return found;
}

}
