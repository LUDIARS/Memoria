// Domain: plugin-framework
//memoria-desktop: Memoria の窓。本体 (memoria-server) を起こし、その画面を WebView2 で出して常駐する
//  memoria-desktop [--hidden] [--devtools] | --smoke
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

#include <windows.h>
//windows.h の後に置く
#include <objbase.h>
#include <shellapi.h>

#include <memoria/shared/env.hpp>
#include <portus/log.hpp>

#include "desktop_app.hpp"
#include "launch_options.hpp"
#include "single_instance.hpp"
#include "smoke_run.hpp"
#include "wide_text.hpp"

namespace {

using namespace memoria;

std::vector<std::string> arguments() {
	std::vector<std::string> texts;
	int count = 0;
	LPWSTR* const list = CommandLineToArgvW(GetCommandLineW(), &count);
	for (int index = 1; list != nullptr && index < count; ++index) texts.push_back(desktop::narrow(list[index]));
	LocalFree(list);
	return texts;
}

int run(const desktop::LaunchOptions& options, portus::Logger& log) {
	if (options.is_smoke) return desktop::run_smoke(log);
	const desktop::SingleInstance instance;
	if (!instance.is_first()) {
		desktop::SingleInstance::show_first();
		return EXIT_SUCCESS;
	}
	desktop::DesktopApp app(options, desktop::OwnAddress(desktop::port_from_text(shared::read_env("MEMORIA_PORT").value_or(""))), log);
	app.run();
	return EXIT_SUCCESS;
}

}

//引数は GetCommandLineW から読む (WinMain に届くものは、ANSI に変わっている)
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
	portus::Logger log = portus::logger_from_env("memoria-desktop");
	portus::install_terminate_handler(log);
	//WebView2 と ShellExecute が要る
	const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	int code = EXIT_FAILURE;
	try {
		code = run(desktop::read_launch_options(arguments()), log);
	} catch (const std::exception& error) {
		log.error(std::string("failed to start: ") + error.what());
		log.flush();
		MessageBoxW(nullptr, desktop::wide(std::string("Memoria を開けませんでした。\n\n") + error.what()).c_str(), L"Memoria", MB_OK | MB_ICONERROR);
	}
	if (SUCCEEDED(com)) CoUninitialize();
	log.flush();
	return code;
}
