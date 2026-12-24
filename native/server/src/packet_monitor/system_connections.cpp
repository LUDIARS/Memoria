// Domain: network-monitor
//いまのソケットと Sysmon の記録を、動いている OS から読む部分。ここだけが OS ごとに違う
#include "packet_monitor/process_traffic.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
//windows.h の後に置く
#include <tlhelp32.h>
#include <winevt.h>

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "packet_monitor/sysmon_event.hpp"
#endif

namespace memoria::server::packet_monitor {

#ifdef _WIN32

namespace {

constexpr std::size_t kMaxEvents = 4096;

std::string to_utf8(std::wstring_view text) {
	if (text.empty()) return "";
	const int length = static_cast<int>(text.size());
	const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
	if (size <= 0) return "";
	std::string out(static_cast<std::size_t>(size), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.data(), length, out.data(), size, nullptr, nullptr);
	return out;
}

struct HandleCloser {
	void operator()(HANDLE handle) const { CloseHandle(handle); }
};
struct EventCloser {
	void operator()(EVT_HANDLE handle) const { EvtClose(handle); }
};
using Handle = std::unique_ptr<void, HandleCloser>;
using EventHandle = std::unique_ptr<void, EventCloser>;

struct ProcessInfo {
	std::string name;		//"chrome.exe"。一覧に無ければ空
	std::string path;
};

//番号から、名前と実行ファイルの場所を引く。名前は、開けないプロセスのものも分かる一覧から取る
class ProcessTable {
public:
	ProcessTable() {
		const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (snapshot == INVALID_HANDLE_VALUE) return;
		const Handle owned(snapshot);
		PROCESSENTRY32W entry{};
		entry.dwSize = static_cast<DWORD>(sizeof entry);
		for (BOOL has_entry = Process32FirstW(snapshot, &entry); has_entry; has_entry = Process32NextW(snapshot, &entry)) {
			names_.emplace(entry.th32ProcessID, with_extension(to_utf8(entry.szExeFile)));
		}
		names_[0] = "Idle.exe";		//閉じる途中のソケットの持ち主。Get-Process と同じ呼び方にする
	}

	const ProcessInfo& find(DWORD pid) {
		const auto [found, added] = known_.try_emplace(pid);
		if (added) {
			if (const auto name = names_.find(pid); name != names_.end()) found->second.name = name->second;
			found->second.path = path_of(pid);
		}
		return found->second;
	}

private:
	//"System" のように拡張子の無いものにも付ける (Node 版の表示に合わせる)
	static std::string with_extension(std::string name) {
		constexpr std::size_t kLength = 4;
		const bool has_extension = name.size() > kLength && _stricmp(name.c_str() + name.size() - kLength, ".exe") == 0;
		return has_extension ? name : name + ".exe";
	}

	static std::string path_of(DWORD pid) {
		const Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
		if (!process) return "";
		constexpr DWORD kMaxPath = 32 * 1024;
		std::wstring path(kMaxPath, L'\0');
		DWORD length = kMaxPath;
		return QueryFullProcessImageNameW(process.get(), 0, path.data(), &length) ? to_utf8(std::wstring_view(path).substr(0, length)) : "";
	}

	std::map<DWORD, std::string> names_;
	std::map<DWORD, ProcessInfo> known_;
};

//GetExtendedTcpTable の表を、そのまま入れる
std::vector<unsigned char> tcp_table(ULONG family) {
	constexpr int kAttempts = 4;		//調べている間に増えると、必要な大きさが変わる
	DWORD size = 64 * 1024;
	std::vector<unsigned char> table;
	for (int attempt = 0; attempt < kAttempts; ++attempt) {
		table.resize(size);
		const DWORD result = GetExtendedTcpTable(table.data(), &size, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0);
		if (result == NO_ERROR) return table;
		if (result != ERROR_INSUFFICIENT_BUFFER) break;
	}
	return {};
}

double port_number(DWORD network_order) {
	return ntohs(static_cast<u_short>(network_order));
}

std::string ipv6_text(const UCHAR (&address)[16], DWORD scope) {
	char text[INET6_ADDRSTRLEN] = {};
	if (!inet_ntop(AF_INET6, address, text, sizeof text)) return "";
	return scope == 0 ? text : std::string(text) + "%" + std::to_string(scope);
}

std::string ipv4_text(DWORD address) {
	char text[INET_ADDRSTRLEN] = {};
	return inet_ntop(AF_INET, &address, text, sizeof text) ? text : "";
}

void add_socket(std::vector<Connection>& sockets, ProcessTable& processes, DWORD pid, double local_port, std::string remote_address, double remote_port) {
	const ProcessInfo& process = processes.find(pid);
	sockets.push_back({
		.protocol = "TCP", .pid = static_cast<double>(pid), .process = process.name, .path = process.path,
		.local_port = local_port, .remote_address = std::move(remote_address), .remote_port = remote_port, .initiated = {},
	});
}

//待ち受けているだけのものは除く。UDP の一覧には相手が書かれていないので読まない
std::vector<Connection> read_sockets() {
	std::vector<Connection> sockets;
	ProcessTable processes;
	if (const std::vector<unsigned char> bytes = tcp_table(AF_INET6); !bytes.empty()) {
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): GetExtendedTcpTable はバイトの領域に表を書く (§C2.5)
		const auto* table = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID*>(bytes.data());
		for (DWORD i = 0; i < table->dwNumEntries; ++i) {
			const MIB_TCP6ROW_OWNER_PID& row = table->table[i];
			if (row.dwState != MIB_TCP_STATE_LISTEN) add_socket(sockets, processes, row.dwOwningPid, port_number(row.dwLocalPort), ipv6_text(row.ucRemoteAddr, row.dwRemoteScopeId), port_number(row.dwRemotePort));
		}
	}
	if (const std::vector<unsigned char> bytes = tcp_table(AF_INET); !bytes.empty()) {
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): GetExtendedTcpTable はバイトの領域に表を書く (§C2.5)
		const auto* table = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID*>(bytes.data());
		for (DWORD i = 0; i < table->dwNumEntries; ++i) {
			const MIB_TCPROW_OWNER_PID& row = table->table[i];
			if (row.dwState != MIB_TCP_STATE_LISTEN) add_socket(sockets, processes, row.dwOwningPid, port_number(row.dwLocalPort), ipv4_text(row.dwRemoteAddr), port_number(row.dwRemotePort));
		}
	}
	return sockets;
}

std::optional<Connection> read_event(EVT_HANDLE event) {
	DWORD used = 0;
	DWORD properties = 0;
	std::wstring xml;
	if (!EvtRender(nullptr, event, EvtRenderEventXml, 0, nullptr, &used, &properties) && GetLastError() != ERROR_INSUFFICIENT_BUFFER) return std::nullopt;
	xml.resize(used / sizeof(wchar_t));
	if (!EvtRender(nullptr, event, EvtRenderEventXml, used, xml.data(), &used, &properties)) return std::nullopt;
	while (!xml.empty() && xml.back() == L'\0') xml.pop_back();
	return parse_sysmon_event(to_utf8(xml));
}

std::string sysmon_failure(DWORD code) {
	if (code == ERROR_EVT_CHANNEL_NOT_FOUND) return "Sysmon の記録がありません (Sysmon が入っていない)";
	if (code == ERROR_ACCESS_DENIED) return "Sysmon の記録を読む権限がありません (管理者で動かすか、Event Log Readers に入れる)";
	return "Windows のエラー " + std::to_string(code);
}

//新しい順に kMaxEvents 件まで
void read_sysmon(double since_minutes, ConnectionSnapshot& out) {
	constexpr double kMsPerMinute = 60'000;
	constexpr DWORD kWaitMs = 5'000;
	const std::wstring query = L"*[System[(EventID=3) and TimeCreated[timediff(@SystemTime) <= " + std::to_wstring(static_cast<long long>(since_minutes * kMsPerMinute)) + L"]]]";
	const EventHandle results(EvtQuery(nullptr, L"Microsoft-Windows-Sysmon/Operational", query.c_str(), EvtQueryChannelPath | EvtQueryReverseDirection));
	if (!results) {
		out.sysmon_error = sysmon_failure(GetLastError());
		return;
	}
	std::array<EVT_HANDLE, 64> batch{};
	while (out.events.size() < kMaxEvents) {
		DWORD count = 0;
		if (!EvtNext(results.get(), static_cast<DWORD>(batch.size()), batch.data(), kWaitMs, 0, &count)) {
			const DWORD code = GetLastError();
			if (code == ERROR_NO_MORE_ITEMS) break;
			out.sysmon_error = sysmon_failure(code);
			return;
		}
		for (DWORD i = 0; i < count; ++i) {
			const EventHandle event(batch[i]);
			if (std::optional<Connection> connection = read_event(event.get())) out.events.push_back(std::move(*connection));
		}
	}
	out.has_sysmon = true;
}

}

ConnectionSnapshot read_system_connections(double since_minutes) {
	ConnectionSnapshot out;
	out.sockets = read_sockets();
	read_sysmon(since_minutes, out);
	return out;
}

#else

ConnectionSnapshot read_system_connections(double) {
	return { .sockets = {}, .events = {}, .has_sysmon = false, .sysmon_error = "spawn powershell.exe ENOENT" };
}

#endif

}
